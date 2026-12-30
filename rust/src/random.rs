/// SplitMix64-seeded xoshiro256**. Copying preserves the next draw.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Rng([u64; 4]);

impl Default for Rng {
    fn default() -> Self {
        Self::new(0)
    }
}

impl Rng {
    /// Seed a reproducible simulation stream.
    pub fn new(mut seed: u64) -> Self {
        Self(std::array::from_fn(|_| {
            seed = seed.wrapping_add(0x9e3779b97f4a7c15);
            let v = (seed ^ (seed >> 30)).wrapping_mul(0xbf58476d1ce4e5b9);
            let v = (v ^ (v >> 27)).wrapping_mul(0x94d049bb133111eb);
            v ^ (v >> 31)
        }))
    }

    /// Advance the generator and return all 64 bits.
    pub fn next_u64(&mut self) -> u64 {
        let w = &mut self.0;
        let result = w[1].wrapping_mul(5).rotate_left(7).wrapping_mul(9);
        let t = w[1] << 17;
        w[2] ^= w[0];
        w[3] ^= w[1];
        w[1] ^= w[2];
        w[0] ^= w[3];
        w[2] ^= t;
        w[3] = w[3].rotate_left(45);
        result
    }

    fn below(&mut self, n: u64) -> u64 {
        if n == 0 {
            return 0;
        }
        let threshold = n.wrapping_neg() % n;
        loop {
            let x = self.next_u64();
            if x >= threshold {
                return x % n;
            }
        }
    }

    /// Uniform draw below bound. Zero returns zero without drawing.
    pub fn uniform(&mut self, bound: u32) -> u32 {
        self.below(bound.into()) as u32
    }

    /// Inclusive range. Returns lo without drawing if hi <= lo.
    pub fn range(&mut self, lo: u32, hi: u32) -> u32 {
        if hi <= lo {
            lo
        } else {
            lo + self.below(u64::from(hi - lo) + 1) as u32
        }
    }

    /// Zero total is false. Certain and impossible outcomes consume no draws.
    pub fn chance(&mut self, successes: u32, total: u32) -> bool {
        total != 0 && successes != 0 && (successes >= total || self.uniform(total) < successes)
    }

    /// One-based die, or zero for zero sides.
    pub fn roll(&mut self, sides: u32) -> u32 {
        if sides == 0 {
            0
        } else {
            1 + self.uniform(sides)
        }
    }

    /// Shuffle a slice in place using Fisher-Yates.
    pub fn shuffle<T>(&mut self, values: &mut [T]) {
        for i in (1..values.len()).rev() {
            values.swap(i, self.below(i as u64 + 1) as usize)
        }
    }
}
