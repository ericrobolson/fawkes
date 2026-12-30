// Numeric IDs match the C++ roster format.
pub const NORMAL: i32 = 0;
pub const FIRE: i32 = 1;
pub const WATER: i32 = 2;
pub const ELECTRIC: i32 = 3;
pub const GRASS: i32 = 4;
pub const ICE: i32 = 5;
pub const FIGHTING: i32 = 6;
pub const POISON: i32 = 7;
pub const GROUND: i32 = 8;
pub const FLYING: i32 = 9;
pub const PSYCHIC: i32 = 10;
pub const BUG: i32 = 11;
pub const ROCK: i32 = 12;
pub const GHOST: i32 = 13;
pub const DRAGON: i32 = 14;
pub const DARK: i32 = 15;
pub const STEEL: i32 = 16;
pub const VOLLEY: i32 = 0;
pub const TREMOR: i32 = 1;
pub const RAIN: i32 = 2;
pub const SUN: i32 = 3;
pub const BURN: i32 = 4;
pub const PARALYZE: i32 = 5;
pub const QUICK: i32 = 6;
pub const SWIFT_SWIM: i32 = 1;
pub const CHLOROPHYLL: i32 = 2;
pub const LEVITATE: i32 = 3;
pub const LEFTOVERS: i32 = 1;
pub const BERRY: i32 = 2;
pub const SHELL_BELL: i32 = 3;
use super::Build;
// Weak, resistant and immune defenders for each attacking type.
const CHART: [(&[i32], &[i32], &[i32]); 17] = [
    (&[], &[ROCK, STEEL], &[GHOST]),
    (&[GRASS, ICE, BUG, STEEL], &[FIRE, WATER, ROCK, DRAGON], &[]),
    (&[FIRE, GROUND, ROCK], &[WATER, GRASS, DRAGON], &[]),
    (&[WATER, FLYING], &[ELECTRIC, GRASS, DRAGON], &[GROUND]),
    (
        &[WATER, GROUND, ROCK],
        &[FIRE, GRASS, POISON, FLYING, BUG, DRAGON, STEEL],
        &[],
    ),
    (
        &[GRASS, GROUND, FLYING, DRAGON],
        &[FIRE, WATER, ICE, STEEL],
        &[],
    ),
    (
        &[NORMAL, ICE, ROCK, DARK, STEEL],
        &[POISON, FLYING, PSYCHIC, BUG],
        &[GHOST],
    ),
    (&[GRASS], &[POISON, GROUND, ROCK, GHOST], &[STEEL]),
    (
        &[FIRE, ELECTRIC, POISON, ROCK, STEEL],
        &[GRASS, BUG],
        &[FLYING],
    ),
    (&[GRASS, FIGHTING, BUG], &[ELECTRIC, ROCK, STEEL], &[]),
    (&[FIGHTING, POISON], &[PSYCHIC, STEEL], &[DARK]),
    (
        &[GRASS, PSYCHIC, DARK],
        &[FIRE, FIGHTING, POISON, FLYING, GHOST, STEEL],
        &[],
    ),
    (&[FIRE, ICE, FLYING, BUG], &[FIGHTING, GROUND, STEEL], &[]),
    (&[PSYCHIC, GHOST], &[DARK, STEEL], &[NORMAL]),
    (&[DRAGON], &[STEEL], &[]),
    (&[PSYCHIC, GHOST], &[FIGHTING, DARK, STEEL], &[]),
    (&[ICE, ROCK], &[FIRE, WATER, ELECTRIC, STEEL], &[]),
];
pub fn quarters(element: i32, target: Build) -> i32 {
    if element == GROUND && target.ability == LEVITATE {
        return 0;
    }
    let (weak, resist, immune) = CHART[element as usize];
    let mut n = 4;
    for t in [target.primary, target.secondary] {
        if immune.contains(&t) {
            return 0;
        }
        if weak.contains(&t) {
            n *= 2
        }
        if resist.contains(&t) {
            n /= 2
        }
    }
    n
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Target {
    Single,
    SelfOnly,
    Foes,
    Others,
    Field,
}

#[derive(Clone, Copy)]
pub struct Move {
    pub name: &'static str,
    pub element: i32,
    pub power: i32,
    pub target: Target,
    pub struggle: bool,
}

impl Move {
    pub fn physical(self) -> bool {
        self.power > 0
            && matches!(
                self.element,
                NORMAL | FIGHTING | FLYING | POISON | GROUND | ROCK | BUG | GHOST | STEEL
            )
    }

    pub fn quarters_against(self, b: Build) -> i32 {
        if self.power == 0 {
            -1
        } else if self.struggle {
            4
        } else {
            quarters(self.element, b)
        }
    }
}

pub fn move_info(b: Build, index: i32) -> Move {
    use Target::*;
    let (name, element, power, target) = match index {
        0 => ("Strike", b.primary, 80, Single),
        1 => ("Pulse", b.coverage, 70, Single),
        2 => match b.skill {
            VOLLEY => ("Volley", b.primary, 85, Foes),
            TREMOR => ("Tremor", GROUND, 100, Others),
            RAIN => ("Rain", NORMAL, 0, Field),
            SUN => ("Sun", NORMAL, 0, Field),
            BURN => ("Burn", NORMAL, 0, Single),
            PARALYZE => ("Paralyze", NORMAL, 0, Single),
            QUICK => ("Quick hit", NORMAL, 40, Single),
            _ => unreachable!(),
        },
        3 => ("Protect", NORMAL, 0, SelfOnly),
        4 => ("Struggle", NORMAL, 50, Single),
        _ => unreachable!(),
    };
    Move {
        name,
        element,
        power,
        target,
        struggle: index == 4,
    }
}
