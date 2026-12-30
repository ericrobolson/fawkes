use super::*;

#[test]

fn swap_and_rollback() {
    let mut s = build(0).unwrap().create();
    assert!(act(&mut s, 3, 0).is_err());
    assert!(act(&mut s, 6, 1).is_err());
    let reserve = s.state().deck[6];
    act(&mut s, 1, 1).unwrap();
    assert_eq!(s.state().deck[1], reserve);
    act(&mut s, 1, 0).unwrap();
    assert!(act(&mut s, 3, 1).is_err());
    let before = s.state().clone();
    assert_eq!(s.submit_with_budget(Command::Play(3), 2), Err(Error::Limit));
    assert_eq!(*s.state(), before);
    assert_eq!(s.events().len(), 2);
    act(&mut s, 3, 0).unwrap();
    assert!(!s.state().exchanged);
    assert_eq!(
        combine(Card(3, 2), Card(2, 3)),
        Volley {
            damage: 10,
            ward: 0,
            heal: 2
        }
    );
    assert_eq!(
        combine(Card(1, 2), Card(1, 1)),
        Volley {
            damage: 3,
            ward: 10,
            heal: 0
        }
    );
}

#[test]

fn endings() {
    for (seed, outcome) in [(0, 1), (1, 3), (2, 2)] {
        let mut s = build(seed).unwrap().create();
        for i in 0..22 {
            if read(s.state(), 0, 0) != 0 {
                break;
            }
            let slot = (3 * (i % 2)..6)
                .find(|&j| read(s.state(), 7, j) > 0)
                .unwrap();
            act(&mut s, slot, 0).unwrap();
        }
        assert_eq!(read(s.state(), 0, 0), outcome);
        assert!(act(&mut s, 0, 0).is_err());
        assert!(matches!(s.events().last(), Some(Event::Ended(_))));
    }
}
