# Current state

Updated 2026-12-30 · [Project brief](ProjectBrief.md) · [Roadmap](Roadmap.md) · [Known issues](KnownIssues.md)

**Next Wine test** — [Capture a clean title](../tools/sokutest/3J2.md#recover-a-held-direction) for the observed Tenshi mirror. Keep the same 3J.2h DLL and use `--expand-holds --learn-title`. Verify the 39 selection taps before attempting a fully automatic replay.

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

The 3G.3 controller and the stable networking branch remain unchanged. Documentation commits may advance the branch beyond the tested code.

## Build and synthetic verification

- [BUILD-02](KnownIssues.md#build-02) is resolved. The [clean Windows build](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52618618685) compiled and linked the x86 Release DLL with the pinned submodules.
- [3J.2h checks](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52668227787) passed on Windows and Linux. The x86 Release DLL carries `SOKU-3J2H-TITLE`. The synthetic model propagated each controller press to the menu and exercised four- and five-press starts. Dropping the last A at position 3 stopped the route with four steps and no selection input. The tests also cover a changed device, conflicting keys, a second poll, lost focus, a changed flag and an ignored confirm.
- The 32-bit SDK field offsets passed. All 800 reference cases matched 3G.3 across 400 ordered pairs, two difficulties and 1,500 samples per case. Synthetic titles, ownership changes, focus loss, incorrect selections, stalls, interrupted queues and conflicting archives are exercised without the game.
- [Launcher checks](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52723395728) passed on Linux and Windows. A synthetic test used C++ fixture archives for all three pairings. It rejected assisted IDs, wrong seats, difficulties, decks, stage, conflicting archives and an altered recovery order. The watcher left request five running after its archive was available. Resume reconciled that ID once and completed all ten requests in ten launches. A second resume started no games. These checks model the game and process exit.
- [Observation checks](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52725612688) passed on Linux and Windows. The launcher tests cover a held direction on the shared map, a valid title, an invalid title with a complete step counter and rejection of a broken route. The C++ runner delivered the 34-step plan in a model with simulated title responses and selection changes. The model reached `[1,14,0,0,5]`. With different repeat timing, a missing confirm, a changed input handoff or a skipped position, validation failed.
- The local synthetic suite passed with all 800 reference cases identical to 3G.3. In a separate Python test, a simulated Tenshi mirror with invented cursor states and timing recovered the exact 39-tap reference from 38 recorded taps and one repeat. Moving the repeat by one tick caused rejection. This check used no game or player archive.

## Wine evidence

The 3J.2d assisted run used physical P1 Tenshi Lunatic and P2 Marisa Hard, deck slots 0/0 and stage 5. The 23 observed taps expanded to exactly the 36 delivered selections. The requested, loaded and playable targets agreed. P1 won 2–0 with 4,131 paired inputs and zero partial deliveries, blocked inputs, frame gaps or invalid maps.

The 3J.2d title probe recorded 520 polls, zero bound inputs, zero steps and `replay=false`. Its combined counter could not explain the rejection.

**3J.2e on Wine.** The launcher verified the new client marker and matching non-client hashes. The same 36-step selection and target passed again. P1 won 2–0, with 4,708 paired deliveries, zero partial, blocked, gap or invalid-map counts and 59.89 live ticks/s. All 641 title polls were unmatched, with zero missing, multiple, null-reference, focus, suppression, context or safety counts. The title remained at 0/4 steps and `replay=false`.

**3J.2f on Wine.** The 36 selections passed again. Tenshi won 2–0 with 3,661 paired inputs and no partial, blocked, skipped-frame or invalid-map counts. The title had 104 polls. The 103 comparable samples all showed a direct SDK reference. Both sources recorded A, Down, Down, Down, A on callbacks 47, 72, 80, 89 and 104. The first A changed the state from 0 to 2 at position 0. The final A returned the selection scene at position 3. The controller reported no unsafe polls or lost focus. The separate menu check rejected all 103 samples. That build also excluded state 2 as a starting state.

**3J.2g on Wine.** The assisted pilot learned all five presses and reached offline VS Player. Source 7 bound 1,096 of 1,097 callbacks. The first callback establishes the reference. The vertical-axis reference and flag mask 4 stayed stable. Both input sources agreed with zero conflicts, unsafe samples or lost focus. The runner emitted no title pulses during capture. It then delivered all 36 selection taps. P1 won 2–0 with 4,092 paired inputs and zero partial deliveries, blocked inputs, frame gaps or invalid maps.

**3J.2g unattended attempt failed.** The runner reached VS Player. The game crashed in the native title handler before any selection taps. The checkpoint shows four accepted presses, position 3 and state 2. No fight or score was recorded. See [RUN-01](KnownIssues.md#run-01).

**3J.2h Wine results.** The player reported both runs from the same client. The assisted start captured 5/5 title steps. The next start replayed all five, entered offline VS Player and reached a terminal score without manual input. Both used Tenshi Lunatic on P1, Marisa Hard on P2, deck slots 0/0 and Bhava-Agra (stage 5).

| Start | Title replay | Bound / polls | Selection taps | Paired inputs | Time from first play | Live ticks/s | Score |
| --- | --- | ---: | ---: | ---: | ---: | ---: | --- |
| Assisted | No | 984/985 | 36 | 5,135 | 92.09 s | 59.89 | P1 2–0 |
| Automatic | Yes | 122/123 | 36 | 4,270 | 78.12 s | 59.94 | P1 2–0 |

Both reports show a verified `[14,1,0,0,5]` target, complete traces, and zero partial, blocked, frame-gap or invalid-map counts. Within each run the selection and first playable seeds matched. The two runs used different seeds. This was the first fully automatic start for the original pairing. The runner did not force the seed or test deterministic replay.

**Swapped observation under Wine.** The player selected Marisa Hard on P1 and Tenshi Lunatic on P2, both first decks and stage 5. The recorded, loaded and live target was `[1,14,0,0,5]`. P2 won 2–0. Both seats received 3,973 inputs with no partial deliveries, blocks, gaps or invalid maps. Both traces passed. The rematch check verified independent horizontal movement with the AI count frozen.

**Saved menu evidence.** The title recorded 5/5 required steps and `invalid=true`. It saw 11 presses on both sources. After the opening A, six Down presses took the cursor from position 0 to 6. Three Up presses returned it to VS Player at 3 before the final A. That detour invalidates automatic title replay. The log also shows 61 polls outside the title context and zero unfocused polls. A held Right moved the second fighter cursor from 10 to 11, then from 11 to 12 exactly 35 callbacks later. The validator recovered a single repeat on the shared input map. The resulting plan has 33 recorded taps plus one Right, for 34 total. It adds no confirmations and leaves the observation unchanged.

**Swapped assisted pilot on Wine.** The launcher accepted the new 5/5 title with 407 of 408 polls bound and printed **Next full pilot**. The title was manual (`replay=false`). Automatic selection delivered all 34 taps, including the recovered Right, and verified `HL [1,14,0,0,5]`. P2 Tenshi Lunatic beat P1 Marisa Hard 2–0. Both seats received 4,088 inputs with zero partial deliveries, blocks, frame gaps or invalid maps. The terminal reported complete traces and a final score.

**Swapped automatic replay on Wine.** The player’s terminal output shows a fully automatic start with 5/5 title steps, 122/123 bound polls and all 34 selection taps. The runner verified `HL [1,14,0,0,5]`. P2 Tenshi Lunatic beat P1 Marisa Hard 2–0. Both seats received 4,004 inputs. Both traces were complete, with zero partial deliveries, blocks, frame gaps or invalid maps. The two seat orders have each passed one standalone automatic start.

**Tenshi mirror observation on Wine.** The player reported a natural 1–2 finish for P1 Tenshi Lunatic against P2 Tenshi Hard. The runner verified `LH [14,14,0,0,5]` and complete traces. Each player received 7,822 inputs with zero partial deliveries, blocks, frame gaps or invalid maps. On rematch, both players moved independently while the AI input count stayed fixed.

**Replay eligibility.** The manual title reached 5/5 steps but was marked invalid. The report shows seven SDK input edges, 269/331 bound polls, 61 outside the title context and zero unfocused polls. The summary does not identify the extra inputs. The original selection remains `usable=false`. The launcher recovered one repeated direction from the 38 recorded taps and proposed 39 state-checked taps. Delivery of that plan still needs live verification. Only the original and swapped runs qualify for the queue so far. Automatic mirror replay, three consecutive launches and queue recovery still need live Wine verification.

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
