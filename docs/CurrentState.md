# Current state

Reviewed 2026-12-29 · [Project brief](ProjectBrief.md) · [Roadmap](Roadmap.md) · [Known issues](KnownIssues.md)

**The next task is to make the experimental client buildable from a fresh checkout.** The offline match hooks are present, but the headers they depend on and the test tools are missing from the published baseline.

## Code baseline

| Branch | Revision reviewed | Contents |
| --- | --- | --- |
| master | [fa3ebbe](https://github.com/ThinMin/UniSokuLobbies/commit/fa3ebbefb6e3e027f8b5ba531e7466657f695bc5) | University network support and the repository README |
| experimental | [130c41c](https://github.com/ThinMin/UniSokuLobbies/commit/130c41c1fc691a1ae34b108516b05a74c720ec5b) | The master baseline plus six commits covering CPU opponents, diagnostics and offline match automation |

The links identify the source revisions reviewed for this document. Documentation commits can advance the branch without changing the client.

## What the evidence supports

| Area | Established | Still to verify |
| --- | --- | --- |
| Lobby cabinet | Native CPU and custom local P2 matches have been played. | Confirm clean return to the lobby after rebuilding. |
| Offline duels | A complete development checkout has demonstrated paired input delivery, natural endings, stall detection and release of movement controls. | Reproduce the checks from the published branch once the missing files are restored. |
| Automatic startup | The revised 3J.2d design uses the native title transition. | Verify a supervised start and then an unattended start under Wine. |
| Match queues | Queue validation and recovery are part of the test design. | Confirm repeated launches, interruption and recovery in the game. |

## Next steps

1. Resolve [BUILD-02](KnownIssues.md#build-02). Verify the required source files, submodule revisions and build dependencies in a clean checkout.
2. Run the offline regression suite and build the 32-bit client. Record the tested revision and build marker separately from the source baseline above.
3. Follow the [automatic startup checklist](Roadmap.md#automatic-startup). Keep combat behavior fixed so that startup failures can be diagnosed independently of balance changes.

A completed fight proves that the match reached a terminal score. Selection replay, control release and deterministic simulation each need separate checks.
