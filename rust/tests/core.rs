use fawkes::prelude::*;

#[test]
fn definitions_and_guards() {
    type G = Game<i32, i32, i32>;
    assert!(G::builder(0).build().is_err());
    assert!(G::builder(0)
        .command(|_, c| Ok(*c))
        .command(|_, c| Ok(*c))
        .build()
        .is_err());
    assert!(G::builder(0)
        .command(|_, c| Ok(*c))
        .reduce(|_, _| ())
        .reduce(|_, _| ())
        .build()
        .is_err());
    assert!(G::builder(0)
        .command(|_, c| Ok(*c))
        .invariant(|_| false)
        .build()
        .is_err());
    let mut s = G::builder(0)
        .require(|_, c| *c > 0)
        .require(|_, c| {
            assert!(*c > 0);
            true
        })
        .command(|_, c| Ok(*c))
        .build()
        .unwrap()
        .create();
    assert_eq!(s.submit_with_budget(0, 0), Err(Error::Rejected));
    assert_eq!(s.submit_with_budget(1, 0), Err(Error::Limit));
    s.submit(1).unwrap();
    assert_eq!(s.events(), [1]);
}

#[test]
fn depth_first_then_global_priority_with_fifo_ties() {
    let mut s = Game::<Vec<i32>, (), i32>::builder(vec![])
        .command(|_, _| Ok(0))
        .reduce(|s, e| s.push(*e))
        .immediate(0, |s, e| (*e == 0 && s.last() == Some(&2)).then_some(3))
        .immediate(5, |_, e| (*e == 0).then_some(1))
        .immediate(5, |_, e| (*e == 0).then_some(2))
        .immediate(0, |_, e| (*e == 1).then_some(11))
        .react(|_, e| (*e == 1).then_some(4))
        .deferred(1, |s, e| (*e == 0).then_some(s.len() as i32))
        .deferred(2, |_, e| (*e == 5).then_some(6))
        .react(|s, e| (*e == 0 && s.len() == 5).then_some(7))
        .build()
        .unwrap()
        .create();
    assert_eq!(s.submit_with_budget((), 8), Err(Error::Limit));
    assert!(s.state().is_empty());
    s.submit_with_budget((), 9).unwrap();
    assert_eq!(s.events(), [0, 1, 11, 2, 3, 5, 6, 4, 7]);
    assert_eq!(s.events(), s.state());
}

#[test]
fn atomic_draws_and_replay() {
    let game = Game::<_, i32, i32>::builder((Rng::new(177), Schedule::new(), 0i32))
        .command(|_, c| Ok(*c))
        .reduce(|(rng, q, n), e| {
            q.add(
                rng.roll(20),
                OrderKey {
                    tie_breaker: rng.next_u64(),
                    ..Default::default()
                },
            );
            *n = n.checked_add(*e).ok_or(Error::Overflow)?;
            Ok(())
        })
        .invariant(|s| s.2 >= 0)
        .react(|_, e| (*e == 2).then_some(-10))
        .build()
        .unwrap();
    let mut s = game.create();
    s.submit(1).unwrap();
    let before = s.state().clone();
    assert_eq!(s.submit(2), Err(Error::Invariant));
    assert_eq!(s.submit(i32::MAX), Err(Error::Overflow));
    assert_eq!(s.submit_with_budget(2, 1), Err(Error::Limit));
    assert_eq!(*s.state(), before);
    assert_eq!(s.commands(), [1]);
    assert_eq!(s.events(), [1]);
    let mut copy = game.create();
    for c in s.commands() {
        copy.submit(*c).unwrap();
    }
    assert_eq!(copy.state(), s.state());
}

#[test]
fn iterative_stack_and_default_limit() {
    let mut s = Game::<_, u32, u32>::builder(())
        .command(|_, c| Ok(*c))
        .immediate(0, |_, e| e.checked_sub(1))
        .build()
        .unwrap()
        .create();
    assert_eq!(s.submit(64), Err(Error::Limit));
    s.submit(63).unwrap();
    s.submit_with_budget(50000, 50001).unwrap();
    assert_eq!(s.events().len(), 50065);
}

#[test]
fn cpp_rng_vectors() {
    let mut r = Rng::default();
    assert_eq!(
        [r.next_u64(), r.next_u64(), r.next_u64()],
        [0x99ec5f36cb75f2b4, 0xbf6e1f784956452a, 0x1a5f849d4933e6e0]
    );
    let mut copy = r;
    assert_eq!((r.uniform(0), r.roll(0), r.range(9, 8)), (0, 0, 9));
    assert!(!r.chance(1, 0) && !r.chance(0, 5) && r.chance(3, 3));
    assert_eq!(r, copy);
    assert_eq!(r.range(0, u32::MAX), copy.next_u64() as u32);
    assert_eq!(r.roll(20), 1 + copy.uniform(20));
    assert_eq!(r.chance(1, 16), copy.uniform(16) == 0);
    let mut a = [1, 2, 3, 4, 5];
    let mut b = a;
    r.shuffle(&mut a);
    copy.shuffle(&mut b);
    assert_eq!(a, b);
    assert_ne!(a, [1, 2, 3, 4, 5]);
}
#[test]
fn stable_schedule() {
    let mut q = Schedule::new();
    for (i, (phase, priority, initiative, tie_breaker)) in [
        (1, 0, 0, 0),
        (0, -1, 0, 0),
        (0, 1, 1, 0),
        (0, 1, 2, 3),
        (0, 1, 2, 1),
        (0, 1, 2, 1),
    ]
    .into_iter()
    .enumerate()
    {
        q.add(
            i,
            OrderKey {
                phase,
                priority,
                initiative,
                tie_breaker,
            },
        );
    }
    assert_eq!(q.len(), 6);
    assert_eq!(
        std::iter::from_fn(|| q.pop()).collect::<Vec<_>>(),
        [4, 5, 3, 2, 1, 0]
    );
    assert!(q.is_empty());
}

#[test]
fn failed_pending_work_never_reduces_and_branches_are_independent() {
    let game = Game::<_, u32, u32>::builder(0)
        .command(|_, &n| if n == 0 { Err(Error::Rejected) } else { Ok(n) })
        .reduce(|s, &n| {
            if n == 99 {
                return Err(Error::Overflow);
            }
            *s += n;
            Ok(())
        })
        .react(|_, &n| (n == 2).then_some(99))
        .react(|_, &n| (n == 2).then_some(3))
        .build()
        .unwrap();
    let mut a = game.create();
    a.submit(1).unwrap();
    let mut b = a.clone();
    assert_eq!(a.submit(0), Err(Error::Rejected));
    assert_eq!(a.submit_with_budget(2, 2), Err(Error::Limit));
    assert_eq!(a.submit(2), Err(Error::Overflow));
    b.submit(3).unwrap();
    assert_eq!(
        (*a.state(), a.commands(), a.events()),
        (1, &[1][..], &[1][..])
    );
    assert_eq!(
        (*b.state(), b.commands(), b.events()),
        (4, &[1, 3][..], &[1, 3][..])
    );
}
