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

**3J.2e Wine finding.** All 641 polls missed the four known input identities. References were present, with one poll per title callback and no focus or safety rejections. The verified selection and terminal score remain usable as match evidence only.

**3J.2f Wine finding.** Both inputs agreed on the opening A and the following three Downs and A. All 103 direct menu samples failed the combined flag check, while the live controller had zero unsafe polls. The aggregate counter cannot identify which field was nonzero. The older recorder also rejected state 2 before a press.

**3J.2g test.** A directly referenced menu buffer can have a stable flag pattern distinct from the controller poll. The new path checks the pattern and requires matching presses, releases and menu responses. Controller pause, select, replay, focus and mode checks remain active. See [title evidence](../tools/sokutest/3J2.md#read-the-title-evidence). Close only after repeated unattended starts succeed. Never infer a score from an early exit.

## RUN-02

**Held-direction recovery verified for one selection.** The validator expanded 23 observed taps to the exact 36 steps delivered in all three assisted pilots. Fighters, decks and stage matched at loading and first play. Keep the original recording unchanged. Record separate taps if expansion rejects a route. Full unattended validation remains linked to [RUN-01](#run-01).

## AI-01

**Repeated guarding can stall a match.** Both controllers may continue delivering inputs while neither makes progress. Record the stop as inconclusive and retain it in the stall count. Verify both seat orders and check that ordinary defensive play with continuing damage is unaffected.

## LOB-01

**Position worker during disconnect.** An earlier race allowed the worker to read the local player after disconnect cleared it. The fix checks the player under the position lock. Retest leaving a cabinet, selecting another and reconnecting. Diagnose any recurrence with symbols from the exact client build.

## Reporting a failure

Include the branch, commit, build marker, game mode, last successful step and expected outcome. Remove credentials, network addresses, profile data and chat text from public reports. Keep raw dumps and game files private.
