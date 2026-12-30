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
const DEMO: &[(u32, u32)] = &[(1, 1), (1, 0), (3, 0)];
const WALLS: [u32; 3] = [16, 21, 25];

#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]

struct Card(u32, u32);

#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]

struct Volley {
    damage: u32,
    ward: u32,
    heal: u32,
}

#[derive(Clone, Debug, PartialEq, Eq)]

struct State {
    deck: [Card; 24],
    next: usize,
    turn: u32,
    gate: usize,
    wall: u32,
    light: u32,
    first: Card,
    last: Volley,
    loss: u32,
    exchanged: bool,
    outcome: u32,
}

enum Command {
    Play(usize),
    Swap(usize),
}

enum Event {
    Exchanged(usize),
    Played(usize, Card),
    Volley(Volley),
    Breached,
    Retaliated(u32),
    Ended(u32),
}

fn deal(seed: u32) -> State {
    let mut deck = std::array::from_fn(|i| Card(i as u32 % 4, 1 + i as u32 / 8));
    // Use the original deal's Park-Miller sequence for compatible seeds.
    let mut n = 1 + u64::from(seed % 2147483646);
    for i in (2..=24).rev() {
        n = n * 48271 % 2147483647;
        deck.swap(i - 1, (n % i as u64) as usize)
    }
    State {
        deck,
        next: 7,
        turn: 0,
        gate: 0,
        wall: 16,
        light: 14,
        first: Card::default(),
        last: Volley::default(),
        loss: 0,
        exchanged: false,
        outcome: 0,
    }
}

fn combine(a: Card, b: Card) -> Volley {
    let matched = a.0 == b.0;
    let mut v = Volley {
        damage: if matched { 0 } else { 2 },
        ward: if matched { 4 } else { 0 },
        heal: 0,
    };
    for Card(suit, power) in [a, b] {
        v.damage += power;
        match suit {
            0 => v.damage += 2,
            1 => v.ward += 3,
            2 => v.heal += 2,
            3 if !matched => v.damage += 3,
            _ => (),
        }
    }
    v
}

fn build(seed: u32) -> Result<Rules, Error> {
    use Event::*;
    Rules::builder(deal(seed))
        .require(|s, c| {
            let (Command::Play(i) | Command::Swap(i)) = *c;
            s.outcome == 0 && i / 3 == (s.turn % 2) as usize && s.deck[i].1 != 0
        })
        .command(|s, c| match *c {
            Command::Swap(i) if !s.exchanged => Ok(Exchanged(i)),
            Command::Play(i) => Ok(Played(i, s.deck[i])),
            _ => Err(Error::Rejected),
        })
        .reduce(|s, e| match *e {
            Exchanged(i) => {
                s.deck.swap(i, 6);
                s.exchanged = true
            }
            Played(i, c) => {
                if s.turn % 2 == 0 {
                    s.first = c
                }
                s.deck[i] = if s.next < 24 {
                    s.next += 1;
                    s.deck[s.next - 1]
                } else {
                    Card::default()
                };
                s.turn += 1
            }
            Volley(v) => {
                s.last = v;
                s.loss = 0;
                s.wall = s.wall.saturating_sub(v.damage);
                s.light = 14.min(s.light + v.heal);
                s.exchanged = false
            }
            Breached => {
                s.gate += 1;
                s.wall = WALLS.get(s.gate).copied().unwrap_or(0)
            }
            Retaliated(loss) => {
                s.loss = s.light.min(loss);
                s.light -= s.loss
            }
            Ended(n) => s.outcome = n,
        })
        .react(|s, e| {
            Some(match *e {
                Played(_, c) if s.turn % 2 == 0 => Volley(combine(s.first, c)),
                Volley(_) if s.wall == 0 => Breached,
                Volley(v) => Retaliated((4 + s.gate as u32).saturating_sub(v.ward)),
                Breached if s.gate == 3 => Ended(1),
                Retaliated(_) if s.light == 0 => Ended(2),
                Breached | Retaliated(_) if s.turn == 22 => Ended(3),
                _ => return None,
            })
        })
        .invariant(|s| {
            s.light <= 14
                && s.next <= 24
                && s.turn <= 22
                && s.gate <= 3
                && s.wall <= WALLS.get(s.gate).copied().unwrap_or(0)
        })
        .build()
}

fn act(s: &mut Match, a: u32, b: u32) -> Result<(), Error> {
    s.submit(if b == 0 {
        Command::Play(a as usize)
    } else {
        Command::Swap(a as usize)
    })
}

fn read(s: &State, f: u32, i: u32) -> u32 {
    let card = if i < 7 { s.deck[i as usize] } else { s.first };
    match f {
        0 => s.outcome,
        1 => s.turn,
        2 => s.gate as u32,
        3 => s.wall,
        4 => s.light,
        5 => s.exchanged as u32,
        6 => card.0,
        7 => card.1,
        8 => WALLS.get(s.gate).copied().unwrap_or(0),
        9 => s.last.damage,
        10 => s.last.ward,
        11 => s.last.heal,
        12 => s.loss,
        _ => 0,
    }
}
