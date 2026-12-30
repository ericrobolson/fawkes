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
const DEFAULT: u32 = 500;
#[cfg(not(target_arch = "wasm32"))]
const DEMO: &[(u32, u32)] = &[(1, 0), (0, 0), (0, 0)];
const WIDTH: u32 = 1024;
const HEIGHT: u32 = 576;
const CENTER: (u32, u32) = (512, 288);
const STRIDE: usize = 34;

#[derive(Clone, Debug, PartialEq, Eq)]

struct Unit {
    x: u32,
    y: u32,
    hp: u32,
    hit: bool,
}

#[derive(Clone, Debug, PartialEq, Eq)]

struct State {
    units: Vec<Unit>,
    rally: (u32, u32),
    tick: u32,
    control: [u32; 2],
    score: [u32; 2],
    kills: [u32; 2],
}

#[derive(Clone, Copy)]

enum Command {
    Tick,
    Order(u32, u32),
}

#[derive(Debug, PartialEq, Eq)]

enum Event {
    Ordered(u32, u32),
    Advanced,
    Secured(usize),
}

fn spawn(i: u32) -> Unit {
    let id = i / 2;
    let x = 24 + id * 73 % 175;
    Unit {
        x: if i % 2 == 1 { WIDTH - 1 - x } else { x },
        y: 24 + id * 137 % 528,
        hp: 4,
        hit: false,
    }
}

fn tile(u: &Unit) -> usize {
    (u.y as usize / 32 + 1) * STRIDE + u.x as usize / 32 + 1
}

fn approach(a: u32, b: u32) -> u32 {
    b.clamp(a.saturating_sub(3), a + 3)
}

fn advance(s: &mut State) -> Result<(), Error> {
    s.tick = s.tick.checked_add(1).ok_or(Error::Overflow)?;
    s.control = [0; 2];
    // Padded tile lists use one-based indices. Zero marks an empty tile.
    let mut head = [[0usize; STRIDE * 20]; 2];
    let mut next = vec![0; s.units.len()];
    let mut damage = vec![0u32; s.units.len()];
    for (i, u) in s.units.iter_mut().enumerate() {
        let (id, team) = (i as u32 / 2, i as u32 % 2);
        let (x, y) = if team == 0 { s.rally } else { CENTER };
        u.x = approach(u.x, x + (id * 53 + team * 31) % 129 - 64);
        u.y = approach(u.y, y + (id * 97 + team * 23) % 145 - 72);
        next[i] = std::mem::replace(&mut head[i % 2][tile(u)], i + 1);
    }
    // Rotate through each tile's occupants before reusing a target.
    let mut cursor = head;
    for (i, u) in s.units.iter().enumerate() {
        if i as u32 / 2 % 6 != s.tick % 6 {
            continue;
        }
        let enemy = 1 - i % 2;
        let c = tile(u);
        for n in [
            c,
            c - 1,
            c + 1,
            c - STRIDE,
            c + STRIDE,
            c - STRIDE - 1,
            c + STRIDE + 1,
            c - STRIDE + 1,
            c + STRIDE - 1,
        ] {
            let target = &mut cursor[enemy][n];
            if *target == 0 {
                continue;
            }
            let j = *target - 1;
            damage[j] += 1;
            *target = if next[j] == 0 {
                head[enemy][n]
            } else {
                next[j]
            };
            break;
        }
    }
    for (i, u) in s.units.iter_mut().enumerate() {
        if damage[i] >= u.hp {
            let k = &mut s.kills[1 - i % 2];
            *k = k.checked_add(1).ok_or(Error::Overflow)?;
            *u = spawn(i as u32)
        } else {
            u.hit = damage[i] != 0;
            u.hp -= damage[i];
            if u.x.abs_diff(512) <= 52 && u.y.abs_diff(288) <= 52 {
                s.control[i % 2] += 1
            }
        }
    }
    Ok(())
}

fn build(count: u32) -> Result<Rules, Error> {
    if count > 50000 {
        return Err(Error::Invariant);
    }
    Rules::builder(State {
        units: (0..count).map(spawn).collect(),
        rally: CENTER,
        tick: 0,
        control: [0; 2],
        score: [0; 2],
        kills: [0; 2],
    })
    .command(|_, c| match *c {
        Command::Tick => Ok(Event::Advanced),
        Command::Order(x, y) if x < WIDTH && y < HEIGHT => Ok(Event::Ordered(
            x.clamp(64, WIDTH - 65),
            y.clamp(72, HEIGHT - 73),
        )),
        _ => Err(Error::Rejected),
    })
    .reduce(|s, e| {
        match *e {
            Event::Ordered(x, y) => s.rally = (x, y),
            Event::Advanced => advance(s)?,
            Event::Secured(t) => s.score[t] += 1,
        }
        Ok(())
    })
    .react(|s, e| {
        (matches!(e, Event::Advanced) && s.tick % 30 == 0 && s.control[0] != s.control[1])
            .then_some(Event::Secured(usize::from(s.control[1] > s.control[0])))
    })
    .invariant(|s| s.units.len() >= 2 && s.units.len() % 2 == 0)
    .build()
}

fn act(s: &mut Match, a: u32, b: u32) -> Result<(), Error> {
    s.submit(match a {
        0 => Command::Tick,
        1 => Command::Order(b % WIDTH, b / WIDTH),
        _ => return Err(Error::Rejected),
    })
}

fn read(s: &State, f: u32, i: u32) -> u32 {
    let t = i as usize % 2;
    match f {
        0 => s.tick,
        1 => s.units.len() as u32,
        2 => s.score[t],
        3 => s.kills[t],
        4 => s.control[t],
        5 => s.rally.1 * WIDTH + s.rally.0,
        6 => s
            .units
            .get(i as usize)
            .map_or(0, |u| u.y * WIDTH + u.x + ((u.hit as u32) << 20)),
        _ => 0,
    }
}
