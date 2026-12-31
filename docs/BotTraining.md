# How the custom fighting bot improves

**Hard and Lunatic use hand-written C++ rules.** Playing more matches does not make the installed bot stronger. A developer reviews what happened, changes a decision rule or move sequence, tests the change and rebuilds the client. There is no model to download, dataset to fit or training job to run.

Easy uses the game’s native VS COM opponent. Hard and Lunatic use the custom controller for P2 at the [local cabinet](ProjectBrief.md#local-cpu-arcade). In [offline duels](../tools/sokutest/DUEL.md), two independent instances of the same compiled controller play both seats. The separate bots that walk around the lobby do not fight.

## What changes during a fight

[ArcadeCombat.hpp](../src/SokuMod/ArcadeCombat.hpp) defines a style for each of the 20 fighters. A style specifies reach, shooting distance, reload timing and move choices. The source credits the Shinaus character scripts for selected routes that were shortened for this controller.

On each fresh playable sample, `ArcadeCombat::decide` checks the fighters’ positions, actions, movement, projectiles and available resources. It uses recent observations and timers to choose inputs. Two examples show how the rules work.

- **Reaction time.** Hard delays recognition of a new attack in the 300–689 action range by eight samples. An existing guard can still respond. Lunatic skips that delay. Other decisions use their own timing.
- **Anti-air timing.** Lunatic Marisa watches for an airborne opponent moving toward her. Three consecutive qualifying samples can trigger `623B` if the skill is available, spirit is at least 400 and the other checks pass. She can cancel the motion if the approach breaks. Walking toward a hovering opponent alone should never trigger this response.

[ArcadeP2.hpp](../src/SokuMod/ArcadeP2.hpp) delivers the eight gameplay input counters through the game’s input callback. It resets the decision state on suspension and round changes. [ArcadeTrace.hpp](../src/SokuMod/ArcadeTrace.hpp) records evidence for review. The next fight starts with the same compiled rules.

## What the tools learn or measure

| Tool | What it produces | What it tells you |
| --- | --- | --- |
| [`--learn-title`](../tools/sokutest/3J2.md#learn-the-title-with-an-existing-observation) | A checked sequence of title-menu inputs | How to enter offline VS Player. It records no combat strategy. |
| [Cabinet capture](../tools/sokutest/README.md#capture-a-real-session) | Events, a visit summary and a match index | Where to look for missed opportunities, failed moves or punishable recovery against humans. |
| [Offline self-play](../tools/sokutest/DUEL.md#reading-a-run) | A result and two views of one fight | Whether the bots received inputs, finished or stalled. The results never update the controller automatically. |
| [Regression matrix](../tools/sokutest/matrix.cpp) | Delivery checks and input fingerprints for 400 ordered pairings at two difficulties | Whether the controller still produces the expected inputs on 1,500 synthetic samples per case. The [reference file](../tools/sokutest/inputs-3G3.sha256) stores the expected checksums for these cases. |

## Try the Marisa drill

From the root of the `experimental` checkout, run the [local checks](../tools/sokutest/README.md#check-the-controller) without Wine or game files.

```sh
python3 tools/soku-test.py check
```

Look for this line in the normal and Tempest runs.

```text
Marisa hover 623B/C=0 flagged=0, closing 623B/C=1 flagged=1
```

In this notation, `623B` means forward, down, then down-forward with B, relative to the fighter’s facing direction.

The [hover fixture](../tools/sokutest/hover.cpp) presents a stationary airborne target and a closing target from both directions. Marisa should issue zero rising commands against the hover and one `623B` against the approach. The [Marisa tests](../tools/sokutest/marisa.inc) also cover insufficient spirit and an interrupted approach. These tests check the command. Only a live fight can show whether the move connects or leaves her exposed.

To collect live evidence, start the watcher before the cabinet visit. Use the actual path to the module’s event file.

```sh
python3 tools/soku-test.py watch "/path/to/mod/LocalAI-events.txt" --new-only --label marisa-anti-air
```

Hold D and press C at the cabinet for Lunatic, then choose Marisa for P2. As P1, alternate hovering with approaching from the air. Return to the lobby to export the visit. Check [the saved files](../tools/sokutest/README.md#output) under `~/Soku-playtests`. Compare the planned move, delivered button, observed animation and contact evidence separately. If the trace is truncated, leave missing outcomes unknown.

## How to evaluate a rule change

**During Stage 3J, keep the 3G.3 combat rules and reference fingerprints fixed.** Collect examples now. When [combat work resumes](Roadmap.md#combat-work-parked-during-3j), use the following process.

1. Pick one repeatable problem and a case that already works. For Marisa, count unnecessary attempts against a hover and missed chances against a genuine approach separately.
2. Reproduce the failure in a focused test. Change one rule and rerun the drill and full suite. Investigate changed inputs in unrelated fighters or difficulties.
3. Compare the old and rebuilt clients with the same opponent, stage, decks and difficulty. Test both directions and swap physical seats in offline trials. Record build IDs and keep human results separate from self-play.
4. Count each offline match once. Use `result.json` for physical seats. In both trace files, P2 means the bot under review. Report stalls and tick limits separately from wins. Keep the [Lunatic guard loop](KnownIssues.md#ai-01) visible even when mixed-difficulty matches finish.

Use [Current state](CurrentState.md) for verified results and [the roadmap](Roadmap.md) for the planned reproducibility and roster tests.
