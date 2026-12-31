# UniSokuLobbies

UniSokuLobbies extends SokuLobbies with a relay for players on university networks and other connections where direct UDP hole punching fails. Use [master](https://github.com/ThinMin/UniSokuLobbies/tree/master) for the stable networking branch.

This **experimental** branch also contains the local CPU cabinet, fighter AI and offline duel runner.

- [Roadmap](docs/Roadmap.md) covers the project goals, milestones and acceptance criteria.
- [Project brief](docs/ProjectBrief.md) explains the relay, cabinet controls and branch roles.
- [Bot training and evaluation](docs/BotTraining.md) explains how Hard and Lunatic make decisions and how playtests guide rule changes.
- [Current state](docs/CurrentState.md) separates live Wine results from fixture tests and includes [Win32 build instructions](docs/CurrentState.md#build-the-client).
- [Known issues](docs/KnownIssues.md) covers crashes, safety stops and stalled matches.
- [Test guide](tools/sokutest/README.md) lists local checks, manual duels and automated matches.
