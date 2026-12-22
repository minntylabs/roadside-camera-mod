# Roadside Camera Mod for Forza Horizon 6

A TV-style roadside camera for Forza Horizon 6 replays. The camera waits
beside the road ahead of your car, follows it as it passes, then jumps
ahead to the next spot, like a TV crew moving along a rally stage.

By Minnty Labs. Unofficial fan mod, not supported by Playground Games or
Microsoft. Use at your own risk.

> **Do not use this mod with online play.** While it is open, it reads and
> changes the running game's memory, and it puts changed files in the game
> folder. The game may treat that as cheating, which could get your account
> banned. Use it only offline, in single-player. Before you go online, close
> the game and the mod, then start the game again without the mod.

**Players:** download the zip from
[Releases](https://github.com/minntylabs/roadside-camera-mod/releases)
and read `README.txt` inside it (the same text as
[`mod/README_PLAYER.txt`](mod/README_PLAYER.txt)). Windows, Linux and
Steam Deck (Proton).

**You must turn on Data Out in the game, or the roadside camera can't
work.** Do this once, before you race: Settings > HUD and Gameplay >
Data Out: On, IP `127.0.0.1`, port `5300`. The mod uses it to record the
line you drive, which it needs for the replay.

## How it works

`roadside.exe` is a small Windows program with a settings window. It:

- puts the mod's replay camera file and camera names into the game
  folder while it is open, and takes them out again when it closes
  (another mod's versions of those files are kept and put back);
- reads the running game's memory to find the replay camera, its settings
  and the replay's clock;
- records your race line from the game's Data Out telemetry
  (UDP, 127.0.0.1:5300);
- during a replay, moves the game's replay camera from spot to spot
  along that line by changing camera data in the game's memory (such as position,
  zoom, shake, and which replay camera is shown).

It never injects code or changes the game's program code.

On Linux, Proton won't start the game while another program runs in the
game's Wine session, so the mod closes itself when Steam starts the game
and `reopen_linux.sh` opens it again once the game runs (see `src/proton.h`).
The mod asks Steam to start the game through `roadside_linux_launcher`, so
that Steam never becomes part of that Wine session.

## Building

Needs mingw-w64 (`x86_64-w64-mingw32-g++`), on Linux or in MSYS2:

    sh mod/companion/build.sh     # build/roadside.exe (+ test tools)
    sh mod/package.sh             # build/roadside-camera-mod.zip (Linux only)
    sh mod/linux/tests/linux_test.sh   # checks the Linux launcher and shortcut
                                       # (WINE=<Proton>/files/bin/wine: more checks)

`package.sh` also needs a Linux `g++` that can link statically, for the
launcher, and `zip`.

## Layout

- `mod/companion/src/` - the program: window (`window.cpp`, `win_*.cpp`),
  camera engine (`engine`, `director`, `roadside`, `shotplan`, ...),
  installer (`installer`, `camfile`, `strtable`, `slots`, ...), game
  memory access (`gameproc`, `livecam`, `memscan`). Fixed places in the game's
  program, which a game update can move, are all in `gameaddr.h`.
- `mod/companion/tests/` - offline checks, no game needed: race lines and
  shot planning, the settings file, the installer (on a made-up game
  folder), and keeping hold of the camera (with a stand-in game).
- `mod/linux/launcher/` - `roadside_linux_launcher`, which Linux players
  double-click: finds the game and its Proton in Steam's folders and opens
  `roadside.exe` with them.
- `mod/linux/` - also the optional app-list shortcut, and the tests of both
  (on made-up Steam folders, with a stand-in Proton).
- `mod/data/GameCameras.xml` - the game's own replay cameras (not under
  this project's licence, see `LICENSE`).

Some code comments mention research notes that aren't published here.

## Licence

MIT, see [`LICENSE`](LICENSE), except `mod/data/GameCameras.xml`.
