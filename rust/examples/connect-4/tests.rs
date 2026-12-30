use super::*;

#[test]

fn lines_draw_and_invalid_columns() {
    for (moves, result) in [
        ("0616263", 1),
        ("01012121", 2),
        ("01123223533", 1),
        ("65543443133", 1),
        ("465266640012216612324434030254333100551155", 3),
    ] {
        let mut s = build(0).unwrap().create();
        for n in moves.bytes() {
            act(&mut s, (n - b'0').into(), 0).unwrap();
        }
        assert_eq!(read(s.state(), 0, 0), result);
        assert_eq!(act(&mut s, 0, 0), Err(Error::Rejected));
        assert_eq!(s.events().len(), moves.len() + 1);
    }
    let mut s = build(0).unwrap().create();
    for _ in 0..6 {
        act(&mut s, 0, 0).unwrap();
    }
    for col in [0, 7, u32::MAX] {
        assert_eq!(act(&mut s, col, 0), Err(Error::Rejected));
    }
}
