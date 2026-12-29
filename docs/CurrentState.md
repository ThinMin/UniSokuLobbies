# Current state

Updated 2026-12-29 · [Project brief](ProjectBrief.md) · [Roadmap](Roadmap.md) · [Known issues](KnownIssues.md)

**Capture the four native title inputs under Wine with 3J.2e.** The last assisted pilot reached the requested fight but did not record a replayable title. Start with the original observation and follow the [pilot guide](../tools/sokutest/3J2.md).

## Implemented on experimental

| Revision | Change |
| --- | --- |
| [b1c9d1e](https://github.com/ThinMin/UniSokuLobbies/commit/b1c9d1e6647b43880caac17603ded611f3f6f7c0) | Restored four offline headers, 36 test and launcher files, and the x86 toolchain. |
| [b967cfe](https://github.com/ThinMin/UniSokuLobbies/commit/b967cfe185444c714630f32593d7e6b392d23622) | Added an opt-in Win32 client build that skips the server SFML dependency. |
| [bd2029c](https://github.com/ThinMin/UniSokuLobbies/commit/bd2029c499c1fdac30e19c9c8f7b270a5cbc30fd) | 3J.2e identifies the title input source, checks it on replay and records rejected polls. The native game handler owns the transition. |
| [89e3137](https://github.com/ThinMin/UniSokuLobbies/commit/89e3137013aa2f6579547c61a737f799bc24eec1) | Queue preflight checks completed archives, source fingerprints and attempt order. Retry counts are separate. |

The 3G.3 controller and the stable networking branch remain unchanged. Documentation commits may advance the branch beyond the tested code.

## Build and synthetic verification

- [BUILD-02](KnownIssues.md#build-02) is resolved. The [clean Windows build](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52618618685) compiled and linked the x86 Release DLL with the pinned submodules.
- [3J.2e checks](https://github.com/ThinMin/UniSokuLobbies/actions/runs/52619779425) passed on Windows and Linux, including the Win32 DLL marker and Linux fixture suite. The runner marker is `SOKU-3J2E-TITLE`.
- The 32-bit SDK field offsets passed. All 800 reference cases matched 3G.3 across 400 ordered pairs, two difficulties and 1,500 samples per case. Synthetic titles, ownership changes, focus loss, incorrect selections, stalls, interrupted queues and conflicting archives are exercised without the game.

## Wine evidence

The 3J.2d assisted run used physical P1 Tenshi Lunatic and P2 Marisa Hard, deck slots 0/0 and stage 5. The 23 observed taps expanded to exactly the 36 delivered selections. The requested, loaded and playable targets agreed. P1 won 2–0 with 4,131 paired inputs and zero partial deliveries, blocked inputs, frame gaps or invalid maps.

The title probe recorded 520 polls, zero bound inputs, zero steps and `replay=false`. That combination rules out using the assisted ID for unattended replay. It does not identify which check rejected the polls. **3J.2e still needs a live test.** Require a new assisted capture, a separate unattended result, three consecutive starts and an interrupted ten-request queue. Keep ordinary play regression and 1× simulation parity separate.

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
