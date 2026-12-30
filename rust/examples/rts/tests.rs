use super::*;

#[test]

fn combat_and_replay() {
    for n in [0, 3, 50002] {
        assert!(build(n).is_err());
    }
    build(50000)
        .unwrap()
        .create()
        .submit(Command::Tick)
        .unwrap();
    let game = build(500).unwrap();
    let mut s = game.create();
    assert!(act(&mut s, 1, 1024 * 576).is_err());
    act(&mut s, 1, 0).unwrap();
    assert_eq!(read(s.state(), 5, 0), 72 * 1024 + 64);
    for _ in 0..149 {
        s.submit(Command::Tick).unwrap();
    }
    let before = s.state().clone();
    assert_eq!(s.submit_with_budget(Command::Tick, 1), Err(Error::Limit));
    assert_eq!(*s.state(), before);
    s.submit(Command::Tick).unwrap();
    assert!(s.state().score[1] > 0);
    act(&mut s, 1, 288 * 1024 + 512).unwrap();
    for _ in 0..300 {
        s.submit(Command::Tick).unwrap();
    }
    assert!(s.state().kills.iter().all(|&k| k > 0));
    assert!(s
        .state()
        .units
        .iter()
        .all(|u| u.x < 1024 && u.y < 576 && (1..=4).contains(&u.hp)));
    let mut copy = game.create();
    for &cmd in s.commands() {
        copy.submit(cmd).unwrap();
    }
    assert_eq!(s.state(), copy.state());
    assert_eq!(s.events(), copy.events());
}
