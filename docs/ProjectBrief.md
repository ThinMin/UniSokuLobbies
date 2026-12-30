# UniSokuLobbies

[Current state](CurrentState.md) · [Roadmap](Roadmap.md) · [Known issues](KnownIssues.md)

UniSokuLobbies adds a relay to SokuLobbies so players can connect when their networks prevent direct UDP hole punching. The experimental branch also adds local CPU opponents and work toward repeatable offline matches.

## Choose a branch

| Branch | Use it for |
| --- | --- |
| [master](https://github.com/ThinMin/UniSokuLobbies/tree/master) | Directory, room and relay changes without the custom AI commits |
| [experimental](https://github.com/ThinMin/UniSokuLobbies/tree/experimental) | The same networking base plus the CPU cabinet, combat controller, offline match hooks and these documents |

Use the [Win32 build instructions](CurrentState.md#build-the-client) for a clean checkout. The client-only option skips the server SFML dependency. The 3J.2h offline runner completed a hands-off Wine match in each seat order for Tenshi Lunatic versus Marisa Hard. The Tenshi mirror passed rematch control and the assisted 39-tap selection. An extra Down and Up invalidated the title. Keep the DLL unchanged to [retry the assisted title](../tools/sokutest/3J2.md#retry-an-assisted-title) and complete a hands-off mirror before the [three-start and recovery tests](../tools/sokutest/3J2.md#verify-three-starts-then-ten-requests). The queue tests have synthetic coverage and await live verification.

## How the components fit together

| Source | Responsibility |
| --- | --- |
| [Common](../src/Common/) | Packets, text encoding and sockets shared by the client and servers |
| [MainServer](../src/MainServer/) | Directory that lists rooms |
| [Server](../src/Server/) | Room membership, arcade coordination and relay allocation |
| [SokuMod](../src/SokuMod/) | Windows client module, menus, local UDP bridge and match lifecycle |

When a match uses the relay, the server announces an endpoint. Both primary players register there. The joining game connects to a local bridge that forwards traffic to the relay. A visible room listing alone does not establish that both players can reach it.

## Local CPU arcade

The cabinet keeps the lobby connection open while the player fights locally. The choice applies to the current visit.

| Input | Opponent | Match mode |
| --- | --- | --- |
| A | Easy | Native VS COM |
| C | Hard | Local VS Player with the mod controlling P2 |
| Hold D and press C | Lunatic | Local VS Player with the mod controlling P2 |

[CpuArcade.hpp](../src/SokuMod/CpuArcade.hpp) tracks the visit. [ArcadeCombat.hpp](../src/SokuMod/ArcadeCombat.hpp) chooses actions, [ArcadeP2.hpp](../src/SokuMod/ArcadeP2.hpp) handles inputs and [ArcadeTrace.hpp](../src/SokuMod/ArcadeTrace.hpp) records match events.

## Offline development

The offline runner is a separate test mode for two computer-controlled seats. Keep its automation confined to explicitly started offline sessions. Ordinary VS Player, the CPU cabinet, network matches and replays should retain their usual controls. Preserve focus and pause handling when testing changes.

For a change that touches both networking and AI, keep the network fix separate so it can be reviewed for master independently.
