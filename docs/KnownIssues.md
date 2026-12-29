# Known issues

Reviewed 2026-12-29 · [Project brief](ProjectBrief.md) · [Current state](CurrentState.md) · [Roadmap](Roadmap.md)

| Symptom | Start here |
| --- | --- |
| Missing include or test launcher on a fresh checkout | [BUILD-02](#build-02) |
| Automatic start fails before character selection | [RUN-01](#run-01) |
| Correct fighters appear but the recorded route cannot be replayed | [RUN-02](#run-02) |
| Both players stay active but the fight stops progressing | [AI-01](#ai-01) |
| Switching cabinets or leaving a room crashes the client | [LOB-01](#lob-01) |

## BUILD-02

**Missing offline runner dependencies.** The [experimental client entry point](../src/SokuMod/main.cpp) includes `OfflineSession.hpp`. The [reviewed tree](https://github.com/ThinMin/UniSokuLobbies/tree/130c41c1fc691a1ae34b108516b05a74c720ec5b) lacks these files from the development checkout.

- Under `src/SokuMod/` the missing headers are `OfflineSession.hpp`, `OfflineDuel.hpp`, `OfflineRoute.hpp` and `OfflineProgress.hpp`.
- The missing `tools/` directory contains the test runner, launchers and fixtures.
- The x86 cross-build configuration also uses `toolchain-x86-sfml.cmake`, absent from the baseline.

Restore the reviewed dependencies on experimental. Verify the client build and offline suite from a clean checkout with the required SDKs and submodules. A working developer checkout can mask missing files.

## RUN-01

**Native title transition needs live validation.** An earlier automatic launch failed before selection. The revised design allows the game to enter offline VS Player through its own menu. Verify that one supervised start yields a replayable sequence, then test it with controls neutral from launch. An exit before a fight starts has no score.

## RUN-02

**Held directions can invalidate a recording.** A recording can reach the requested fighters even when repeated menu movement makes it unsuitable for replay. Validate every repeated step and confirmation. If the route is ambiguous, record separate taps. Require agreement between the request, the loading screen and the first playable frame.

## AI-01

**Repeated guarding can stall a match.** Both controllers may continue delivering inputs while neither makes progress. Record the stop as inconclusive and retain it in the stall count. Verify both seat orders and check that ordinary defensive play with continuing damage is unaffected.

## LOB-01

**Position worker during disconnect.** An earlier race allowed the worker to read the local player after disconnect cleared it. The fix checks the player under the position lock. Retest leaving a cabinet, selecting another and reconnecting. Diagnose any recurrence with symbols from the exact client build.

## Reporting a failure

Include the branch, commit, build marker, game mode, last successful step and expected outcome. Remove credentials, network addresses, profile data and chat text from public reports. Keep raw dumps and game files private.
