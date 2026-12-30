// Compare both reactors at every command boundary using the public browser ABI.
import { readFileSync } from "node:fs";
import { execFileSync } from "node:child_process";
import assert from "node:assert/strict";

function reactor(dir, game) {
  const module = new WebAssembly.Module(readFileSync(dir + "/.build/" + game + ".wasm"));
  const badFile = () => 8;
  const { exports } = new WebAssembly.Instance(module, {
    wasi_snapshot_preview1: { fd_close: badFile, fd_seek: badFile, fd_write: badFile }
  });
  exports._initialize();
  return exports;
}

function compare(game, seed, moves, widths) {
  const cpp = reactor("../header-only", game);
  const rust = reactor("target/browser", game);
  const a = cpp.create(seed), b = rust.create(seed);
  assert.ok(a && b);
  let step = 0;
  function check() {
    const label = game + " seed " + seed + " step " + step;
    assert.equal(rust.event_count(b), cpp.event_count(a), label);
    widths.forEach((width, field) => {
      for (let i = 0; i < width; i++)
        assert.equal(rust.read_value(b,field,i), cpp.read_value(a,field,i),
                     label + " field " + field + "[" + i + "]");
    });
  }
  check();
  for (const [x,y] of moves) {
    step++;
    assert.equal(rust.submit(b,x,y),cpp.submit(a,x,y),game + " step " + step);
    check();
  }
  cpp.destroy(a);
  rust.destroy(b);
  console.log(game, seed, step, "commands matched");
}

compare("rock-paper-scissors",0,[[3,1],[0,0],[1,2],[2,1],[1,0],[0,2],[0,0]], [1,1,1,1,1,1]);
compare("connect-4",0,Array.from("74652666400122166123244340302543331005511550",n=>[+n,0]),[1,1,42]);
for (const seed of [0,1,2,42,4294967295]) {
  const plays = Array.from({length:22},(_,i)=>[3*(i%2)+Math.max(0,Math.floor(i/2)-8),0]);
  if (seed>2) plays.unshift([1,1],[1,1]);
  compare("beacon-siege",seed,plays,[1,1,1,1,1,1,8,8,1,1,1,1,1]);
}
compare("rts",500,[[1,589824],[1,0],...Array(150).fill([0,0]),[1,295424],...Array(300).fill([0,0])],[1,1,2,2,2,1,500]);
for (const seed of ["0","1","42","177","18446744073709551615"]) {
  const run = path => execFileSync(path,[seed],{encoding:"utf8"});
  assert.equal(run("target/debug/examples/mooncall"),run("../header-only/.build/mooncall"));
  console.log("mooncall", seed, "transcript matched");
}
