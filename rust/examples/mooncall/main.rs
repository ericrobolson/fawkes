//! Seeded doubles battle. A command is a complete turn for four active slots.
use fawkes::prelude::*;
mod moves;
use moves::*;
#[cfg(test)]
mod tests;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]

struct Build {
    primary: i32,
    secondary: i32,
    coverage: i32,
    skill: i32,
    ability: i32,
    item: i32,
    stats: [i32; 6],
}

impl Default for Build {
    fn default() -> Self {
        Self::new(NORMAL, -1, NORMAL, VOLLEY, 0, 0)
    }
}

impl Build {
    fn new(
        primary: i32,
        secondary: i32,
        coverage: i32,
        skill: i32,
        ability: i32,
        item: i32,
    ) -> Self {
        Self {
            primary,
            secondary,
            coverage,
            skill,
            ability,
            item,
            stats: [150, 100, 100, 100, 100, 100],
        }
    }

    fn has(self, t: i32) -> bool {
        self.primary == t || self.secondary == t
    }

    fn valid(&self) -> bool {
        (0..=STEEL).contains(&self.primary)
            && (-1..=STEEL).contains(&self.secondary)
            && self.secondary != self.primary
            && (0..=STEEL).contains(&self.coverage)
            && (0..=QUICK).contains(&self.skill)
            && (0..=LEVITATE).contains(&self.ability)
            && (0..=SHELL_BELL).contains(&self.item)
            && self.stats.iter().all(|n| (1..=999).contains(n))
    }
}

const PICKS: [usize; 8] = [0, 1, 2, 3, 6, 7, 8, 9];
// (move, target). -2 chooses automatically, -1 switches to a reserve.
type Action = (i32, i32);
type Turn = [Action; 4];
const AUTO: Turn = [(-2, 0); 4];
type Position = (usize, usize);
const ACTIVE: [Position; 4] = [(0, 0), (0, 1), (1, 0), (1, 1)];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]

struct Unit {
    id: usize,
    hp: i32,
    item: i32,
    status: i32,
    pp: [i32; 4],
    guard: bool,
    chain: u32,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]

enum Kind {
    Used,
    Damage,
    Heal,
    Entered,
    Withdrew,
    Fainted,
    Status,
    Notice,
}

#[derive(Clone, Debug, PartialEq, Eq)]

struct Report {
    kind: Kind,
    slot: usize,
    unit: Unit,
    text: String,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]

struct Order {
    position: Position,
    actor: usize,
    action: Action,
}

#[derive(Clone, Debug, PartialEq, Eq)]

struct State {
    builds: [Build; 12],
    sides: [[Unit; 4]; 2],
    turn: i32,
    weather: i32,
    duration: i32,
    result: i32,
    rng: Rng,
    ai: Rng,
    queue: Schedule<Order>,
    next: Option<Order>,
    log: Vec<Report>,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]

enum Event {
    TurnStarted(Turn),
    Acted(Order),
    Replaced(Position, usize),
    BerryUsed(Position),
    Residuals,
    TurnEnded,
}

use Event::*;

impl State {
    fn unit(&self, (side, slot): Position) -> Unit {
        self.sides[side][slot]
    }

    fn speed(&self, u: Unit) -> u32 {
        let b = self.builds[u.id];
        let mut n = b.stats[5] as u32;
        if matches!(
            (self.weather, b.ability),
            (1, SWIFT_SWIM) | (2, CHLOROPHYLL)
        ) {
            n *= 2
        }
        if u.status == 2 {
            1.max(n / 4)
        } else {
            n
        }
    }

    fn legal(&self, t: &Turn) -> bool {
        if self.result != 0 {
            return false;
        }
        let mut claimed = [-1; 2];
        for (&(side, slot), &(index, target)) in ACTIVE.iter().zip(t) {
            let u = self.sides[side][slot];
            if u.hp == 0 || index == -2 {
                continue;
            }
            if index == -1 {
                if !(2..=3).contains(&target)
                    || claimed[side] == target
                    || self.sides[side][target as usize].hp == 0
                {
                    return false;
                }
                claimed[side] = target;
                continue;
            }
            if !(0..=4).contains(&index)
                || !(0..=1).contains(&target)
                || target != 0 && move_info(self.builds[u.id], index).target != Target::Single
            {
                return false;
            }
            if index == 4 {
                if u.pp.iter().any(|&n| n > 0) {
                    return false;
                }
            } else if u.pp[index as usize] == 0 {
                return false;
            }
        }
        true
    }

