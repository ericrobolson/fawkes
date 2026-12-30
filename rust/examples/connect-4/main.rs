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
const DEMO: &[(u32, u32)] = &[(0, 0), (6, 0), (1, 0), (6, 0), (2, 0), (6, 0), (3, 0)];

#[derive(Clone)]

struct State {
    board: [u32; 42],
    height: [usize; 7],
    moves: u32,
    result: u32,
}

type Command = usize;

enum Event {
    Placed(usize, u32),
    Finished(u32),
}

fn wins(s: &State, cell: usize) -> bool {
    let (x, y) = ((cell % 7) as i32, (cell / 7) as i32);
    [(1, 0), (0, 1), (1, 1), (1, -1)]
        .into_iter()
        .any(|(dx, dy)| {
            let mut run = 0;
            for d in -3..=3 {
                let (c, r) = (x + dx * d, y + dy * d);
                if (0..7).contains(&c)
                    && (0..6).contains(&r)
                    && s.board[(7 * r + c) as usize] == s.board[cell]
                {
                    run += 1;
                    if run == 4 {
                        return true;
                    }
                } else {
                    run = 0
                }
            }
            false
        })
}

fn build(_: u32) -> Result<Rules, Error> {
    Rules::builder(State {
        board: [0; 42],
        height: [0; 7],
        moves: 0,
        result: 0,
    })
    .require(|s, &col| s.result == 0 && col < 7 && s.height[col] < 6)
    .command(|s, &col| Ok(Event::Placed(7 * s.height[col] + col, 1 + s.moves % 2)))
    .reduce(|s, e| match *e {
        Event::Placed(i, p) => {
            s.board[i] = p;
            s.height[i % 7] += 1;
            s.moves += 1
        }
        Event::Finished(n) => s.result = n,
    })
    .react(|s, e| match *e {
        Event::Placed(i, p) if wins(s, i) => Some(Event::Finished(p)),
        Event::Placed(..) if s.moves == 42 => Some(Event::Finished(3)),
        _ => None,
    })
    .build()
}

fn act(s: &mut Match, a: u32, _: u32) -> Result<(), Error> {
    s.submit(a as usize)
}

fn read(s: &State, f: u32, i: u32) -> u32 {
    match f {
        0 => s.result,
        1 => 1 + s.moves % 2,
        _ => s.board.get(i as usize).copied().unwrap_or(0),
    }
}
