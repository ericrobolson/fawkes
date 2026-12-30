#![doc = include_str!("../README.md")]
#![forbid(unsafe_code)]
mod random;
mod schedule;
pub use random::Rng;
pub use schedule::{OrderKey, Schedule};
use std::{cmp::Reverse, sync::Arc};

/// Common game definition and session types.
pub mod prelude {
    pub use crate::{Error, Game, OrderKey, Rng, Schedule, Session};
}

/// Build and submission failures. Values 1 through 4 match the C++ browser ABI.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u32)]
pub enum Error {
    /// A guard or command handler rejected the intent.
    Rejected = 1,
    /// An initial or staged state failed a check.
    Invariant,
    /// A submission emitted more events than its budget.
    Limit,
    /// A reducer reported an arithmetic overflow.
    Overflow,
    /// Missing or duplicate handlers, or invalid game configuration.
    InvalidRules,
}

impl std::fmt::Display for Error {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{self:?}")
    }
}

impl std::error::Error for Error {}

/// Reducers can be infallible or return a transactional failure.
pub trait Reduction {
    /// Convert the reducer outcome to a fallible result.
    fn result(self) -> Result<(), Error>;
}

impl Reduction for () {
    fn result(self) -> Result<(), Error> {
        Ok(())
    }
}

impl Reduction for Result<(), Error> {
    fn result(self) -> Result<(), Error> {
        self
    }
}

type Rule<S, T, R> = Box<dyn Fn(&S, &T) -> R + Send + Sync>;
type Check<S> = Box<dyn Fn(&S) -> bool + Send + Sync>;
type Reducer<S, E> = Box<dyn Fn(&mut S, &E) -> Result<(), Error> + Send + Sync>;
type Reaction<S, E> = (i32, Rule<S, E, Option<E>>);

struct Rules<S, C, E> {
    initial: S,
    guards: Vec<Rule<S, C, bool>>,
    emit: Rule<S, C, Result<E, Error>>,
    reduce: Option<Reducer<S, E>>,
    checks: Vec<Check<S>>,
    immediate: Vec<Reaction<S, E>>,
    deferred: Vec<Reaction<S, E>>,
}

/// Frozen rules shared by independent sessions.
pub struct Game<S, C, E>(Arc<Rules<S, C, E>>);
impl<S, C, E> Clone for Game<S, C, E> {
    fn clone(&self) -> Self {
        Self(self.0.clone())
    }
}

impl<S, C, E> Game<S, C, E> {
    /// Start a definition with the initial state for each match.
    pub fn builder(initial: S) -> Builder<S, C, E> {
        Builder {
            rules: Rules {
                initial,
                guards: vec![],
                emit: Box::new(|_, _| Err(Error::InvalidRules)),
                reduce: None,
                checks: vec![],
                immediate: vec![],
                deferred: vec![],
            },
            has_command: false,
            invalid: false,
        }
    }

    /// Clone the initial state and start empty journals.
    pub fn create(&self) -> Session<S, C, E>
    where
        S: Clone,
    {
        Session {
            game: self.clone(),
            state: self.0.initial.clone(),
            commands: vec![],
            events: vec![],
        }
    }
}

/// Register one exhaustive command handler and at most one reducer.
pub struct Builder<S, C, E> {
    rules: Rules<S, C, E>,
    has_command: bool,
    invalid: bool,
}

impl<S, C, E> Builder<S, C, E> {
    /// Guards short-circuit in registration order.
    pub fn require(mut self, f: impl Fn(&S, &C) -> bool + Send + Sync + 'static) -> Self {
        self.rules.guards.push(Box::new(f));
        self
    }

    /// Emit the first event or reject the request.
    pub fn command(
        mut self,
        f: impl Fn(&S, &C) -> Result<E, Error> + Send + Sync + 'static,
    ) -> Self {
        self.invalid |= self.has_command;
        self.has_command = true;
        self.rules.emit = Box::new(f);
        self
    }

    /// The only callback given mutable access to staged state.
    pub fn reduce<R: Reduction>(
        mut self,
        f: impl Fn(&mut S, &E) -> R + Send + Sync + 'static,
    ) -> Self {
        self.invalid |= self.rules.reduce.is_some();
        self.rules.reduce = Some(Box::new(move |s, e| f(s, e).result()));
        self
    }

