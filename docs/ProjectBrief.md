# UniSokuLobbies

Updated 2026-12-31 · [Current state](CurrentState.md) · [Roadmap](Roadmap.md) · [Known issues](KnownIssues.md)

UniSokuLobbies adds a relay to SokuLobbies so players can connect when their networks prevent direct UDP hole punching. The experimental branch lets players practice locally from a lobby cabinet and lets developers measure two AI-controlled seats in a private game copy. A separate roaming lobby bot client is outside this repository.

## Choose a branch

| Branch | Use it for |
| --- | --- |
| [master](https://github.com/ThinMin/UniSokuLobbies/tree/master) | Directory, room and relay changes without the custom AI commits |
| [experimental](https://github.com/ThinMin/UniSokuLobbies/tree/experimental) | The same networking base plus the CPU cabinet, combat controller, offline match hooks and these documents |

For a fresh checkout, use the [Win32 build instructions](CurrentState.md#build-the-client). The client-only option skips the server SFML dependency. For an existing verified route, keep its exact DLL and configuration.

## Current development priority

The goal is a challenging, fair Lunatic opponent across the 20-fighter roster. Keep combat at 3G.3 while validating the offline runner on `experimental`. Run the [remaining checks](CurrentState.md#remaining-live-checks) on the existing 3J.2h setup.

- **Verified on Wine.** Three consecutive starts passed. The [ten-request queue](CurrentState.md#ten-request-wine-queue) recovered the fifth result without replaying it. [Selection Match Protection](CurrentState.md#selection-match-protection) stopped a deliberately wrong stage before AI control.
- **[Background play and pause](CurrentState.md#background-play-and-pause).** One active duel finished during a workspace switch. A separate pause trial stopped with no verified winner. The foreground stop remains open on Wine.
- **[CPU cabinet](CurrentState.md#cpu-cabinet-on-wine).** All three settings passed. The player could exit mid-fight or after completion and return to the same lobby without reconnecting.
- **Next.** Verify [a human network match and replay playback](../tools/sokutest/3J2.md#ordinary-play). Repeat the local two-seat check with the verified DLL loaded.
- **After 3J.2.** Compare fixed gameplay inputs and simulation state at normal speed before benchmarking or expanding to the whole roster. Use [the roadmap](Roadmap.md) for the sequence and acceptance criteria.

## How the components fit together

| Source | Responsibility |
| --- | --- |
| [Common](../src/Common/) | Packets, text encoding and sockets shared by the client and servers |
| [MainServer](../src/MainServer/) | Directory that lists rooms |
| [Server](../src/Server/) | Room membership, arcade coordination and relay allocation |
| [SokuMod](../src/SokuMod/) | Windows client module, menus, local UDP bridge and match lifecycle |

When a match uses the relay, the server announces an endpoint. Both primary players register there. The joining game connects to a local bridge that forwards traffic to the relay. A visible room listing alone does not establish that both players can reach it.

## Local CPU arcade

The cabinet keeps the lobby connection open while the player fights locally. The choice applies to the current visit. Hard and Lunatic use hand-written rules. See [bot training and evaluation](BotTraining.md) for how the controller uses match state and how developers improve it.

| Input | Opponent | Match mode |
| --- | --- | --- |
| A | Easy | Native VS COM |
| C | Hard | Local VS Player with the mod controlling P2 |
| Hold D and press C | Lunatic | Local VS Player with the mod controlling P2 |

[CpuArcade.hpp](../src/SokuMod/CpuArcade.hpp) tracks the visit. [ArcadeCombat.hpp](../src/SokuMod/ArcadeCombat.hpp) chooses actions, [ArcadeP2.hpp](../src/SokuMod/ArcadeP2.hpp) handles inputs and [ArcadeTrace.hpp](../src/SokuMod/ArcadeTrace.hpp) records match events.

## Offline development

The offline runner is a separate test mode for two computer-controlled seats. Keep its automation confined to explicitly started offline sessions. Ordinary VS Player, the CPU cabinet, network matches and replays should retain their usual controls. Preserve focus and pause handling when testing changes.

For a change that touches both networking and AI, keep the network fix separate so it can be reviewed for master independently.
