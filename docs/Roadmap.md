# Development roadmap

Updated 2026-12-29 · [Project brief](ProjectBrief.md) · [Current state](CurrentState.md) · [Known issues](KnownIssues.md)

The goal is a challenging, fair Lunatic opponent across the roster. The immediate priority is repeatable testing. Keep the 3G.3 combat controller fixed during runner validation.

## Progress

| Milestone | Status |
| --- | --- |
| Room relay | Present on both branches |
| Stage 2 · CPU cabinet | Native CPU play demonstrated |
| Stages 3E–3G.3 · Difficulty and diagnostics | Custom local opponents and event reporting available on experimental |
| Stage 3J.1 · Offline duels | Individual fight and stall handling demonstrated in development |
| Stage 3J.2 · Automatic launch | [Source restoration](KnownIssues.md#build-02) and live verification pending |

## Automatic startup

Use these checks for Stage 3J.2 before expanding the schedule.

- [ ] Restore the missing headers and test tools. Run the suite and build the client from a fresh checkout.
- [ ] Learn a native title sequence and confirm the requested fighters, decks and stage at loading and first play.
- [ ] Reproduce the selection without human input. Require a fresh result record.
- [ ] Complete consecutive starts for an original pairing, swapped seats and a mirror. Confirm that counters reset between attempts.
- [ ] Interrupt and resume a batch. Reconcile every request exactly once and track retries separately.
- [ ] Stop on focus loss, an unexpected menu or a selection mismatch. Keep stalls and timeouts separate from wins.
- [ ] Verify ordinary local play, cabinet controls, online play and replays after the runner changes.

## Later milestones

| Stage | Acceptance criteria |
| --- | --- |
| 3J.3 · Reproducibility | Replay fixed inputs in fresh processes at normal speed. Compare starting state and every simulation tick. Detect an intentionally altered input. |
| 3J.4 · Performance | Change one factor at a time. Measure valid finishes per minute and reject configurations that diverge from normal-speed simulation. |
| 3J.5 · Roster coverage | Account for all 400 ordered pairs, including 20 mirrors. Report attempted and completed matches separately. Verify worker isolation before adding parallelism. |
| 3J.6 · Optional analysis | Compare resource use and turnaround against local analysis before adopting additional compute resources. |

## Combat follow-up

Once the runner is reliable, revisit [repeated guard loops](KnownIssues.md#ai-01), anti-air choices and failed cancels. Test both seat orders against a fixed opponent. Measure how frequently an intended move actually starts, whether it connects and how often the opponent punishes recovery.

Stage 3H focuses on character-specific decisions, including weather, wake-up options, movement and card use. Stage 3I focuses on opponent-specific responses. Use controlled drills and human playtests alongside self-play when evaluating difficulty.