    fn choose(&mut self, u: Unit, foe: usize) -> Action {
        let b = self.builds[u.id];
        let mut best = (4, 0);
        let mut score = -1;
        for i in 0..4 {
            if u.pp[i] == 0 {
                continue;
            }
            let m = move_info(b, i as i32);
            for j in 0..2 {
                let v = self.sides[foe][j];
                if v.hp == 0 {
                    continue;
                }
                let value = quarters(m.element, self.builds[v.id])
                    * m.power
                    * if b.has(m.element) { 3 } else { 2 }
                    * self.ai.range(80, 120) as i32;
                if value > score {
                    score = value;
                    best = (
                        i as i32,
                        if m.target == Target::Single {
                            j as i32
                        } else {
                            0
                        },
                    )
                }
            }
        }
        best
    }

    fn schedule(&mut self, t: Turn) {
        self.log.clear();
        for (position, mut action) in ACTIVE.into_iter().zip(t) {
            let u = self.unit(position);
            if u.hp == 0 {
                continue;
            }
            if action.0 == -2 {
                action = self.choose(u, 1 - position.0)
            }
            let priority = match action.0 {
                3 => 3,
                2 if self.builds[u.id].skill == QUICK => 1,
                _ => 0,
            };
            self.queue.add(
                Order {
                    position,
                    actor: u.id,
                    action,
                },
                OrderKey {
                    phase: u32::from(action.0 != -1),
                    priority,
                    initiative: self.speed(u),
                    tie_breaker: self.rng.next_u64(),
                },
            );
        }
        self.next = self.queue.pop();
    }

    fn report(&mut self, kind: Kind, p: Position, message: &str) {
        let unit = self.unit(p);
        let team = if unit.id < 6 { "A" } else { "B" };
        self.log.push(Report {
            kind,
            slot: p.1,
            unit,
            text: format!("{team}{}{message}", unit.id % 6 + 1),
        })
    }

    fn replace(&mut self, p: Position, bench: usize) {
        let team = &mut self.sides[p.0];
        team[p.1].guard = false;
        team[p.1].chain = 0;
        team.swap(p.1, bench);
        self.report(Kind::Entered, p, " entered")
    }

    fn heal(&mut self, p: Position, amount: i32, source: &str) {
        let u = self.unit(p);
        let n = amount.min(self.builds[u.id].stats[0] - u.hp);
        if n > 0 && u.hp > 0 {
            self.sides[p.0][p.1].hp += n;
            self.report(Kind::Heal, p, &format!(" +{n} HP ({source})"))
        }
    }

    fn hurt(&mut self, p: Position, amount: i32, suffix: &str) -> i32 {
        let n = amount.min(self.unit(p).hp);
        self.sides[p.0][p.1].hp -= n;
        self.report(Kind::Damage, p, &format!(" -{n} HP{suffix}"));
        if self.unit(p).hp == 0 {
            self.report(Kind::Fainted, p, " fainted")
        }
        n
    }

    fn hit(&mut self, u: Unit, p: Position, m: Move, split: bool) -> i32 {
        let v = self.unit(p);
        if v.hp == 0 {
            return 0;
        }
        if v.guard {
            self.report(Kind::Notice, p, " blocked the hit");
            return 0;
        }
        let a = self.builds[u.id];
        let b = self.builds[v.id];
        if m.power == 0 {
            if v.status == 0 && !(a.skill == BURN && b.has(FIRE)) {
                self.sides[p.0][p.1].status = if a.skill == BURN { 1 } else { 2 };
                self.report(
                    Kind::Status,
                    p,
                    if a.skill == BURN {
                        " burned"
                    } else {
                        " paralyzed"
                    },
                )
            } else {
                self.report(Kind::Notice, p, " unaffected")
            }
            return 0;
        }
        let mult = m.quarters_against(b);
        if mult == 0 {
            self.report(Kind::Notice, p, " immune");
            return 0;
        }
        // Preserve integer flooring after each modifier.
        let stat = if m.physical() { 1 } else { 3 };
        let mut base = 22 * m.power * a.stats[stat] / b.stats[stat + 1] / 50;
        if stat == 1 && u.status == 1 {
            base /= 2
        }
        if split {
            base /= 2
        }
        if self.weather != 0 && matches!(m.element, WATER | FIRE) {
            base =
                base * if (self.weather == 1) == (m.element == WATER) {
                    3
                } else {
                    1
                } / 2
        }
        let crit = self.rng.chance(1, 16);
        let mut n = (base + 2) * if crit { 2 } else { 1 } * self.rng.range(85, 100) as i32 / 100;
        if !m.struggle && a.has(m.element) {
            n = n * 3 / 2
        }
        let mut suffix = String::from(if crit { " critical" } else { "" });
        if mult != 4 {
            suffix.push_str(if mult > 4 { " effective" } else { " resisted" })
        }
        self.hurt(p, 1.max(n * mult / 4), &suffix)
    }

