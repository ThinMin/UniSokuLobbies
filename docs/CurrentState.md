# Current state

Updated 2026-12-30 · [Project brief](ProjectBrief.md) · [Roadmap](Roadmap.md) · [Known issues](KnownIssues.md)

**Stage 3J.2 remains open.** The [CPU cabinet](#cpu-cabinet-on-wine) passed on all three difficulties. Next, use the normal installation for a [human network match and replay playback](../tools/sokutest/3J2.md#ordinary-play). Keep the verified 3J.2h build and completed queues intact.

| Evidence | Latest result | What it establishes |
| --- | --- | --- |
| [Build and fixtures](#build-and-synthetic-verification) | Win32 client built. All 800 cases matched the 3G.3 reference. | The tested inputs stayed stable in the synthetic suite. |
| [Automatic starts](#three-consecutive-wine-starts) | Three standalone routes and three consecutive queue starts passed on Wine. | Original, swapped and mirror selections reached their requested matchups. |
| [Recovery](#ten-request-wine-queue) | 10/10 finished once, 43,014 paired inputs, zero retries. | The launcher reused result 5 and launched game 6 next. |
| [Selection Match Protection](#selection-match-protection) | Wine rejected stage 5 against an expected 0 after all 36 taps. | Neither bot took control. The rejected request added no match or win. |
| [Background play](#background-play-and-pause) | One automatic fight finished 2–0 during desktop use, with 4,006 paired inputs. | Switching workspaces allowed this fight to continue. The foreground stop still needs a live check. |
| [Pause trial](#background-play-and-pause) | The launcher reported an interruption and no verified winner. | The exact trigger and behavior after resuming remain unconfirmed. |
| [Local controls](#local-controls-on-wine) | Both seats responded independently in local VS Player. | The installed DLL was verified against the pilot after this trial. |
| [CPU cabinet](#cpu-cabinet-on-wine) | Easy, Hard and Lunatic passed with manual P1 and independent P2. | The player could leave early or after the fight and return to the same lobby. |

## Remaining live checks

Use the [ordinary play procedure](../tools/sokutest/3J2.md#ordinary-play) for the first three checks. Record each outcome separately.

- [ ] **Network match.** Play another human at a regular cabinet. Check independent controls and return to the lobby.
- [ ] **Replay.** Confirm both fighters follow a saved recording through its expected ending.
- [ ] **Local controls on the verified build.** Repeat independent movement, pause and resume with the matching DLL loaded.
- [ ] **Foreground stop.** In an automatic battle, check a foreground change the game can observe. Verify that both bots stop, stay stopped on return and produce no verified winner. See [focus and pause](../tools/sokutest/3J2.md#focus-and-pause).

## Revision guide

Use [experimental](https://github.com/ThinMin/UniSokuLobbies/tree/experimental) for the AI client, tools and public docs. [master](https://github.com/ThinMin/UniSokuLobbies/tree/master) remains the stable network branch at `fa3ebbe` at this checkpoint. Keep the 3G.3 controller and reference matrix frozen.

The 3J.2h title change is in `654284b` with marker `SOKU-3J2H-TITLE`. The interruption and mismatch launcher revisions are `cc8b0cb` and `b0495fb`. The marker identifies the client generation. Keep the exact DLL and settings that produced the pilot. The player's terminal report does not establish a local checkout SHA.

## Implemented on experimental

| Revision | Change |
| --- | --- |
| [b1c9d1e](https://github.com/ThinMin/UniSokuLobbies/commit/b1c9d1e6647b43880caac17603ded611f3f6f7c0) | Restored four offline headers, 36 test and launcher files, and the x86 toolchain. |
| [b967cfe](https://github.com/ThinMin/UniSokuLobbies/commit/b967cfe185444c714630f32593d7e6b392d23622) | Added an opt-in Win32 client build that skips the server SFML dependency. |
| [bd2029c](https://github.com/ThinMin/UniSokuLobbies/commit/bd2029c499c1fdac30e19c9c8f7b270a5cbc30fd) | 3J.2e identifies the title input source, checks it on replay and records rejected polls. The native game handler owns the transition. |
| [89e3137](https://github.com/ThinMin/UniSokuLobbies/commit/89e3137013aa2f6579547c61a737f799bc24eec1) | Queue preflight checks completed archives, source fingerprints and attempt order. Retry counts are separate. |
| [4e167ba](https://github.com/ThinMin/UniSokuLobbies/commit/4e167ba4f089d6de426889cf421dba9fe6056508) | 3J.2f samples the SDK menu buffer before the native handler. It checks each input against the game’s response and releases each replay pulse on return. |
| [e299bd7](https://github.com/ThinMin/UniSokuLobbies/commit/e299bd77cebc9f2a40ff63ea70c538afb2735bcb) | 3J.2g records the opening A when needed, validates each state-2 input against both sources and checks that the final A enters offline VS Player. |
| [654284b](https://github.com/ThinMin/UniSokuLobbies/commit/654284bc2f2c7053e14cd2a194c8dfc7186a234e) | 3J.2h sends source 7 presses through the recorded controller, verifies delivery at the SDK menu and saves a checkpoint before the native call. |
| [3e1c4ff](https://github.com/ThinMin/UniSokuLobbies/commit/3e1c4ff2a637d2daed666dd67f2ba812d2749064) | The Python launcher checks the three fixed matchups and schedules a ten-request recovery test. The 3J.2h DLL and combat code are unchanged. |
| [35570b7](https://github.com/ThinMin/UniSokuLobbies/commit/35570b7a6c735b3a7528d61e948363481d49b336) | The launcher now checks a held direction against the recorded menu changes before printing a replay command. It reports title validity separately. No change to the 3J.2h client. |
| [2b3615a](https://github.com/ThinMin/UniSokuLobbies/commit/2b3615a39790765d500a140cf796d5f71351c56e) | The launcher identifies an extra Down past VS Player when both input sources agree. It checks the original observation against the assisted plan before recommending a retry. The DLL, title acceptance rules and queue requirements are unchanged. |
| [8636aec](https://github.com/ThinMin/UniSokuLobbies/commit/8636aec6fbe8746bd3dd14d4c9fc7921e3fdc74f) | The Python launcher explains that a verified batch finish can precede the victory screen. It labels stalls and tick limits as inconclusive. The DLL, close timing and combat behavior are unchanged. |
| [cc8b0cb](https://github.com/ThinMin/UniSokuLobbies/commit/cc8b0cbfeb1f99477cad3346b2870651d8dc7d1f) | The watcher keeps module errors and any available aborted result in diagnostics. It suppresses the recovery hint for these stops and rejects collection before creating a match archive. |
| [b0495fb](https://github.com/ThinMin/UniSokuLobbies/commit/b0495fbb457d93b24356bb265fd866f444a3bb91) | `--test-mismatch` replays a finished automatic pilot with a different expected stage in a fresh request. The launcher checks for rejection before AI control. The pilot, queues, 3J.2h DLL and combat code stay unchanged. |

The 3G.3 controller and the stable networking branch remain unchanged. Documentation commits may advance the branch beyond the tested code.

## Build and synthetic verification

- [BUILD-02](KnownIssues.md#build-02) is resolved. The [clean Windows build](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52618618685) compiled and linked the x86 Release DLL with the pinned submodules.
- [3J.2h checks](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52668227787) passed on Windows and Linux. The x86 Release DLL carries `SOKU-3J2H-TITLE`. The synthetic model propagated each controller press to the menu and exercised four- and five-press starts. Dropping the last A at position 3 stopped the route with four steps and no selection input. The tests also cover a changed device, conflicting keys, a second poll, lost focus, a changed flag and an ignored confirm.
- The 32-bit SDK field offsets passed. All 800 reference cases matched 3G.3 across 400 ordered pairs, two difficulties and 1,500 samples per case. Synthetic titles, ownership changes, focus loss, incorrect selections, stalls, interrupted queues and conflicting archives are exercised without the game.
- [Launcher checks](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52723395728) passed on Linux and Windows. A synthetic test used C++ fixture archives for all three pairings. It rejected assisted IDs, wrong seats, difficulties, decks, stage, conflicting archives and an altered recovery order. The watcher left request five running after its archive was available. Resume reconciled that ID once and completed all ten requests in ten launches. A second resume started no games. These checks model the game and process exit.
- [Observation checks](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52725612688) passed on Linux and Windows. The launcher tests cover a held direction on the shared map, a valid title, an invalid title with a complete step counter and rejection of a broken route. The C++ runner delivered the 34-step plan in a model with simulated title responses and selection changes. The model reached `[1,14,0,0,5]`. With different repeat timing, a missing confirm, a changed input handoff or a skipped position, validation failed.
- The local synthetic suite passed with all 800 reference cases identical to 3G.3. In a separate Python test, a simulated Tenshi mirror with invented cursor states and timing recovered the exact 39-tap reference from 38 recorded taps and one repeat. Moving the repeat by one tick caused rejection. This check used no game or player archive.
- [Title retry checks on GitHub](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52730484828) passed the Linux synthetic suite and Windows x86 client build and marker checks. The local normal and sanitizer suites passed with 800/800 reference cases unchanged. Synthetic tests confirmed that an extra Down followed by Up preserves the completed fight but prevents full replay and queue use. The retry command uses the original observation and includes `--expand-holds` only for a held direction. The launcher withheld the command for a changed plan or mistimed repeat. A separate offline test combined the reported title diagnostics with a synthetic 39-tap menu and fight archive. The launcher identified the extra Down at tick 473, printed the retry with both flags, rejected the invalid assisted ID and left the fixture files unchanged. The new message awaits live Wine verification.
- A local dry run combined a synthetic 39-tap mirror selection with a valid assisted title and mirror result from the C++ fixtures. The launcher accepted `--auto` alone, rejected either observation flag and refused the assisted ID as a queue source. The fixtures stayed unchanged. All 800 combat comparisons still matched 3G.3. This check used no live archive.
- The current launcher also completed a simulated three-request queue and a separate ten-request recovery test. Two resume calls reconciled the fifth attempt exactly once and added no duplicate launches. The test used synthetic game processes and real journal handling. It did not exercise Wine window closure.
- [Batch result checks](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52772350300) passed on Linux and the Windows x86 client built and passed the DLL marker checks. Local normal and sanitizer runs passed with all 800 combat cases identical to 3G.3. A C++ fixture verified that a 1–0 lead leaves the game running. At 2–0 in battle phase 5, both traces and the result existed when the batch close request was consumed. The same fixture issued no close request for an individual game. Python tests distinguished a verified finish from a stall and a tick limit. A simulated ten-request queue recovered attempt five once, without a duplicate launch. The new batch message was absent from the supplied Wine logs. Live recovery is documented below.
- A local simulation verified that the resume dry run left the interrupted journal unchanged. The actual resume in this simulation reused the fifth attempt ID, preserved its archive byte for byte and launched only five more games. All ten requests finished once. A second resume added no launches. The test used synthetic game data. All 800 combat cases matched 3G.3.
- [Focus checks](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52839796396) passed the Linux suite and Windows x86 build and marker checks. In the synthetic battle, focus loss at either the simulation sample or input poll stopped both bots after eight paired inputs. A menu also stopped delivery. Restoring focus did not restart the bots. The launcher preserved the aborted result, reported no winner and refused collection.
- The local normal and ASan/UBSan suites passed with all 800 combat cases identical to 3G.3. Leak detection was disabled. The synthetic 3J.2h title replay and four selection taps reached stage 5 with stage 0 expected. The client reported `selection-mismatch` before a battle sample could arm either seat. The launcher rejected missing taps, altered evidence and an unexpected start or result. It left the source unchanged and created no match archive or queue. A separate offline check paired the 36 taps from earlier Wine selection records with a synthetic title and rejection. The planner preserved every tap and changed only the expected stage from 5 to 0. This used no game process. [Selection checks](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52840392513) also passed on Linux and Windows.
- **Local test extension.** A separate, unpublished C++ test change covered 24 synthetic mismatches across AUTO and BATCH. These additional cases are outside the checked-in suite. Each mode has five cases at loading and five at first play, one per fighter, deck and stage field. Two more cases per mode change the live fighter on either side while the selection data stays correct. The tests required `selection-mismatch` at loading or `battle-mismatch` at first play. Both seats stayed neutral even after restoring the correct value. Each run saved diagnostics without a start or result. The normal and ASan/UBSan suites passed with all 800 cases identical to 3G.3. Leak detection was disabled.

## Wine evidence

The 3J.2d assisted run used physical P1 Tenshi Lunatic and P2 Marisa Hard, deck slots 0/0 and stage 5. The 23 observed taps expanded to exactly the 36 delivered selections. The requested, loaded and playable targets agreed. P1 won 2–0 with 4,131 paired inputs and zero partial deliveries, blocked inputs, frame gaps or invalid maps.

The 3J.2d title probe recorded 520 polls, zero bound inputs, zero steps and `replay=false`. Its combined counter could not explain the rejection.

**3J.2e on Wine.** The launcher verified the new client marker and matching non-client hashes. The same 36-step selection and target passed again. P1 won 2–0, with 4,708 paired deliveries, zero partial, blocked, gap or invalid-map counts and 59.89 live ticks/s. All 641 title polls were unmatched, with zero missing, multiple, null-reference, focus, suppression, context or safety counts. The title remained at 0/4 steps and `replay=false`.

**3J.2f on Wine.** The 36 selections passed again. Tenshi won 2–0 with 3,661 paired inputs and no partial, blocked, skipped-frame or invalid-map counts. The title had 104 polls. The 103 comparable samples all showed a direct SDK reference. Both sources recorded A, Down, Down, Down, A on callbacks 47, 72, 80, 89 and 104. The first A changed the state from 0 to 2 at position 0. The final A returned the selection scene at position 3. The controller reported no unsafe polls or lost focus. The separate menu check rejected all 103 samples. That build also excluded state 2 as a starting state.

**3J.2g on Wine.** The assisted pilot learned all five presses and reached offline VS Player. Source 7 bound 1,096 of 1,097 callbacks. The first callback establishes the reference. The vertical-axis reference and flag mask 4 stayed stable. Both input sources agreed with zero conflicts, unsafe samples or lost focus. The runner emitted no title pulses during capture. It then delivered all 36 selection taps. P1 won 2–0 with 4,092 paired inputs and zero partial deliveries, blocked inputs, frame gaps or invalid maps.

**3J.2g unattended attempt failed.** The runner reached VS Player. The game crashed in the native title handler before any selection taps. The checkpoint shows four accepted presses, position 3 and state 2. No fight or score was recorded. See [RUN-01](KnownIssues.md#run-01).

### Original automatic pilot

**3J.2h Wine results.** The player reported both runs from the same client. The assisted start captured 5/5 title steps. The next start replayed all five, entered offline VS Player and reached a terminal score without manual input. Both used Tenshi Lunatic on P1, Marisa Hard on P2, deck slots 0/0 and Bhava-Agra (stage 5).

| Start | Title replay | Bound / polls | Selection taps | Paired inputs | Time from first play | Live ticks/s | Score |
| --- | --- | ---: | ---: | ---: | ---: | ---: | --- |
| Assisted | No | 984/985 | 36 | 5,135 | 92.09 s | 59.89 | P1 2–0 |
| Automatic | Yes | 122/123 | 36 | 4,270 | 78.12 s | 59.94 | P1 2–0 |

Both reports show a verified `[14,1,0,0,5]` target, complete traces, and zero partial, blocked, frame-gap or invalid-map counts. Within each run the selection and first playable seeds matched. The two runs used different seeds. This was the first fully automatic start for the original pairing. The runner did not force the seed or test deterministic replay.

### Swapped seats

**Swapped observation under Wine.** The player selected Marisa Hard on P1 and Tenshi Lunatic on P2, both first decks and stage 5. The recorded, loaded and live target was `[1,14,0,0,5]`. P2 won 2–0. Both seats received 3,973 inputs with no partial deliveries, blocks, gaps or invalid maps. Both traces passed. The rematch check verified independent horizontal movement with the AI count frozen.

**Saved menu evidence.** The title recorded 5/5 required steps and `invalid=true`. It saw 11 presses on both sources. After the opening A, six Down presses took the cursor from position 0 to 6. Three Up presses returned it to VS Player at 3 before the final A. That detour invalidates automatic title replay. The log also shows 61 polls outside the title context and zero unfocused polls. A held Right moved the second fighter cursor from 10 to 11, then from 11 to 12 exactly 35 callbacks later. The validator recovered a single repeat on the shared input map. The resulting plan has 33 recorded taps plus one Right, for 34 total. It adds no confirmations and leaves the observation unchanged.

**Swapped assisted pilot on Wine.** The launcher accepted the new 5/5 title with 407 of 408 polls bound and printed **Next full pilot**. The title was manual (`replay=false`). Automatic selection delivered all 34 taps, including the recovered Right, and verified `HL [1,14,0,0,5]`. P2 Tenshi Lunatic beat P1 Marisa Hard 2–0. Both seats received 4,088 inputs with zero partial deliveries, blocks, frame gaps or invalid maps. The terminal reported complete traces and a final score.

**Swapped automatic replay on Wine.** The player’s terminal output shows a fully automatic start with 5/5 title steps, 122/123 bound polls and all 34 selection taps. The runner verified `HL [1,14,0,0,5]`. P2 Tenshi Lunatic beat P1 Marisa Hard 2–0. Both seats received 4,004 inputs. Both traces were complete, with zero partial deliveries, blocks, frame gaps or invalid maps. The two seat orders have each passed one standalone automatic start.

### Tenshi mirror

**Tenshi mirror observation on Wine.** The player reported a natural 1–2 finish for P1 Tenshi Lunatic against P2 Tenshi Hard. The runner verified `LH [14,14,0,0,5]` and complete traces. Each player received 7,822 inputs with zero partial deliveries, blocks, frame gaps or invalid maps. On rematch, both players moved independently while the AI input count stayed fixed.

**Replay eligibility.** The manual title reached 5/5 steps but was marked invalid. The report shows seven SDK input edges, 269/331 bound polls, 61 outside the title context and zero unfocused polls. The summary does not identify the extra inputs. The original selection remains `usable=false`. The launcher recovered one repeated direction from the 38 recorded taps and proposed 39 state-checked taps.

**Assisted Tenshi mirror on Wine.** The player reported all 39 selection taps delivered, `selection usable True` and a verified `LH [14,14,0,0,5]`. P1 Tenshi Lunatic beat P2 Tenshi Hard 2–0. Each player received 5,307 inputs. The terminal reported complete traces and zero partial deliveries, blocks, frame gaps or invalid maps.

**First assisted title rejected.** Both the controller and SDK recorded seven presses. A activated the menu at tick 406. Down at 442, 454 and 462 reached VS Player. Another Down at 473 moved from 3 to 4. Up at 494 returned to 3 and A at 509 entered selection. The five required steps registered, but the extra directions set `invalid=true`. Source 7 bound 508/509 polls with zero unfocused, blocked, outside or unsafe polls. The manual title cannot seed an automatic run.

**Assisted mirror retry passed.** The player’s Wine report shows 5/5 title steps and 598/599 bound polls. The launcher printed **Next full pilot**, confirming that it accepted the manual title (`title replay False`). All 39 selection taps passed and the runner verified `LH [14,14,0,0,5]`. P2 Tenshi Hard beat P1 Tenshi Lunatic 2–1. Both seats received 8,477 inputs. Both traces were complete, with zero partial deliveries, blocks, frame gaps or invalid maps.

**Automatic mirror replay on Wine.** The player reported `title replay True`, 5/5 steps, 122/123 bound polls and all 39 selection taps. The launcher verified `LH [14,14,0,0,5]` and printed **Validated automatic selection**. P2 Tenshi Hard beat P1 Tenshi Lunatic 2–1. Both seats received 7,175 inputs with complete traces and zero partial deliveries, blocks, frame gaps or invalid maps.

### Three consecutive Wine starts

**Three consecutive starts passed.** The player’s Wine terminal report shows three matches in the requested order, each completed on its first attempt. Each title replay passed 5/5 with 122/123 polls bound. All three targets matched and each selection seed matched the first live seed for that game. Both traces were complete in every match. There were 17,226 paired inputs in total and zero partial deliveries, blocks, frame gaps or invalid maps.

| Request | Physical P1 vs P2 | Score | Selection taps | Paired inputs | Live ticks/s |
| --- | --- | --- | ---: | ---: | ---: |
| 1 | Tenshi Lunatic vs Marisa Hard | 2–1 | 36 | 6,709 | 59.88 |
| 2 | Marisa Hard vs Tenshi Lunatic | 1–2 | 34 | 5,622 | 59.90 |
| 3 | Tenshi Lunatic vs Tenshi Hard | 0–2 | 39 | 4,895 | 59.92 |

**Batch exits.** The player reported that the windows appeared to close before the fights ended. All three reports show `terminal-score` and `final score True`. The client reads a winning score of two in battle phase 5, 6 or 7, writes the traces and result, then requests a normal close of its own batch window without waiting for the victory screen. The launcher waits for the process to exit before advancing. The stall detector was enabled and did not trigger. The journal reconciled three finishes, with no stalls, tick limits, failures, pending or running requests. The three-start test passed.

## Ten-request Wine queue

**Recovery passed on Wine.** The resume dry run and live start both showed four finished, one running and five pending. Request 5 printed `recover` under the original attempt ID. Its score, seed and 4,286 paired inputs matched the interrupted run. Request 6 was the first new launch. Requests 6–10 added 22,277 paired inputs to the first five games’ 20,737. The repeated report for request 5 counts once.

All ten requests finished on attempt one with **43,014 paired inputs**. Each title replay passed 5/5 with 122/123 polls bound. The recorded target matched at loading and first play, and each selection seed matched its first live seed. Both traces were complete for every match. The reports showed zero partial deliveries, blocked inputs, frame gaps or invalid maps. The final journal summary showed ten finishes and zero stalls, tick limits, failures, pending or running requests.

| Pairing | Games | Paired inputs | P1 wins | P2 wins |
| --- | ---: | ---: | ---: | ---: |
| Tenshi Lunatic vs Marisa Hard | 4 | 15,637 | 4 | 0 |
| Marisa Hard vs Tenshi Lunatic | 3 | 11,997 | 0 | 3 |
| Tenshi Lunatic vs Tenshi Hard | 3 | 15,380 | 1 | 2 |

The player supplied terminal output for both halves. The raw archives and journal were not independently inspected. These results establish recovery for the tested setup. They do not establish gameplay determinism or relative AI strength.

## Selection Match Protection

**Wine pass · 2026-12-30.** The 3J.2h `--test-mismatch` run used the original pairing. The dry run validated the saved plan. P1 Tenshi Lunatic and P2 Marisa Hard used deck slots 0/0. The route still selected stage 5, `[14, 1, 0, 0, 5]`. Only the expected stage changed, giving `[14, 1, 0, 0, 0]`.

```text
PASS | selection-mismatch before battle | 36 taps | no match counted
```

The launcher verified the title replay and all 36 taps. At the transition to loading, the client rejected the selection before either AI took control. The launcher found no live target, start record or result. This standalone check adds no match or win to either completed queue. The evidence comes from the player’s terminal output. The raw diagnostics were not independently inspected.

## Background play and pause

**Workspace switch · Wine on Hyprland.** During an active automatic battle, the player switched workspaces and typed while both bots kept playing. Tenshi Lunatic beat Marisa Hard 2–0. The launcher reported 4,006 paired inputs, complete traces, 59.96 live ticks/s and zero partial deliveries, blocked inputs, frame gaps or invalid maps. Startup, selection and queue transitions while away remain untested.

The 3J.2h client still checks the foreground window. The report does not show which window Wine returned during the switch. In a separate local fixture, all 48 simulated foreground changes stopped both bots. Both stayed stopped for 300 ticks after focus returned.

**Separate pause trial.** After play began, the launcher printed `battle-interrupted`, a diagnostics path and no verified winner. This is the expected launcher response for an interruption. The terminal output alone cannot identify the exact trigger or show whether either bot resumed. Keep this attempt separate from the completed background fight.

## Local controls on Wine

The player controlled both seats manually in ordinary VS Player. A subsequent check showed that the installed DLL differed from the pilot build. The normal installation now matches the pilot on disk and passes the 32-bit 3J.2h marker check. The earlier trial did not identify the loaded module. A separate local fixture passed eight cases covering input ownership, polling order and pause handling.

## CPU cabinet on Wine

**Passed · 2026-12-30.** The player tested all three [cabinet controls](ProjectBrief.md#local-cpu-arcade). P1 stayed under manual control and P2 fought independently. The player could leave mid-fight and after completion without a crash or unexpected disconnect.

| Input | Opponent | Reported result |
| --- | --- | --- |
| A | Easy, native CPU | Returned to the same lobby without reconnecting |
| C | Hard, custom P2 | Returned to the same lobby without reconnecting |
| Hold D and press C | Lunatic, custom P2 | Returned to the same lobby without reconnecting |

A separate simulation exercised Easy, Hard, Lunatic and Easy again. It confirmed that the custom P2 controller stayed inactive on Easy and delivered 180 inputs on each custom difficulty. The live report establishes lobby continuity. [Switching cabinets](KnownIssues.md#lob-01) and multiplayer relay use require separate checks.

## Build the client

For a fresh checkout, run these commands in a directory where `UniSokuLobbies` does not already exist. Keep any older development checkout and archives intact.

```sh
git clone --single-branch --branch experimental --recurse-submodules https://github.com/ThinMin/UniSokuLobbies.git
cd UniSokuLobbies
git submodule status --recursive
```

On Linux, run the local checks with Python 3 and GNU C++17. The SDK layout test compiles a freestanding 32-bit object. The gameplay fixtures run natively with synthetic state.

```sh
python3 tools/soku-test.py check --sdk src/SokuMod/SokuLib/src
```

On Arch Linux with CMake, Ninja, Wine and x86 msvc-wine wrappers under `/opt/msvc/bin/x86`, use a fresh build directory. Set `-DMSVC_BIN=/path/to/wrappers` if needed. Run the last check on the machine with the private game installation.

```sh
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=toolchain-x86-sfml.cmake -DCMAKE_BUILD_TYPE=Release -DSOKULOBBIES_CLIENT_ONLY=ON &&
cmake --build build --config Release --target SokuLobbiesMod &&
python3 tools/soku-3j2.py --check
```

The Windows CI equivalent uses Visual Studio 2022 with the Win32 C++ toolset.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32 -DSOKULOBBIES_CLIENT_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target SokuLobbiesMod
```

Keep the built DLL and its matching PDB private. The [pilot guide](../tools/sokutest/3J2.md) explains which run ID to use and when a queue can start.
