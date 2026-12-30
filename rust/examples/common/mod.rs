use super::*;

// Native smoke run. Accept action/argument pairs after the seed.
#[cfg(not(target_arch = "wasm32"))]
#[allow(dead_code)]
pub fn run() {
    let mut args = std::env::args()
        .skip(1)
        .map(|n| n.parse::<u32>().expect("expected an unsigned integer"));
    let mut s = build(args.next().unwrap_or(DEFAULT))
        .expect("invalid initial value")
        .create();
    let moves = if args.len() == 0 {
        DEMO.to_vec()
    } else {
        let mut moves = vec![];
        while let Some(a) = args.next() {
            moves.push((a, args.next().expect("missing argument")));
        }
        moves
    };
    for (a, b) in moves {
        let result = act(&mut s, a, b);
        println!(
            "{a} {b} {result:?}  events={}  fields={:?}",
            s.events().len(),
            (0..=5).map(|f| read(s.state(), f, 0)).collect::<Vec<_>>()
        );
    }
}

// Same exports as the C++ reactor. Handles are indices, never raw pointers.
#[cfg(target_arch = "wasm32")]
mod browser {
    use super::*;
    use std::cell::RefCell;
    thread_local! {static SESSIONS:RefCell<Vec<Option<Match>>>=const {RefCell::new(Vec::new())};}
    #[no_mangle]
    pub extern "C" fn _initialize() {}
    #[no_mangle]
    pub extern "C" fn create(seed: u32) -> usize {
        let Ok(game) = build(seed) else { return 0 };
        SESSIONS.with_borrow_mut(|all| {
            let i = all.iter().position(Option::is_none).unwrap_or(all.len());
            if i == all.len() {
                all.push(None)
            }
            all[i] = Some(game.create());
            i + 1
        })
    }

    #[no_mangle]
    pub extern "C" fn destroy(id: usize) {
        SESSIONS.with_borrow_mut(|all| {
            if let Some(slot) = all.get_mut(id.wrapping_sub(1)) {
                *slot = None
            }
        })
    }

    fn with(id: usize, f: impl FnOnce(&mut Match) -> u32) -> u32 {
        SESSIONS.with_borrow_mut(|all| f(all[id - 1].as_mut().unwrap()))
    }

    #[no_mangle]
    pub extern "C" fn submit(id: usize, a: u32, b: u32) -> u32 {
        with(id, |s| act(s, a, b).err().map_or(0, |e| e as u32))
    }

    #[no_mangle]
    pub extern "C" fn read_value(id: usize, field: u32, index: u32) -> u32 {
        with(id, |s| read(s.state(), field, index))
    }

    #[no_mangle]
    pub extern "C" fn event_count(id: usize) -> u32 {
        with(id, |s| s.events().len() as u32)
    }
}
