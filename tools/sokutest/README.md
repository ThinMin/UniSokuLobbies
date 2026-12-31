# SokuLobbies local tests

Run from the root of the `experimental` checkout. See [current results](../../docs/CurrentState.md) for the last verified build and remaining live tests. The log commands also read older 3G.2 event files. Processing stays local.

| Goal | Start here |
| --- | --- |
| Understand how the bot improves and try a specific drill | [Bot training and the Marisa example](../../docs/BotTraining.md#try-the-marisa-drill) |
| Check the 3G.3 controller and 3J runner without Wine | [Synthetic suite](#check-the-controller) |
| Record a human match against the cabinet | [Session capture](#capture-a-real-session) |
| Choose both fighters by hand and watch one duel | [3J.1a manual start](DUEL.md) |
| Record a route, replay a selection or recover a queue | [3J.2h offline runner](3J2.md) |
| Check focus loss and pause on a validated pilot | [Separate safety trials](3J2.md#focus-and-pause) |

## Check the controller

Use Python 3.9 or later and a C++17 compiler on little-endian Linux. The default compiler is `g++`. The default checks take a few seconds here. They compile the current checkout with small substitutes for the game engine, execute the actual controller and cabinet code, and clean up temporary files. They do not need Wine, game assets, a display, Python packages or a Gemini account.

```sh
python3 tools/soku-test.py
```

The command returns zero on success and nonzero on failure. It covers cabinet entry and return, pause and input ownership, offensive routes, guard timing, resource conditions, hover vs. approach on both sides, normal and Tempest settings, and event export. Movement and weather in the fixtures are supplied directly. Collision detection and actual engine physics require live play.

The final check compares 1,500 synthetic samples for each ordered matchup in Hard and Lunatic, including mirrors. The reference records the delivery flags and a fingerprint of each sequence of P2 inputs for the 3G.3 controller. An unexpected difference identifies a change in behavior. It does not tell you whether a fighter became stronger. Passing this check gives no win-rate estimate.

For an intentional change to one Lunatic P2, allow its input fingerprint to change during development. The specific drills, other characters, Hard mode and delivery flags remain checked. Repeat the option for a second fighter if needed.

```sh
python3 tools/soku-test.py check --allow-lunatic Alice
```

For optional address and undefined-behavior checks, use `check --sanitize`. To include the 32-bit field-offset check and native input types, add `--sdk path/to/SokuLib/src`. The 32-bit check compiles a freestanding object with platform stubs. It does not build the DLL.

## Capture a real session

Run the watcher in another terminal and leave the game focused. It watches for the full event file exported on return to the lobby. On the original pack layout the default game directory is `~/projects/soku/Touhou 12.3 - Hisoutensoku/Soku`. If more than one lobby DLL is present, supply the exact log path.

```sh
python3 tools/soku-test.py watch --new-only
```

For a specific location and playstyle, use a label. It applies to all visits until the watcher is stopped with Ctrl+C. Without a label the field stays blank. The tool does not infer a playstyle from the logs.

```sh
python3 tools/soku-test.py watch "/path/to/mod/LocalAI-events.txt" --new-only --label aggressive
```

Without `--new-only`, the watcher imports the existing export at startup. To process earlier event files, even if you renamed them, use

```sh
python3 tools/soku-test.py import path/to/first.txt path/to/second.txt
```

The four-line summary alone lacks the required event data. The watcher polls the file every 0.35 seconds and waits for a stable replacement. A file replaced again before it can be copied may be missed. Start the watcher before playing and look for the saved visit after returning to the lobby.

## Output

By default, the archive is `~/Soku-playtests`. Use `--out DIRECTORY` to choose a dedicated location.

- `matches.csv` contains one row per recorded match. The tool rebuilds it from the saved summaries. Keep any edits in a separate copy.
- `visits/<visit>/events.txt` is the original event file. Identical files are archived once. A repeat import keeps the original label.
- `visits/<visit>/review-*.txt` contains the Gemini prompt and selected evidence. Upload this file manually if you want an independent review. The helper is bundled.
- `visits/<visit>/summary.json` supplies the rows for the index.

The visit counters repeat across rematches. Do not add them together within a single visit. A blank metric means that the export lacks sufficient information. P2 HP loss is omitted for multi-match files because the summary gives a visit total. The winner field distinguishes incomplete visits. Keep them out of win rates.

`capture_flags` reports accounting issues, truncated event histories, interrupted visits and pauses. `review_flags` marks events worth checking such as guard crushes, timeouts and the Marisa routes under test. One flag alone cannot establish a bug. The CSV reports candidate action starts and evidence from the recorded file. A timeout is a missing observed start within the recorder window.

## Real matches

Use a human P1 for targeted playtests and baits. Keep those results separate from [offline duels](DUEL.md), where the same controller build drives both seats. The duel command needs a game pack, Wine and a rebuilt client. It uses a private copy and a manual match start.
