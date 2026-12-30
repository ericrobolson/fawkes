use super::*;

#[test]

fn all_throws() {
    for (a, row) in [[0, 2, 1], [1, 0, 2], [2, 1, 0]].into_iter().enumerate() {
        for (b, w) in row.into_iter().enumerate() {
            let mut s = build(0).unwrap().create();
            act(&mut s, a as u32, b as u32).unwrap();
            assert_eq!(read(s.state(), 4, 0), w);
        }
    }
    let mut s = build(0).unwrap().create();
    assert_eq!(act(&mut s, 3, 1), Err(Error::Rejected));
    for _ in 0..3 {
        act(&mut s, 0, 2).unwrap();
    }
    assert_eq!(act(&mut s, 1, 2), Err(Error::Rejected));
    assert_eq!(s.events().len(), 6);
}