    /// Check the initial state and every reduction before any reactions.
    pub fn invariant(mut self, f: impl Fn(&S) -> bool + Send + Sync + 'static) -> Self {
        self.rules.checks.push(Box::new(f));
        self
    }

    /// Return Some(child) to interrupt the parent. Higher priorities run first.
    pub fn immediate(
        mut self,
        priority: i32,
        f: impl Fn(&S, &E) -> Option<E> + Send + Sync + 'static,
    ) -> Self {
        self.rules.immediate.push((priority, Box::new(f)));
        self
    }

    /// Construct a follow-up now for execution after immediate work drains.
    pub fn deferred(
        mut self,
        priority: i32,
        f: impl Fn(&S, &E) -> Option<E> + Send + Sync + 'static,
    ) -> Self {
        self.rules.deferred.push((priority, Box::new(f)));
        self
    }

    /// Shorthand for deferred at priority zero. Return None to skip.
    pub fn react(self, f: impl Fn(&S, &E) -> Option<E> + Send + Sync + 'static) -> Self {
        self.deferred(0, f)
    }

    /// Validate handlers and initial state, then freeze the rules.
    pub fn build(mut self) -> Result<Game<S, C, E>, Error> {
        if self.invalid || !self.has_command {
            return Err(Error::InvalidRules);
        }
        if !self.rules.checks.iter().all(|f| f(&self.rules.initial)) {
            return Err(Error::Invariant);
        }
        self.rules.immediate.sort_by_key(|(p, _)| Reverse(*p));
        Ok(Game(Arc::new(self.rules)))
    }
}

/// One match. Clone to branch at the current state with both histories.
#[derive(Clone)]
pub struct Session<S, C, E> {
    game: Game<S, C, E>,
    state: S,
    commands: Vec<C>,
    events: Vec<E>,
}

impl<S: Clone, C, E> Session<S, C, E> {
    /// Last committed state. Clone it to keep a snapshot.
    pub fn state(&self) -> &S {
        &self.state
    }

    /// Accepted commands in submission order.
    pub fn commands(&self) -> &[C] {
        &self.commands
    }

    /// Committed events in execution order across all submissions.
    pub fn events(&self) -> &[E] {
        &self.events
    }

    /// Resolve up to 64 events, including the first.
    pub fn submit(&mut self, cmd: C) -> Result<(), Error> {
        self.submit_with_budget(cmd, 64)
    }

    /// Budget is charged at emission, even for pending work. Errors discard all staged changes.
    pub fn submit_with_budget(&mut self, cmd: C, budget: u32) -> Result<(), Error> {
        let rules = &self.game.0;
        if !rules.guards.iter().all(|guard| guard(&self.state, &cmd)) {
            return Err(Error::Rejected);
        }
        let first = (rules.emit)(&self.state, &cmd)?;
        let mut remaining = budget.checked_sub(1).ok_or(Error::Limit)?;
        let mut state = self.state.clone();
        let mut log = Vec::new();
        let mut queue = Schedule::new();
        // Each suspended frame holds a journal index and the next sibling to try.
        let mut stack = Vec::new();
        let mut pending = Some(first);
        loop {
            if let Some(event) = pending.take() {
                if let Some(reduce) = &rules.reduce {
                    reduce(&mut state, &event)?;
                }
                if !rules.checks.iter().all(|f| f(&state)) {
                    return Err(Error::Invariant);
                }
                stack.push((log.len(), 0));
                log.push(event);
            }
            let Some((index, cursor)) = stack.last_mut() else {
                break;
            };
            let event = &log[*index];
            while let Some((_, emit)) = rules.immediate.get(*cursor) {
                *cursor += 1;
                if let Some(child) = emit(&state, event) {
                    remaining = remaining.checked_sub(1).ok_or(Error::Limit)?;
                    pending = Some(child);
                    break;
                }
            }
            if pending.is_some() {
                continue;
            }
            for &(priority, ref emit) in &rules.deferred {
                if let Some(child) = emit(&state, event) {
                    remaining = remaining.checked_sub(1).ok_or(Error::Limit)?;
                    queue.add(
                        child,
                        OrderKey {
                            priority,
                            ..Default::default()
                        },
                    );
                }
            }
            stack.pop();
            if stack.is_empty() {
                pending = queue.pop();
            }
        }
        self.state = state;
        self.commands.push(cmd);
        self.events.extend(log);
        Ok(())
    }
}
