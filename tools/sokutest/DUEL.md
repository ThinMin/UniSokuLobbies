# Stage 3J.1 · One offline AI duel

This is a real-time test of the local controller in both seats. Use the title screen's **VS Player** option. Select both characters and decks and the stage yourself. The runner takes over during playable battle ticks. It stops at the first final score or interrupted battle. It leaves both players under manual control for any rematch. Start a fresh process for each test.

## First run on Linux

The `experimental` checkout already includes the single-match runner. Follow the [client build instructions](../../docs/CurrentState.md#build-the-client) for a new checkout. For automatic title and selection replay, use the [3J.2h guide](3J2.md). For a manual start, close the game and SokuLauncher and run the following from the configured checkout.

```sh
python3 tools/soku-test.py &&
cmake --build build --config Release --target SokuLobbiesMod &&
python3 tools/soku-duel.py
```

The launcher searches build/ for a 32-bit client with the 3J.1a marker. It prints the chosen DLL. To check a particular build without starting Wine, use the following command with your DLL path.

```sh
python3 tools/soku-duel.py --dll build/SokuLobbiesMod.dll --check
```

The default game path is `~/projects/soku/Touhou 12.3 - Hisoutensoku/Soku`. Override it with `--game "/path/to/Soku"`. Pass `--out "/path/to/test-directory"` to change the report and private pack location together. The first run copies the game and profiles once and may need over 1 GB of free space. Use a fresh output directory to refresh the source pack after updating it. Each launch replaces only the test copy's client DLL and module configuration. Keep your installed UniSokuLobbies.dll and lobby configuration as they are.

The launcher uses the current Wine prefix and th123e.exe with the pack's d3d9 override. It enables UniSokuLobbies plus ChainCFix if already enabled and present. It disables the other listed modules in the copy, including Giuroll and InGameHostlist. It opens no lobby, sends no synthetic desktop keys and requires no service changes. The game still runs in the usual Wine prefix. Only the game directory is isolated.

1. Wait for **3J.1a ready** in the terminal. This means the copied DLL found its unique launch request.
2. Choose **VS Player** from the main menu. Skip VS Network and the lobby cabinet. Use two distinct player profiles as usual. Keep your existing key bindings.
3. For the first test choose **P1 Tenshi** and **P2 Marisa**, both on the default Lunatic setting. Use fixed decks and a specific stage. Release all controls and keep the game focused once the fight starts. The bots have a short neutral warm-up.
4. Let the match finish. When the score is final, close the game normally. Check the terminal for the report path. For a second run, launch the command again and swap the seats to check for side-specific errors.

To test the Hard controller in the left seat, use `python3 tools/soku-duel.py --p1 hard --p2 lunatic`. Both seats use the same compiled policy version. A match between two copies of the current controller cannot establish improvement against humans or an earlier build.

## Reading a run

Each launch has a new 16-digit hexadecimal ID. Completed and interrupted records go to `~/Soku-duels/<id>/` by default.

| File | Meaning |
|---|---|
| result.json | Physical P1 and P2 score, winner, match status, selection and live seed readings, timings, per-seat inputs, damage and actions |
| review.txt | A combined text report for manual analysis. Share this and result.json first. |
| left.txt and right.txt | Two event views of **one** match. In both logs P2 is the bot being analyzed. In left.txt, P2 is physical P1 and all scores and deck slots follow that view. |
| build.json | File hashes for the staged game executable, loader, mod configuration and enabled DLLs |
| request.txt, ready.txt and started.txt | Run handshake and observed match start |
| wine.log | Local troubleshooting output. Check for private paths before sharing. |

**PASS** requires a terminal 2–0 or 2–1 score for either side, paired input delivery, non-neutral commands by both controllers, clean counters, and two readable traces with the correct score. The traces use the 3G.3 recorder and bounded history. Inspect any omitted events before drawing tactical conclusions. A PASS verifies delivery at the keymap callback. A move can still fail to start in the game.

**REVIEW** preserves problems such as missing polls, loss of focus, pauses, invalid keymaps, or leaving a live match. Exclude these runs from strength comparisons. Press Esc to pause or leave normally. Keep the game focused for a clean test. After 240 live samples without any paired input, the runner stops with no-paired-inputs. The safety limit is 36,000 live samples.

If an error occurs before the result, look in the printed raw folder under `.pack/Soku/modules/UniSokuLobbies/Duels/<id>/`. The watcher waits for module readiness even if th123e.exe returns early. Ctrl+C stops the watcher only. Close the game normally. To collect a finished result later, use `python3 tools/soku-duel.py --collect <id>` with the same output directory. A crash or forced close may leave no terminal record.

## Scope of the measurements

The match clock spans the first playable tick to the end callback. Live tick rate measures intervals between consecutive focused battle ticks within each round. It excludes round transitions and loading. Timing is diagnostic. It does not certify determinism. The runner records the seed field when character selection returns loading, if observed, and again at combat start. It does not force a seed, verify shuffled order or replay a fixed input sequence. Automatic character selection, repeated matches, deterministic playback, headless operation and speed changes remain future work.

## 3J.1a · Detecting stalled matches

The single-match launcher checks for the 3J.1a marker in the 32-bit DLL. Previous 3J.1 records still work with `--collect`.

- `python3 tools/soku-duel.py` keeps the original Lunatic matchup settings and the 36,000-sample cap. Warnings and summaries are observational.
- `python3 tools/soku-duel.py --stop-on-stall` also allows an early, inconclusive stop. Select the original fighters, decks and stage to check the loop. A stopped match returns control to you. Close the game normally.
- `python3 tools/soku-duel.py --p1 hard --p2 lunatic --stop-on-stall` is a separate control. Keep the same fighters, deck slots and stage. A natural terminal score here tests the finish path. It cannot establish that the original matchup resolves.

The first warning appears after 1,800 continuous playable intervals without HP loss or score change. Keep the game focused. A warning alone never ends a duel. At 5,400 such intervals or later, the optional stop requires a fresh guard entry in a pattern of at least six contacts. The detector groups the same physical attacker, attack action, block action and similar absolute horizontal spacing (within 32 units of the first contact). It accepts periods of 12–900 ticks with modest jitter (three ticks plus 10% of the mean). Up to 16 patterns may interleave. These are diagnostic thresholds. A contact is an observed attack and a new guard animation on the same tick. A delayed projectile can also cause that guard.

HP loss including chip clears the patterns. A change of score or round, pause, loss of focus, missing tick, missed poll or invalid map breaks the observation window. Duplicate samples while tracking are ignored. No artificial damage, tie-break or change to either controller is involved. A fresh launch is required after any terminal record.

Read the following fields in `result.json` independently.

- `delivery_ok` checks both sets of input counters, including active inputs. `terminal_score` means a natural finish was observed. The legacy `clean_delivery` field still requires both. A stop can have one more live sample than pairs because its final sample never arms an input.
- `trace_complete` means both event files were written without buffer omissions. Truncation limits tactical diagnosis even on an otherwise valid finish. The launcher checks the score in both files before printing PASS.
- `progress.rounds` contains bounded physical P1/P2 summaries for up to three rounds. The counts are action entries, not button presses. The last damage tick is zero if no HP decrease was observed during continuous, live, positive-HP samples. Tick indices start at one across the whole match. The longest unchanged score is measured in continuous intervals and can include damage.
- `progress.stall_evidence` stores the first pattern that qualified for the optional stop, even in monitor-only mode. The strongest pattern in each round can continue growing. A recovered match can finish normally. A run stopped for `repeated-guard-stall` or `live-tick-limit` remains REVIEW with no winner. Include it when measuring stalls and exclude it from win rates.
