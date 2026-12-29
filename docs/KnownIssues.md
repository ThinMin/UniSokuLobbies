# Known issues

Reviewed 2026-12-29 · [Project brief](ProjectBrief.md) · [Current state](CurrentState.md) · [Roadmap](Roadmap.md)

| Symptom | Start here |
| --- | --- |
| Missing include or test launcher on a fresh checkout | [BUILD-02](#build-02) |
| Automatic start fails or records no title input | [RUN-01](#run-01) |
| Correct fighters appear but the recorded route cannot be replayed | [RUN-02](#run-02) |
| Both players stay active but the fight stops progressing | [AI-01](#ai-01) |
| Switching cabinets or leaving a room crashes the client | [LOB-01](#lob-01) |

## BUILD-02

**Resolved on experimental.** The import at `130c41c` referenced four absent headers. The [restoration](https://github.com/ThinMin/UniSokuLobbies/commit/b1c9d1e6647b43880caac17603ded611f3f6f7c0) includes `OfflineSession.hpp`, `OfflineDuel.hpp`, `OfflineRoute.hpp`, `OfflineProgress.hpp`, 36 files under `tools/` and `toolchain-x86-sfml.cmake`. The [fresh checkout build](CurrentState.md#build-the-client) uses SokuLib `5178265`, curl `93d0928` and mbedTLS `e483a77`. The x86 Release build and the synthetic suite passed. A cross-build still requires a local MSVC toolchain.

## RUN-01

**Open. Native title capture and replay under Wine.** A previous forced transition crashed before character selection. The supervised 3J.2d start reached a natural finish via the game handler. Its title probe bound none of 520 polls. The old counter combined a pointer identity check with scene, focus and input checks, so the underlying cause remains uncertain.

Use [3J.2e](../tools/sokutest/3J2.md#read-the-title-evidence) for the next supervised start. Review the source counts and exclusion counters if four steps are missing. Retain the observation. For replay, require the same source, each menu state and the native offline transition. Close only after repeated unattended starts succeed. Never infer a score from an early exit.

## RUN-02

**Held-direction recovery verified for one selection.** The validator expanded 23 observed taps to the exact 36 steps delivered in the assisted pilot. Fighters, decks and stage matched at loading and first play. Keep the original recording unchanged. Record separate taps if expansion rejects a route. Full unattended validation remains linked to [RUN-01](#run-01).

## AI-01

**Repeated guarding can stall a match.** Both controllers may continue delivering inputs while neither makes progress. Record the stop as inconclusive and retain it in the stall count. Verify both seat orders and check that ordinary defensive play with continuing damage is unaffected.

## LOB-01

**Position worker during disconnect.** An earlier race allowed the worker to read the local player after disconnect cleared it. The fix checks the player under the position lock. Retest leaving a cabinet, selecting another and reconnecting. Diagnose any recurrence with symbols from the exact client build.

## Reporting a failure

Include the branch, commit, build marker, game mode, last successful step and expected outcome. Remove credentials, network addresses, profile data and chat text from public reports. Keep raw dumps and game files private.
