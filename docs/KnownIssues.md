# Known issues

Reviewed 2026-12-30 · [Project brief](ProjectBrief.md) · [Current state](CurrentState.md) · [Roadmap](Roadmap.md)

**Current priority.** The [CPU cabinet passed](CurrentState.md#cpu-cabinet-on-wine) on Wine. Next, check [multiplayer and replay playback](CurrentState.md#remaining-live-checks). The [foreground stop](#interrupted-offline-battle) and [different-cabinet test](#lob-01) remain open.

| Symptom | Start here |
| --- | --- |
| Missing include or test launcher on a fresh checkout | [BUILD-02](#build-02) |
| Automatic start crashes at VS Player or records no title input | [RUN-01](#run-01) |
| Game closes before the victory screen | [Batch exits](#window-closes-before-the-victory-screen) |
| Request 5 still shows running after a PASS | [Planned interruption](#planned-interruption-after-request-5) |
| `selection-mismatch` before battle | [Selection Match Protection](#selection-match-protection) |
| Both bots stop during an offline battle | [Interrupted offline battle](#interrupted-offline-battle) |
| Correct fighters appear but the recorded route cannot be replayed | [RUN-02](#run-02) |
| Both players stay active but the fight stops progressing | [AI-01](#ai-01) |
| Lobby menu times out or lists an unreachable room | [Room access](#room-access) |
| Switching cabinets or leaving a room crashes the client | [LOB-01](#lob-01) |

## BUILD-02

**Resolved on experimental.** The import at `130c41c` referenced four absent headers. The [restoration](https://github.com/ThinMin/UniSokuLobbies/commit/b1c9d1e6647b43880caac17603ded611f3f6f7c0) includes `OfflineSession.hpp`, `OfflineDuel.hpp`, `OfflineRoute.hpp`, `OfflineProgress.hpp`, 36 files under `tools/` and `toolchain-x86-sfml.cmake`. The [fresh checkout build](CurrentState.md#build-the-client) uses SokuLib `5178265`, curl `93d0928` and mbedTLS `e483a77`. The x86 Release build and the synthetic suite passed. A cross-build still requires a local MSVC toolchain.

## RUN-01

**Resolved for the tested 3J.2h configuration. Three consecutive Wine starts passed.** A previous forced transition crashed before character selection. The supervised 3J.2d start reached a natural finish via the game handler. Its title probe bound none of 520 polls. The old counter combined a pointer identity check with scene, focus and input checks, so the underlying cause remains uncertain.

**3J.2e Wine finding.** All 641 polls missed the four known input identities. References were present, with one poll per title callback and no focus or safety rejections. The verified selection and terminal score remain usable as match evidence only.

**3J.2f Wine finding.** Both inputs agreed on the opening A and the following three Downs and A. All 103 direct menu samples failed the combined flag check, while the live controller had zero unsafe polls. The aggregate counter cannot identify which field was nonzero. The older recorder also rejected state 2 before a press.

**3J.2g Wine finding.** All five physical presses were accepted. Source 7 paired the direct SDK vertical-axis reference with a safe controller poll. The separate SDK flag mask stayed at 4 and the controller reported no unsafe inputs. The first callback establishes the reference, so 1,096 bound out of 1,097 is complete. The unmatched count describes pointer comparisons on the polled map. See [title evidence](../tools/sokutest/3J2.md#read-the-title-evidence).

**3J.2g replay crash.** Both Wine dumps and the log report `0xc000000d` at `0x0081FF7C` in `th123.exe`. The last checkpoint has four accepted title presses, position 3 in state 2 and zero selection taps. The dumps share a return address at `UniSokuLobbies.dll+0xC3596`. The supplied PDB places it immediately after the native title call in `TitleOnProcess`. Neither dump includes a CodeView identifier to authenticate that symbol match.

**Working explanation.** Manual A reached both the controller and the menu. The 3J.2g replay wrote A only to the menu. The game may need the initiating controller when assigning players. The dumps identify the failing transition but do not establish that explanation.

**Implemented on experimental.** 3J.2h records the controller slot and issues each source 7 press in the current controller poll. The same edge must appear in the SDK menu before the game processes it. A missing edge stops the route with `title-controller-not-delivered`. There is no menu-only retry. Older `W` plans are rejected. Sources 5 and 6 are diagnostic only.

**3J.2h Wine verification.** A new supervised capture and the first fully automatic replay both reached a 2–0 terminal score. The automatic run passed 5/5 title steps, 122/123 bound callbacks and all 36 selections. The swapped automatic replay also passed 5/5 with 122/123 polls bound and reached a natural finish. Neither standalone replay reproduced the 3J.2g crash. These results support the controller change without proving the exact cause.

**A complete step counter can accompany an invalid path.** The title recorded 5/5 required steps and `invalid=true`. It saw 11 presses on both sources. After the opening A, six Down presses took the cursor from position 0 to 6. Three Up presses returned it to VS Player at 3 before the final A. That detour invalidates automatic title replay. The log also shows 61 polls outside the title context and zero unfocused polls. Use `--learn-title` for a fresh title capture. Preserve the selection and result.

**Tenshi mirror observation.** The manual title reached 5/5 steps but was marked invalid. The report shows seven SDK input edges, 269/331 bound polls, 61 outside the title context and zero unfocused polls. The summary does not identify the extra inputs. The verified fight and rematch remain valid evidence.

**Assisted mirror title.** The fourth Down moved past VS Player at tick 473. Up at 494 returned to VS Player. The 5/5 counter measures required steps and excludes extra inputs. The seven matching controller and SDK inputs include this detour. No focus loss was recorded. This capture remains ineligible for replay.

**Mirror title retry passed.** The launcher accepted the manual title with 5/5 steps, 598/599 bound polls and **Next full pilot**. Automatic replay passed 5/5 with 122/123 bound polls, delivered 39 selection taps and reached a terminal score. The earlier crash did not recur.

**Consecutive starts verified.** All three requests in the first Wine queue passed on attempt one. Each replay entered selection, reached a terminal score and exited before the launcher advanced. The original crash did not recur. Its exact cause remains unproven.

### Window closes before the victory screen

A batch window may close as soon as the client saves a terminal result. Check the score, traces and journal. A verified finish counts even if the victory screen never appears. A stall or tick limit is inconclusive. Missing results, failed checks or a stuck window need investigation. Keep the journal and affected run ID.

### Planned interruption after request 5

**Recovery verified on Wine.** The launcher left the fifth entry running after archiving its result. Both the dry run and the live resume showed four finished, one running and five pending. Request 5 reused its original attempt ID. The first new launch was request 6. The journal reconciled ten finishes with zero retries. A second printout of the same score during `recover` counts once. If a future test launches a replacement game for a completed request, retain the journal and both attempt IDs.

### Selection Match Protection

The [Wine check](CurrentState.md#selection-match-protection) passed with 36 taps. Only `--test-mismatch` treats this rejection as a success. The launcher must verify the entire title and selection replay, the original fighters, decks and stage, and the absence of a start or result. The game can continue loading with both bots disabled. Close it normally after the report.

During a normal automatic or batch run, `selection-mismatch` means the selection failed the loading check. An incomplete route can cause the same error. Compare `sent` and `steps` with `route.txt`, then compare `selected` with `target` in `selection.json`. A `battle-mismatch` occurs at the first playable frame. Check `live` and the game mode as well. Preserve the diagnostics and original pilot. Do not collect the rejected run as a match.

### Interrupted offline battle

In the [Wine trials](CurrentState.md#background-play-and-pause), one fight continued during a workspace switch and a separate pause trial produced `battle-interrupted`. The launcher reports the first check that detected a problem. Record the action taken as well as the message.

| Observation | How to interpret it |
| --- | --- |
| `lost-battle-focus` or `battle-interrupted` during the planned intervention | Keep the run in diagnostics. Verify both bots stay stopped and no winner is recorded. Note the action taken, since the error alone cannot distinguish a window change from a menu. |
| Workspace switch followed by a verified finish | Count the match once. Record background play and leave the foreground stop open. |
| Pause with no recorded stop | Keep the pause check open. Preserve the diagnostics and note whether either bot resumed. |
| `repeated-guard-stall` or `live-tick-limit` | Record an inconclusive fight. It counts toward the stall or limit totals and cannot verify the interruption. |
| Runner input outside a requested offline session | Stop testing and record the mode, client build and reproduction steps. Keep [ordinary play checks](CurrentState.md#remaining-live-checks) open. |

When `error.txt` and `result.json` both exist, a module error takes precedence. Older launchers could suggest `--collect` for an aborted battle. The updated watcher keeps the attempt in diagnostics. The game may stay open after both bots stop. Close it normally. An already verified `selection.json` describes the start and cannot prove a clean finish.

The [focus and pause procedure](../tools/sokutest/3J2.md#focus-and-pause) uses the original finished automatic pilot for each fresh launch. Never reuse the diagnostic ID as a pilot. The [live checklist](CurrentState.md#remaining-live-checks) tracks normal control separately.

## RUN-02

**Resolved for the original route.** The validator expanded 23 observed taps to 36. All five assisted pilots and the fully automatic 3J.2h replay delivered those 36 selections. The fighters, decks and stage agreed at loading and first play. Preserve that recording. For new routes use separate taps and accept expansion only when the recorded transitions support it.

**Swapped selection verified on Wine.** A held Right moved the second fighter cursor from 10 to 11, then from 11 to 12 exactly 35 callbacks later. The validator recovered a single repeat on the shared input map. The resulting plan has 33 recorded taps plus one Right, for 34 total. It adds no confirmations and leaves the observation unchanged. The assisted pilot and the fully automatic replay each delivered all 34 taps and verified `[1,14,0,0,5]`.

**Mirror selection recovered under Wine.** The original observation retains `usable=false`. The launcher recovered one repeated direction. Both assisted runs and the automatic replay delivered all 39 taps, verified `[14,14,0,0,5]` and reached terminal scores. Title capture is tracked separately in [RUN-01](#run-01).

## AI-01

**Repeated guarding can stall a match.** The Lunatic Tenshi versus Lunatic Marisa loop remains open. Later Wine queues used mixed difficulties. Both controllers may continue delivering inputs while neither makes progress. Record the stop as inconclusive and retain it in the stall count. Verify both seat orders and check that ordinary defensive play with continuing damage is unaffected.

## Room access

Check the directory and the room separately. If both TCP connections time out despite active listeners, compare the destination of incoming traffic with the host running each service. A forwarding rule can send traffic to another machine before the local service sees it.

The directory can advertise a private registration address. If the lobby menu opens but the listed room is unreachable, press Spell Card in the main lobby menu, enter the reachable room host and port, then choose Join Lobby. Keep the client directory port unchanged. Lobby access and a local CPU fight do not establish that a multiplayer match used the UDP relay.

## LOB-01

**Position worker during disconnect.** An earlier race allowed the worker to read the local player after disconnect cleared it. The [position worker](../src/SokuMod/Connection.cpp) now checks the player under the position lock.

**Live coverage.** The player exited CPU fights early and after completion without a crash or unexpected disconnect. To verify the original sequence, select a cabinet, leave it, select a different cabinet, then disconnect and rejoin. Record the loaded build. Diagnose any recurrence with symbols from that build.

## Reporting a failure

Include the branch, commit, build marker, game mode, last successful step and expected outcome. Remove credentials, network addresses, profile data and chat text from public reports. Keep raw dumps and game files private.
