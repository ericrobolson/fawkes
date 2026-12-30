use fawkes::prelude::*;
#[path = "../common/mod.rs"]
mod common;
#[cfg(test)]
mod tests;

fn main() {
    #[cfg(not(target_arch = "wasm32"))]
    common::run()
}

type Match = Session<State, Command, Event>;
type Rules = Game<State, Command, Event>;
#[cfg(not(target_arch = "wasm32"))]
const DEFAULT: u32 = 0;
#[cfg(not(target_arch = "wasm32"))]
const DEMO: &[(u32, u32)] = &[(0, 2), (1, 0), (2, 1)];

#[derive(Clone, Default)]

struct State {
    score: [u32; 2],
    last: Option<Command>,
    winner: u32,
}

#[derive(Clone, Copy)]

struct Command(u32, u32);

enum Event {
    Revealed(Command),
    Scored(u32),
}

fn build(_: u32) -> Result<Rules, Error> {
    Rules::builder(State::default())
        .require(|s, c| s.score.iter().all(|&n| n < 3) && c.0 < 3 && c.1 < 3)
        .command(|_, c| Ok(Event::Revealed(*c)))
        .reduce(|s, e| match *e {
            Event::Revealed(c) => s.last = Some(c),
            Event::Scored(w) => {
                s.winner = w;
                if w != 0 {
                    s.score[w as usize - 1] += 1
                }
            }
        })
        .react(|_, e| match *e {
            Event::Revealed(Command(a, b)) => Some(Event::Scored((a + 3 - b) % 3)),
            _ => None,
        })
        .build()
}

fn act(s: &mut Match, a: u32, b: u32) -> Result<(), Error> {
    s.submit(Command(a, b))
}

fn read(s: &State, f: u32, _: u32) -> u32 {
    match f {
        0 | 1 => s.score[f as usize],
        2 => s.last.map_or(0, |c| c.0),
        3 => s.last.map_or(0, |c| c.1),
        4 => s.winner,
        _ => s.last.is_some() as u32,
    }
}
