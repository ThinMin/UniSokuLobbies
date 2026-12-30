# Development roadmap

Updated 2026-12-30 · [Project brief](ProjectBrief.md) · [Current state](CurrentState.md) · [Known issues](KnownIssues.md)

The goal is a challenging, fair Lunatic opponent across the roster. The immediate priority is repeatable testing. Keep the 3G.3 combat controller fixed during runner validation.

## Progress

| Milestone | Status |
| --- | --- |
| Room relay | Present on both branches |
| Stage 2 · CPU cabinet | Native CPU play demonstrated |
| Stages 3E–3G.3 · Difficulty and diagnostics | Custom local opponents and event reporting available on experimental |
| Stage 3J.1 · Offline duels | Individual fight and stall handling demonstrated in development |
| Stage 3J.2 · Automatic launch | Three consecutive Wine starts and all ten recovery requests passed. [Safety checks](../tools/sokutest/3J2.md#check-safety-stops) and ordinary play checks remain open. |

## Automatic startup

Use these checks for Stage 3J.2 before expanding the schedule.

- [x] Restore the missing headers and test tools. Run the suite and build the client from a fresh checkout.
- [x] Confirm the requested fighters, decks and stage at loading and first play after a supervised title. Expanded taps matched the 36 delivered selections.
- [x] Confirm that 3J.2e rejects every live title poll on input identity. All 641 were unmatched. The other rejection counters stayed at zero.
- [x] Observe the actual title sequence under Wine. 3J.2f recorded five agreeing presses in the diagnostics but accepted zero steps.
- [x] Capture the title under Wine with 3J.2g. The assisted pilot learned 5/5 presses including activation and produced a validated assisted ID.
- [x] Verify in a synthetic model that 3J.2h stops on a missing menu edge.
- [x] Capture a fresh 3J.2h title under Wine. The assisted pilot learned 5/5 presses and verified all 36 selections.
- [x] Replay the assisted ID from launch. The first hands-off Wine run entered VS Player, verified the target, delivered 4,270 paired inputs and finished 2–0.
- [x] Exercise `--three` and `--test-resume` with synthetic archives, including an interruption after the fifth archive and a second resume with no extra launches.
- [x] Observe the swapped matchup on Wine. The requested target and rematch release passed. The saved selection expands to 34 taps offline.
- [x] Learn a clean swapped title and verify all 34 selection taps under Wine. The assisted pilot finished 0–2 with 4,088 paired inputs.
- [x] Replay the swapped capture hands-off under Wine. All five title steps and 34 selection taps passed. P2 won 2–0 with 4,004 paired inputs.
- [x] Observe the Tenshi mirror under Wine. P2 Hard won 2–1 with 7,822 paired inputs. Both players moved independently on rematch.
- [x] Verify all 39 recovered mirror selection taps under Wine. The assisted run finished 2–0 with 5,307 paired inputs.
- [x] Test retry advice with synthetic title detours and mismatched plans.
- [x] Capture a valid mirror title under Wine. The assisted retry passed 5/5, delivered all 39 taps and finished 1–2 with 8,477 paired inputs.
- [x] Replay the mirror hands-off on Wine. The validated automatic run passed 5/5 title steps and 39 selection taps, then finished 1–2 with 7,175 paired inputs.
- [x] Complete three consecutive Wine starts. The original, swapped and mirror matches finished 2–1, 1–2 and 0–2 on their first attempts with automatic exits and 17,226 paired inputs in total.
- [x] Reach the planned interruption in the ten-request Wine queue. Five first attempts finished with 20,737 paired inputs and zero delivery faults.
- [x] Recover request 5 on Wine. The first new launch was request 6. All ten requests finished exactly once with 43,014 paired inputs and zero retries.
- [x] Test both battle focus paths, a menu interruption and a deliberate stage mismatch with synthetic data. Confirm the launcher keeps these attempts out of match archives.
- [ ] Verify `--test-mismatch` under Wine. Require the original selection and a stop before AI control.
- [ ] Verify focus loss and the local pause menu in separate offline Wine runs. Check that automation stays stopped. Count stalls and tick limits separately from wins.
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