    fn act(&mut self, order: Order) {
        let p = order.position;
        let (side, slot) = p;
        let (index, target) = order.action;
        self.next = self.queue.pop();
        let u = &mut self.sides[side][slot];
        // A replacement cannot inherit a scheduled action.
        if u.hp == 0 || u.id != order.actor {
            return;
        }
        if index == -1 {
            self.report(Kind::Withdrew, p, " withdrew");
            self.replace(p, target as usize);
            return;
        }
        if index != 3 {
            u.chain = 0
        }
        if u.status == 2 && self.rng.chance(1, 4) {
            self.report(Kind::Notice, p, " could not move");
            self.sides[side][slot].chain = 0;
            return;
        }
        if index != 4 {
            u.pp[index as usize] -= 1
        }
        let u = *u;
        let b = self.builds[u.id];
        let m = move_info(b, index);
        self.report(Kind::Used, p, &format!(" used {}", m.name));
        if index == 3 {
            let actor = &mut self.sides[side][slot];
            actor.guard = u.chain == 0 || self.rng.chance(1, 1 << u.chain);
            actor.chain = if actor.guard { u.chain + 1 } else { 0 };
            if !actor.guard {
                self.report(Kind::Notice, p, " failed to protect")
            }
            return;
        }
        if m.target == Target::Field {
            self.weather = if b.skill == RAIN { 1 } else { 2 };
            self.duration = 5;
            return;
        }
        let foe = 1 - side;
        let mut dealt = 0;
        if matches!(m.target, Target::Foes | Target::Others) {
            let split = b.skill == VOLLEY && self.sides[foe][..2].iter().all(|v| v.hp > 0);
            for j in 0..2 {
                dealt += self.hit(u, (foe, j), m, split)
            }
            if b.skill == TREMOR {
                dealt += self.hit(u, (side, 1 - slot), m, false)
            }
        } else {
            let j = target as usize;
            let j = if self.sides[foe][j].hp > 0 { j } else { 1 - j };
            dealt = self.hit(u, (foe, j), m, false)
        }
        if u.item == SHELL_BELL && dealt > 0 {
            self.heal(p, 1.max(dealt / 8), "Shell Bell")
        }
        if m.struggle && dealt > 0 {
            self.hurt(p, 1.max(dealt / 4), " recoil");
        }
    }

    fn residuals(&mut self) {
        for p in ACTIVE {
            let u = self.unit(p);
            if u.hp == 0 {
                continue;
            }
            self.sides[p.0][p.1].guard = false;
            let hp = self.builds[u.id].stats[0];
            if u.item == LEFTOVERS {
                self.heal(p, 1.max(hp / 16), "Leftovers")
            }
            if u.status == 1 {
                self.hurt(p, 1.max(hp / 8), " burn");
            }
        }
        if self.duration > 0 {
            self.duration -= 1;
            if self.duration == 0 {
                self.weather = 0
            }
        }
    }

    fn outcome(&self) -> i32 {
        let defeated = |side: usize| i32::from(self.sides[side].iter().all(|u| u.hp == 0));
        2 * defeated(0) + defeated(1)
    }

    fn reduce(&mut self, e: &Event) -> Result<(), Error> {
        match *e {
            TurnStarted(t) => self.schedule(t),
            Acted(o) => self.act(o),
            Replaced(p, b) => self.replace(p, b),
            BerryUsed(p) => {
                self.sides[p.0][p.1].item = 0;
                self.heal(p, 30, "Berry")
            }
            Residuals => self.residuals(),
            TurnEnded => {
                self.result = self.outcome();
                self.queue = Schedule::new();
                self.next = None;
                self.turn = self.turn.checked_add(1).ok_or(Error::Overflow)?
            }
        }
        Ok(())
    }
}

