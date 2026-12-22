ROADSIDE CAMERA MOD for Forza Horizon 6
=======================================

A TV-style roadside camera for replays. The camera waits beside the road
ahead of your car, follows it as it passes, then jumps ahead to the next
spot - like a TV crew moving along a rally stage.

It is made for watching the replay of a race you have just driven.
Single-player event races only.


DO NOT USE THIS MOD WITH ONLINE PLAY
------------------------------------
While roadside.exe is open, it:
  - reads the running game's memory, and during replays changes the
    camera data in it (such as position, zoom, shake, which camera is shown);
  - puts a changed camera file and changed menu texts in the game folder.
It never changes the game's program code, but the game may still treat
this as cheating, which could get your account banned. Use the mod only
offline, in single-player. Before you go online, close the game and
roadside.exe, then start the game again without the mod.


WHAT'S IN THE FOLDER
--------------------
  roadside.exe         the mod: a settings window that puts the mod's
                       files into the game while it is open, starts the
                       game, records your races and moves the replay camera
  roadside.ini         detailed camera settings (distances, heights...)
  cameras.ini          what each replay camera shows, and your own camera
                       types (the window writes it)
  game_folder.txt      where the game is, if you used "Locate game"
  GameCameras.xml      the game's own replay cameras, copied unchanged
                       from the game, so the mod can install while the
                       game is closed; the mod adds its cameras to them
  LICENSE.txt          the mod's licence (MIT, open source)

For Linux / Steam Deck players only:
  roadside_linux_launcher          double-click this to open the mod
  reopen_linux.sh                  reopens the mod while the game starts and
                                   after it closes (the mod runs it, not you)
  add_or_remove_shortcut_linux.sh  optional: puts the mod in your app list
  roadside-camera.svg              the icon for that


GETTING STARTED
---------------
1. Unzip the folder anywhere (easiest: inside the game folder).
2. Close the game, then double-click roadside.exe. (Linux / Steam Deck:
   see the section near the end for how to open the mod.)
   Windows may warn about an unknown program, because the file is not
   signed. If you want to run it, click "More info", then "Run anyway".
3. On the "Replay camera slots" tab, pick what each of the game's 15
   replay cameras shows: the game's own camera or one of the mod's
   camera types. At first, cameras 1-6 show the six built-in types
   (Roadside and game cameras, Roadside Random, Lower Mix, Higher Mix,
   Further Mix, Nearer Mix) and the rest are the game's own.
4. Click "Launch game" at the top right of the window (or start the
   game as usual).
5. In the game, turn on Data Out (you only need to do this once):
     Settings > HUD and Gameplay > Data Out: On, IP 127.0.0.1, port 5300.
   THE ROADSIDE CAMERA CAN'T WORK WITHOUT IT: this is how the mod records
   the line you drive in a race, which it needs for the replay. Turn it on
   before you race; a race driven without it can't be used.

