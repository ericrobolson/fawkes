#include "game_json.hpp"
#include "systems.hpp"
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <string_view>
#include <sys/resource.h>

namespace {
using namespace swarm;
using Clock = std::chrono::steady_clock;
constexpr U warmup = 120, ticks = 1200;
double ms(Clock::time_point a, Clock::time_point b) {
  return std::chrono::duration<double, std::milli>(b - a).count();
}
void require(bool ok) {
  if (!ok) {
    std::fputs("benchmark correctness check failed\n", stderr);
    std::abort();
  }
}
Bytes canonical(const g::GameState &s) {
  Bytes b;
  put(b, g::Model::version);
  g::Model::encode(b, s);
  return b;
}
Seq run(U count, bool scan, U rep) {
  auto start = Clock::now();
  Simulation sim(count, scan);
  double init = ms(start, Clock::now());
  std::vector<double> samples;
  samples.reserve(ticks);
  double movement = 0, queries = 0, damage = 0;
  for (U i = 0; i < warmup + ticks; ++i) {
    if (i == warmup)
      sim.totals = {};
    auto a = Clock::now();
    sim.move_and_index();
    auto b = Clock::now();
    sim.acquire();
    auto c = Clock::now();
    sim.reduce();
    auto d = Clock::now();
    if (i >= warmup) {
      movement += ms(a, b);
      queries += ms(b, c);
      damage += ms(c, d);
      samples.push_back(ms(a, d));
    }
  }
  require(sim.state.world.size() == count + 2);
  start = Clock::now();
  auto copy = sim.state;
  double snapshot = ms(start, Clock::now());
  auto session = g::Session::restore(std::move(copy));
  require(bool(session));
  start = Clock::now();
  auto err = session.value.submit({{1}, {2}});
  double transaction = ms(start, Clock::now());
  require(err == Error::ok && session.value.events().size() == 2);
  start = Clock::now();
  auto bytes = canonical(sim.state);
  double binary = ms(start, Clock::now());
  start = Clock::now();
  auto json = g::json_codec::encode(sim.state);
  double encoding = ms(start, Clock::now());
  start = Clock::now();
  auto decoded = g::json_codec::decode<g::GameState>(json);
  double decoding = ms(start, Clock::now());
  require(decoded && canonical(decoded.value) == bytes);
  put(bytes, sim.seed);
  Seq hash = digest(bytes);
  std::sort(samples.begin(), samples.end());
  double mean = std::accumulate(samples.begin(), samples.end(), 0.) / ticks;
  auto slow = std::count_if(samples.begin(), samples.end(), [](double n) { return n > 16.67; });
  auto stats = sim.totals;
  rusage usage{};
  getrusage(RUSAGE_SELF, &usage);
#ifdef __APPLE__
  usage.ru_maxrss /= 1024;
#endif
  std::printf("%u,%s,%u,%.6f,%.6f,%.6f,%.6f,%.6f,%.2f,%ld,%.0f,", count, scan ? "scan" : "grid",
              rep, mean, (samples[599] + samples[600]) / 2, samples[1139], samples[1187],
              samples.back(), 1000 / mean, long(slow), count * 1000. / mean);
  std::printf("%llu,%llu,%llu,%llu,%llu,%.0f,%ld,", (unsigned long long)stats.candidates,
              (unsigned long long)stats.hits, (unsigned long long)stats.deaths,
              (unsigned long long)stats.deaths, (unsigned long long)stats.events,
              stats.events * 1000. / (mean * ticks), usage.ru_maxrss);
  std::printf("%.6f,%.6f,%.6f,%.6f,%.6f,%zu,%.6f,%.6f,%.6f,%.6f,%llu\n", init, snapshot,
              transaction, encoding, decoding, json.size(), binary, movement / ticks,
              queries / ticks, damage / ticks, (unsigned long long)hash);
  std::fflush(stdout);
  return hash;
}
} // namespace
int main(int argc, char **argv) {
  if (argc == 1) {
    std::puts("population,method,rep,mean_ms,median_ms,p95_ms,p99_ms,max_ms,ticks_s,over_16_67,"
              "updates_s,candidates,hits,deaths,respawns,events,events_s,peak_kib,init_ms,copy_ms,"
              "submit_ms,json_encode_ms,json_decode_ms,json_bytes,canonical_ms,movement_index_ms,"
              "query_ms,damage_ms,digest");
    return 0;
  }
  U count{};
  std::string_view arg = argv[1];
  auto [end, err] = std::from_chars(arg.begin(), arg.end(), count);
  if (err != std::errc{} || end != arg.end() || !count || count > 100000)
    return 2;
  Seq expected{};
  for (U r = 1; r <= 3; ++r) {
    auto hash = run(count, false, r);
    if (r > 1)
      require(hash == expected);
    expected = hash;
    if (count <= 1000)
      require(run(count, true, r) == expected);
  }
}