fn build(
    seed: u64,
    builds: [Build; 12],
    picks: [usize; 8],
) -> Result<Game<State, Turn, Event>, Error> {
    if !builds.iter().all(Build::valid)
        || picks
            .iter()
            .enumerate()
            .any(|(i, &id)| id / 6 != i / 4 || picks[..i].contains(&id))
    {
        return Err(Error::InvalidRules);
    }
    let sides = std::array::from_fn(|side| {
        std::array::from_fn(|slot| {
            let id = picks[4 * side + slot];
            Unit {
                id,
                hp: builds[id].stats[0],
                item: builds[id].item,
                status: 0,
                pp: [15, 15, 10, 10],
                guard: false,
                chain: 0,
            }
        })
    });
    let initial = State {
        builds,
        sides,
        turn: 1,
        weather: 0,
        duration: 0,
        result: 0,
        rng: Rng::new(seed),
        ai: Rng::new(seed ^ 0xfdea744f19492c9b),
        queue: Schedule::new(),
        next: None,
        log: vec![],
    };
    let mut rules = Game::builder(initial)
        .require(State::legal)
        .command(|_, t| Ok(TurnStarted(*t)))
        .reduce(State::reduce)
        .invariant(|s| {
            s.sides.iter().flatten().all(|u| {
                (0..=s.builds[u.id].stats[0]).contains(&u.hp)
                    && u.chain <= 10
                    && u.pp.iter().all(|&n| n >= 0)
            })
        });
    for p in ACTIVE {
        rules = rules
            .immediate(20, move |s, e| {
                if !matches!(e, Acted(_) | Residuals) || s.unit(p).hp != 0 {
                    return None;
                }
                (2..4)
                    .find(|&i| s.sides[p.0][i].hp > 0)
                    .map(|i| Replaced(p, i))
            })
            .immediate(10, move |s, e| {
                let u = s.unit(p);
                (matches!(e, Acted(_) | Residuals)
                    && u.hp > 0
                    && u.item == BERRY
                    && u.hp * 2 <= s.builds[u.id].stats[0])
                    .then_some(BerryUsed(p))
            });
    }
    rules
        .react(|s, e| match e {
            TurnStarted(_) => s.next.map(Acted),
            Acted(_) if s.outcome() != 0 => Some(TurnEnded),
            Acted(_) => Some(s.next.map_or(Residuals, Acted)),
            Residuals => Some(TurnEnded),
            _ => None,
        })
        .build()
}

fn main() {
    let mut args = std::env::args().skip(1);
    let arg = args.next().unwrap_or_else(|| "42".into());
    let Some(seed) = arg
        .parse::<u64>()
        .ok()
        .filter(|_| !arg.starts_with('+') && args.next().is_none())
    else {
        eprintln!("Usage: mooncall [unsigned seed]");
        std::process::exit(1)
    };
    let roster = [
        Build::new(WATER, GHOST, FIGHTING, RAIN, SWIFT_SWIM, LEFTOVERS),
        Build::new(FIRE, DARK, BUG, VOLLEY, 0, SHELL_BELL),
        Build::new(GRASS, -1, GROUND, PARALYZE, 0, BERRY),
        Build::new(ELECTRIC, -1, FLYING, QUICK, SWIFT_SWIM, BERRY),
        Build::new(ROCK, -1, WATER, TREMOR, 0, 0),
        Build::new(GROUND, -1, BUG, TREMOR, 0, 0),
        Build::new(ICE, GROUND, ROCK, TREMOR, 0, BERRY),
        Build::new(FIGHTING, ROCK, FIRE, QUICK, 0, LEFTOVERS),
        Build::new(DRAGON, -1, ICE, SUN, LEVITATE, SHELL_BELL),
        Build::new(GHOST, -1, PSYCHIC, BURN, 0, BERRY),
        Build::new(NORMAL, -1, BUG, VOLLEY, 0, 0),
        Build::new(PSYCHIC, -1, GRASS, PARALYZE, 0, 0),
    ];
    let mut demo = build(seed, roster, PICKS).unwrap().create();
    println!("Mooncall / seed {seed}");
    while demo.state().result == 0 && demo.state().turn <= 200 {
        let n = demo.state().turn;
        println!("\nTurn {n}");
        let t = if n == 1 {
            [(2, 0), (-1, 3), (2, 0), (3, 0)]
        } else {
            AUTO
        };
        demo.submit(t).unwrap();
        for report in &demo.state().log {
            println!("  {}", report.text)
        }
    }
    let result = match demo.state().result {
        1 => "A wins",
        2 => "B wins",
        3 => "Draw",
        _ => std::process::exit(4),
    };
    println!(
        "\n{result} in {} turns, {} events.",
        demo.commands().len(),
        demo.events().len()
    );
}