There is no install step: while roadside.exe is open, the mod's files
are in the game; when you close it, they are taken out again and the
game is back to normal. Start roadside.exe BEFORE the game: the game
reads its cameras and their names only when it starts. If the game was
started first, close the game (roadside.exe then adds its files) and
start it again. While the game runs, the slot settings are locked.
Camera types and your own shot types can still be changed while the
game runs: changes apply from the next shot, even in a replay that is
playing. Only renaming or deleting a camera type that is in a slot
waits until the game is closed (the game's menu shows its name).

If the window says the game was not found, click "Locate game" and choose
forzahorizon6.exe in the game folder. The mod remembers where it is.

To remove the mod: close roadside.exe, then delete this folder.

Note: only one camera mod can be in the game at a time. While
roadside.exe is open it keeps another mod's camera file as
CarRelativeCams.xml.before-roadside and puts it back when it closes.
Another mod's text files (InGame.str) are kept and put back the same way;
their texts keep working meanwhile, with this mod's camera names added.


IF THE MOD CRASHED (or the PC shut down while it was open)
-----------------------------------------------------------
Then its files may still be in the game. Easiest fix: open roadside.exe
and close it again. Or delete them by hand, in the game folder (the one
with forzahorizon6.exe in it):
  1. mediapc\Camera\CarRelativeCams.xml  - delete it. If a file
     CarRelativeCams.xml.before-roadside is next to it (another mod's
     camera file), rename that one to CarRelativeCams.xml.
  2. mediapc\Stripped\StringTables  - it has a folder for each language.
     In each one, delete InGame.str (the renamed camera names) and
     InGame.str.roadside. If a file InGame.str.before-roadside is there
     (another mod's text file), rename that one to InGame.str.
Nothing else is changed in the game folder.


USE
---
1. Start roadside.exe BEFORE the game (or use its "Launch game") and keep
   its window open while you play. It records the line your car drives
   (rewinds and restarts are handled) and saves it in the "paths" folder.
2. After the race, open its replay. Click Camera Type and choose one of
   the mod's camera types (for example "Roadside Random").
3. Press Play. Within a few seconds the window says "following your race
   line" and the roadside camera starts. The game keeps the camera aimed
   at your car.
Any other camera type works as normal: while one is chosen the mod only
watches and changes nothing. Switch back at any time; Restart, pausing
and letting the replay end are fine too. Keep the window open between
replays; close it when done.

If you close roadside.exe while the game is running, the mod's camera
types stay in the game's menu until the game restarts, but only show
one fixed view of your car.


HOW IT PICKS CAMERA SPOTS
-------------------------
The camera follows your most recent race: it is placed along the line
your car drove, ahead of the car, and follows it until it is well past.
Then it cuts to the next shot, picked to suit the road ahead: beside the
road; low down at its edge; high
above a bend; or far down a long straight, zoomed right in. It only uses
spots from which the car stays in view all through the shot: not hidden by
a rise in the road or by what stands inside a bend, as far as that can be
told from the line you drove. Each shot ends before the car drives out of
view. In the built-in camera types some shots stay on a wide angle from
start to end, which shows the car's speed best, some keep a medium zoom,
and in the others the zoom follows the car. The mod knows where
the car is from the replay's own clock, matched against the times it
recorded during the race. If the replay is not of that race (for
example one driven while roadside.exe was not
running), the mod leaves the camera alone and its window says
"this replay is not your latest race". The newest 40 race lines are
kept in the "paths" folder.


SETTINGS
--------
The window has four tabs:
  - Replay camera slots: what each of the game's replay cameras shows.
  - Customize Cameras: the six built-in camera types and your own. In
    the built-in ones you can only change the game cameras (see below).
    Click Copy (or New) to make your own, then choose how often (Never to
    Often) it uses each built-in shot type (Roadside, Low, High, Long
    lens, Handheld) and each of your own shot types. Changes to a type
    work straight away, even during a replay; a new type or name needs a
    game restart.
    Handheld shots: a roadside camera that shakes a little, as if held
    by hand (uses the game's own camera shake). How strongly it shakes:
    handheld_sway and handheld_jitter in roadside.ini.
    "Include game cameras": mixes in the game's own replay cameras too.
    The percentage is how much of the viewing time they get, from Rarely
    (10%) to Mostly (75%). Tick the ones you want below it; each time,
    one view of one of them shows for 3-5 seconds. This works in the built-in types too. "Roadside and
    game cameras" always includes some.
  - Custom Shots: design your own shot types. For each one choose:
      Side of the road: left, right or either (as seen from the camera,
        looking back at the approaching car).
      Distance from the racing line: how far to the side of
        the line your car drove the camera stands (1 m or more, so the
        car does not drive over it).
      Height above the road: tick one or more ranges; each shot uses one
        ticked range at random, at a random height inside it.
      Shot time: how long each shot lasts.
      Car passes the camera: early, halfway or late in the shot (how much
        of it is the car coming nearer, and how much driving away), or
        never (the car is still coming when the shot ends: good with
        Tight Zoom for long-lens shots).
      Zoom: "Change With Distance" keeps the car the same size in the
        picture all through the shot; "Tight Zoom", "Medium Zoom" and
        "Wide Shot" set the zoom once per shot, so the car grows as it
        comes nearer and gets smaller as it drives away.
      Handheld: off, or gentle / normal / strong shake.
      Used on: anywhere, straights only or bends only.
    How far ahead of the car the camera stands follows from the shot
    time, your car's real speed and when it passes the camera. If the
    car would be hidden behind a rise or bend, the mod tries the other
    side (if you chose either) and your other ticked heights, then
    another shot type of the camera type. Only if none of them is clear
    does it use the one that hides the car least. The mod does not know
    where walls, trees or hills are: cameras far from the line or low
    down can still end up behind scenery.
  - Log: what the mod is doing. The folder "logs" next to roadside.exe
    has the same with more detail, one file per time you used the mod
    (the last 6 are kept). If you report a problem, send the newest one.
More detailed settings (distances, heights...) are in roadside.ini, each
explained in the file. Edit it only while roadside.exe is closed.
When something is wrong (for example the game was started before the
mod), the line under the mod's name says what to do; the Log tab has it too.
If the mod's files could not be installed, the "Launch game" button says
"Install mod" instead: click it to try again.


LINUX / STEAM DECK (Proton)
---------------------------
1. Start the game once through Steam, then close it (only needed if you
   have never started it on this computer).
2. Unzip the mod's folder where you want to keep it. On a Steam Deck, do
   this in desktop mode.
3. Double-click roadside_linux_launcher. Your desktop may ask whether to
   run it. It finds Steam and the Proton version your game uses, then
   opens the mod's window; if something is missing, it says what.

If double-clicking does nothing or opens something else, the file may have
lost its permission to run when it was unzipped. Right-click it, choose
Properties and allow it to run as a program. Or open a terminal in the
mod's folder and type:

    chmod +x roadside_linux_launcher
    ./roadside_linux_launcher

If it can't show a message on your desktop, it writes the message to
roadside_linux_launcher.log in the mod's folder.

Optional: to put the mod in your app list, with an icon, open a terminal
in the mod's folder and type:

    sh add_or_remove_shortcut_linux.sh

It asks whether to add or remove the shortcut. If you move the folder
later, add the shortcut again.

The mod needs the normal version of Steam: one installed as a Flatpak or
Snap is not supported yet. If you run the game another way (Lutris, plain
Wine), try opening roadside.exe in the same Wine prefix as the game; this
may work but has not been tested.

Start the game as usual, with the mod's Launch game button or from
Steam, keeping the mod open. On Linux the mod's window closes for a few
seconds as the game starts (Proton won't start the game while it is
open) and comes back, minimised, once the game runs. It also closes and comes back
once more after the game closes. Its cameras stay in the game meanwhile.

When you go from the mod to the game and the mod's window overlaps the
game, the mod minimises itself, so that it can't catch clicks meant for
the game. It keeps working; bring it back with Alt+Tab or from the dock.

Do not open roadside.exe with "proton run" yourself: that refreshes the
game's files while the game is running and has crashed it. The launcher
uses the safe way.


CREDITS AND LICENCE
-------------------
Roadside Camera Mod for Forza Horizon 6 by Minnty Labs.
Source code: https://github.com/minntylabs/roadside-camera-mod
(open source, MIT licence: see LICENSE.txt in this folder).

GameCameras.xml is the game's own replay camera file, copied unchanged
so the mod can install while the game is closed; it is not covered by
the mod's licence. The renamed camera names are written by roadside.exe
into a copy of YOUR game's own text file. Forza Horizon is a trademark
of Microsoft; this is an unofficial fan mod, not supported by Playground
Games or Microsoft. Use at your own risk; offline single-player only.
