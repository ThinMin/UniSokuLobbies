# Development roadmap

Updated 2026-12-31 · [Project brief](ProjectBrief.md) · [Current state](CurrentState.md) · [Known issues](KnownIssues.md)

**Goal.** Let people play together across restricted networks and practice against a challenging, fair Lunatic opponent on all 20 fighters. Players should be able to finish a local cabinet match and return to the same lobby.

**Where we are.** Stage **3J.2** is open. The [CPU cabinet](CurrentState.md#cpu-cabinet-on-wine) passed on all three difficulties. Next, check a human network match and replay playback with the offline runner inactive.

## Progress so far

| Area | What works | What remains |
| --- | --- | --- |
| Networking · [master](https://github.com/ThinMin/UniSokuLobbies/tree/master) | The directory, room and relay support multiplayer. | Verify reachability and both primary registrations for each deployment. See [relay setup](ProjectBrief.md#how-the-components-fit-together). |
| Stage 1 · Roaming bots | The separate lobby bot implementation includes floor changes and yielding to human players. | Complete the deployment check at the actual room limit, including refill, character names and the optional tag. |
| Stage 2 · Local cabinet | All three difficulties returned the player to the same lobby. Early and post-match exits worked. | Preserve those exits and check [switching cabinets](KnownIssues.md#lob-01) separately. |
| Stage 3 through 3E · Local opponent | A selects native Easy, C selects Hard and D+C selects Lunatic. The custom controller plays P2. | Preserve manual control and the distinction between difficulties. |
| 3F–3G.3 · Combat and diagnostics | Event traces and a fixed combat baseline are available. | Keep 3G.3 frozen during 3J. The [repeated guard loop](KnownIssues.md#ai-01) remains open. |
| 3J.1–3J.1a · Two-seat duels | Live runs demonstrated paired inputs, a stall stop, natural finishes and independent movement on rematch. | Count stalls and tick limits separately from wins. Retain both seat traces as views of one match. |

AI development and the [public documentation](https://github.com/ThinMin/UniSokuLobbies/tree/experimental/docs) live on [experimental](https://github.com/ThinMin/UniSokuLobbies/tree/experimental). Keep networking fixes independently reviewable. The lobby bots occupy room slots. The cabinet controls one local fighter. The offline runner controls both fighters only in an explicitly requested test.

## 3J.2 · Automatic startup and queues

Use the **3J.2h** client with the same profiles and configuration that produced the verified automatic pilot. The three routes use deck slots 0/0 and stage 5. Detailed run evidence belongs in [Current state](CurrentState.md).

| Check | Evidence | Status |
| --- | --- | --- |
| Fresh client and combat baseline | [BUILD-02](KnownIssues.md#build-02) resolved. All [800 synthetic cases](CurrentState.md#build-and-synthetic-verification) matched 3G.3. | Passed in build and fixture tests |
| Automatic selection | [Three consecutive starts](CurrentState.md#three-consecutive-wine-starts) covered Tenshi–Marisa, Marisa–Tenshi and Tenshi–Tenshi. All three finished, with 17,226 paired inputs. | Passed on Wine |
| Interruption and recovery | [Ten requests](CurrentState.md#ten-request-wine-queue) finished exactly once, with 43,014 paired inputs and zero retries. The launcher recovered request 5. Request 6 was the first new launch after resume. | Passed on Wine |
| [Selection Match Protection](CurrentState.md#selection-match-protection) | The 36-tap route selected stage 5 when the test expected stage 0. The client stopped before AI control. This diagnostic added no match. | Passed on Wine for this case |
| [Background play](CurrentState.md#background-play-and-pause) | The fight continued after a workspace switch and finished with 4,006 paired inputs. | One Wine pass on Hyprland |
| [Foreground stop](KnownIssues.md#interrupted-offline-battle) | All 48 simulated changes stopped both bots. The workspace trial did not establish a change in the foreground window reported by Wine. | Live stop pending |
| [Pause](CurrentState.md#background-play-and-pause) | The launcher reported `battle-interrupted` and no verified winner. | Expected stop reported · exact trigger unconfirmed |
| [Local VS Player](CurrentState.md#local-controls-on-wine) | Both fighters responded to manual controls before the installed DLL was verified. | Original session passed · retest on matching build pending |
| [CPU cabinet](CurrentState.md#cpu-cabinet-on-wine) | A, C and D+C passed with manual P1, independent P2 and a return to the same lobby without reconnecting. | Passed on Wine |
| [Network match](../tools/sokutest/3J2.md#ordinary-play) | Verify independent human control and return to the lobby. | Live check pending |
| [Replay playback](../tools/sokutest/3J2.md#ordinary-play) | Verify that a saved recording plays to its expected ending without runner input. | Live check pending |

**Decision to advance.** Finish the [remaining live checks](CurrentState.md#remaining-live-checks) before 3J.3. Preserve the completed queues and the verified background result. A workspace switch can leave the fight running. Record a foreground stop only when the game detects the interruption.

## Later 3J milestones

| Stage | Work | Decision to advance |
| --- | --- | --- |
| 3J.3 · Reproduce one match at 1× | Record the eight delivered input counters for each seat on each tick. Capture build, settings, starting state, seed and draw order where observable. Keep validation data separate from controller decisions. | Replay the same inputs twice in fresh processes. Compare the initial state, every tick and the score. Detect a deliberate input change and report the first differing tick, field and values. Document any state that cannot be reproduced. |
| 3J.4 · Measure throughput | Establish a visible, focused 1× reference. Vary audio, display, rendering and speed separately. Try 2× only after 1× parity. | Run three repeats per configuration. Compare input and state, median ticks/s, startup time, errors and valid finishes per minute. Reject divergent runs and keep the visible fallback. |
| 3J.5 · Cover the roster | Pilot a single worker. Verify two isolated workers before scaling. Schedule 20 × 20 ordered pairs, including 20 mirrors. | Reconcile 400 distinct rows without duplicate imports. Report attempted and completed coverage separately, including stalls, invalid runs, crashes and pending work. Use measured throughput to plan repeats. |
| 3J.6 · Optional compute | If analysis becomes a bottleneck, test whether a separate compute service helps offline analysis. | Compare authorization, supported software, output agreement, cost and turnaround. Document the decision, including a local-only outcome. |

## Combat work parked during 3J

The stage numbers reflect the original plan. Runner validation comes before the next combat changes so we can measure the effect of each change. The [bot training guide](BotTraining.md#how-to-evaluate-a-rule-change) explains how to compare a rule change with the frozen baseline.

1. **3G follow-up.** Reproduce the Lunatic Tenshi–Marisa guard loop in both seat orders. Recheck Marisa’s anti-air choices and failed cancels, Sakuya’s defense and opening vulnerability, and unchanged Meiling as a comparison. Track whether a delivered input starts a move, connects or leaves a punishable recovery.
2. **3H · Fighter behavior.** Extend the rule-based C++ controller with fighter-specific decisions about guard, grazing, spirit, Border Escape, weather, wake-up, alternate skills and cards. Prototype Alice and Suwako early to expose movement assumptions.
3. **3I · Opponent behavior.** Test responses to specific threats in both seat orders against a fixed reference. Separate shared, fighter-specific and matchup-specific failures. Rerun the affected rows and columns after each change.

Judge strength and fairness with controlled drills, fixed opponents and human playtests. The 800 synthetic comparisons measure code stability. The planned 400-pair live schedule measures coverage. Neither establishes how difficult the opponent feels to a player.
