use super::*;

#[test]

fn all_pairs() {
    let mut matches = 0;
    let mut turns = 0;
    for a in 0..17 {
        for b in a..17 {
            let roster = std::array::from_fn(|i| {
                let i = i as i32;
                let p = (a + i) % 17;
                Build::new(
                    p,
                    if a == b { -1 } else { (b + i) % 17 },
                    (p + 4) % 17,
                    i % 7,
                    i % 4,
                    (i + 1) % 4,
                )
            });
            let game = build(matches, roster, PICKS).unwrap();
            let mut live = game.create();
            while live.state().result == 0 && live.state().turn <= 250 {
                live.submit(AUTO).unwrap();
                turns += 1;
            }
            assert_ne!(live.state().result, 0);
            assert!(live.submit(AUTO).is_err());
            let mut replay = game.create();
            for &cmd in live.commands() {
                replay.submit(cmd).unwrap();
            }
            assert_eq!(live.state(), replay.state());
            assert_eq!(live.events(), replay.events());
            matches += 1;
        }
    }
    assert_eq!((matches, turns), (153, 951));
}

fn line(s: &State, prefix: &str) -> usize {
    s.log
        .iter()
        .position(|r| r.text.starts_with(prefix))
        .unwrap()
}

fn battle(roster: [Build; 12]) -> Session<State, Turn, Event> {
    build(42, roster, PICKS).unwrap().create()
}

#[test]

fn rollback() {
    let mut r = [Build::default(); 12];
    assert!(build(1, r, [0, 0, 1, 2, 6, 7, 8, 9]).is_err());
    assert!(build(1, r, [0, 1, 2, 6, 7, 8, 9, 10]).is_err());
    r[0].stats[2] = 0;
    assert!(build(1, r, PICKS).is_err());
    r[0].stats[2] = 100;
    let g = build(1, r, PICKS).unwrap();
    let mut s = g.create();
    for action in [(0, 4), (4, 0), (3, 1), (-3, 0)] {
        let mut t = AUTO;
        t[0] = action;
        assert_eq!(s.submit(t), Err(Error::Rejected));
    }
    assert!(s.submit([(-1, 2), (-1, 2), (0, 0), (0, 1)]).is_err());
    for skill in [VOLLEY, TREMOR, RAIN, SUN] {
        r[0].skill = skill;
        let mut b = battle(r);
        let mut t = AUTO;
        t[0] = (2, 1);
        assert!(b.submit(t).is_err());
        t[0] = (2, 0);
        b.submit(t).unwrap();
    }
    assert_eq!(s.submit_with_budget(AUTO, 3), Err(Error::Limit));
    let mut clean = g.create();
    assert_eq!(s.state(), clean.state());
    assert!(s.commands().is_empty() && s.events().is_empty());
    s.submit(AUTO).unwrap();
    clean.submit(AUTO).unwrap();
    assert_eq!(s.state(), clean.state());
}

#[test]

fn scheduling() {
    let mut r = [Build::default(); 12];
    r[0].stats[5] = 1;
    r[1].skill = QUICK;
    r[1].stats[5] = 2;
    r[6].stats[5] = 300;
    let mut b = battle(r);
    b.submit([(-1, 3), (2, 1), (0, 0), (3, 0)]).unwrap();
    let s = b.state();
    let a = &s.log[line(s, "A4 entered")];
    assert_eq!(
        (a.kind, a.slot, a.unit.id, a.unit.hp),
        (Kind::Entered, 0, 3, 150)
    );
    assert!(line(s, "A4 entered") < line(s, "B2 used Protect"));
    assert!(line(s, "B2 used Protect") < line(s, "A2 used Quick hit"));
    assert!(line(s, "B2 blocked") < line(s, "B1 used Strike"));
    assert!(s.sides[0][0].hp < 150);
    assert_eq!(s.sides[0][3].hp, 150);
    assert_eq!(s.sides[1][1].hp, 150);
}

#[test]

fn reactions() {
    let mut r = [Build::default(); 12];
    r[0].stats[5] = 160;
    r[1].stats[5] = 150;
    r[6].item = BERRY;
    r[6].stats[0] = 80;
    r[6].skill = RAIN;
    let focus = [(0, 0), (0, 0), (2, 0), (3, 0)];
    let mut b = battle(r);
    b.submit(focus).unwrap();
    let s = b.state();
    assert!(line(s, "A1 used Strike") < line(s, "B1 +30 HP (Berry)"));
    assert!(line(s, "B1 +30 HP") < line(s, "A2 used Strike"));
    assert_eq!(s.sides[1][0].item, 0);
    r[6].stats[0] = 1;
    let mut b = battle(r);
    b.submit(focus).unwrap();
    let s = b.state();
    assert!(line(s, "B1 fainted") < line(s, "B3 entered"));
    assert!(line(s, "B3 entered") < line(s, "A2 used Strike"));
    assert_eq!(s.sides[1][0].id, 8);
    assert!(s.sides[1][0].hp < 150);
    assert_eq!(s.weather, 0);
    assert_eq!(s.sides[1][2].item, BERRY);
    r[7].stats[0] = 1;
    let mut b = battle(r);
    b.submit([(2, 0), (3, 0), (0, 0), (0, 1)]).unwrap();
    let s = b.state();
    assert_eq!((s.sides[1][0].id, s.sides[1][1].id), (8, 9));
    assert_eq!(s.sides[0][0].hp, 150);
}

#[test]

fn mechanics() {
    let target = |p, q| Build::new(p, q, 0, 0, 0, 0);
    assert_eq!(quarters(WATER, target(GROUND, FIRE)), 16);
    assert_eq!(quarters(FIRE, target(ROCK, DRAGON)), 1);
    assert_eq!(quarters(GROUND, target(FIRE, FLYING)), 0);
    assert_eq!(quarters(GHOST, target(STEEL, -1)), 2);
    let ghost = target(GHOST, -1);
    for (i, n) in [(0, 0), (4, 4), (3, -1)] {
        assert_eq!(move_info(Build::default(), i).quarters_against(ghost), n);
    }
    assert!(move_info(ghost, 0).physical());
    assert!(!move_info(target(DARK, -1), 0).physical());
    let mut r = [Build::default(); 12];
    r[0].skill = RAIN;
    r[0].ability = SWIFT_SWIM;
    r[1].skill = TREMOR;
    r[6].ability = LEVITATE;
    r[6].skill = BURN;
    r[7].skill = PARALYZE;
    r[7].item = LEFTOVERS;
    let mut b = build(1, r, PICKS).unwrap().create();
    b.submit([(2, 0), (2, 0), (2, 0), (2, 1)]).unwrap();
    let s = b.state();
    assert_eq!((s.weather, s.duration), (1, 4));
    assert_eq!((s.speed(s.sides[0][0]), s.speed(s.sides[0][1])), (200, 25));
    assert_eq!(s.sides[1][0].hp, 150);
    assert!(line(s, "B1 immune") < line(s, "B2 +9 HP (Leftovers)"));
    assert!(line(s, "A1 -") < line(s, "B2 +9 HP"));
}
