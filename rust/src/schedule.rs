use std::cmp::Reverse;

/// Earlier phases, higher priorities, higher initiative, then smaller tie breakers.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct OrderKey {
    /// Lower phases run first.
    pub phase: u32,
    /// Higher priorities run first within a phase.
    pub priority: i32,
    /// Higher initiative breaks priority ties.
    pub initiative: u32,
    /// Lower values run first. Exact ties preserve insertion order.
    pub tie_breaker: u64,
}

impl OrderKey {
    fn rank(self) -> (u32, Reverse<i32>, Reverse<u32>, u64) {
        (
            self.phase,
            Reverse(self.priority),
            Reverse(self.initiative),
            self.tie_breaker,
        )
    }
}

/// Stable queue for small action batches. Linear insertion, constant-time pop.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Schedule<T>(Vec<(OrderKey, T)>);
impl<T> Default for Schedule<T> {
    fn default() -> Self {
        Self::new()
    }
}

impl<T> Schedule<T> {
    /// Create an empty queue.
    pub fn new() -> Self {
        Self(Vec::new())
    }

    /// Number of pending actions.
    pub fn len(&self) -> usize {
        self.0.len()
    }

    /// Whether the queue has no remaining actions.
    pub fn is_empty(&self) -> bool {
        self.0.is_empty()
    }

    /// Insert an action with a fixed ordering key.
    pub fn add(&mut self, action: T, key: OrderKey) {
        let at = self.0.partition_point(|(k, _)| k.rank() > key.rank());
        self.0.insert(at, (key, action));
    }

    /// Take the next action, or return None if empty.
    pub fn pop(&mut self) -> Option<T> {
        self.0.pop().map(|(_, a)| a)
    }
}
