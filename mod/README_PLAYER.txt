ROADSIDE CAMERA MOD for Forza Horizon 6
by Minnty Labs.

DO NOT USE THIS MOD WHILE PLAYING ONLINE

The mod edits the game's memory so could be flagged as a cheat. I tend to use it in Solo mode and it seems OK but if you're paranoid you might want to go offline completely.


REQUIREMENTS:

Windows or Linux. This mod is designed for the Steam version of the game and hasn't been tested with any other version so may not work. On Linux, it doesn't work with the Flatpak or Snap versions of Steam.


DESCRIPTION:

This mod lets you watch Forza Horizon 6 replays from the roadside, making the game look more like TV coverage. I don't know why the developers never included this as it improves the replays massively (imo).

You can have a mix of roadside and game cameras, or just use roadside ones. You can customise the shots and their frequency, or just use the defaults.

When you're watching a replay with the mod active, you'll notice the camera categories you can select are different. These new categories can be customised in the mod, or you can just choose one of the defaults. By default the first six slots in the replay camera menu are replaced with ones from the mod. The names describe what you'll get.


INSTALLATION.

No installation is needed. Just unzip the mod's zip file and run roadside.exe (on Windows), or roadside_linux_launcher (on Linux), from the unzipped folder. Then launch the game with the mod window still open. The mod must be open before game starts or it won't work.

You must make sure telemetry is turned on in the game. The mod won't work without it. Go to Settings > HUD and Gameplay and turn Data Out on, with IP 127.0.0.1 and port 5300. (A future version of the mod may allow a different port to be specified if that's something people want).

When you open the mod window, it replaces certain camera files in the game folder. When you close the mod window, it deletes those files. If you want the game back to normal, close the mod window, and restart the game.


SETTINGS

The window has four tabs:

Replay camera slots: these determine what camera types show up in the camera menu in game. You can create new camera types on the next tab, and select them here.

Customize Cameras: Customise the six built-in camera types and your own. In the built-in ones you can only change the game cameras (see below). Click Copy (or New) to make your own, then choose how often it uses each built-in shot type. You can also make it use your own custom shot types (created in the next tab). Changes work straight away, even during a replay. If you want a camera type to include some shots using the game cameras, set a frequency in the 'Include game cameras' dropdown. The percentage is how many of the shots use game cameras: 25% is about 1 shot in 4. 'Game camera shot length' sets how long each of those shots lasts, from 3-5 seconds up to 12-20 seconds, so longer shots also show the game cameras for more of the time. A game camera that moves may cut away sooner, when its movement ends.

Custom Shots: design your own shot types. This is all self-explanatory. You adjust all the settings how you like. Change distance from the car's line, height, how long the shot lasts, whether it zooms, whether there's a handheld effect, etc. You can then select how frequently these shots get used, in the Customise Cameras tab (they will appear in the list of shots for a selected camera type).

Log: what the mod is doing. The AI put this in. I didn't ask it to. Probably useless.


IF THE MOD CRASHED (or the PC shut down while it was open)

The modded files may still be in the game. Easiest fix: open roadside.exe
and close it again. Or delete them by hand, in the game folder (the one
with forzahorizon6.exe in it):
  
Delete the file mediapc\Camera\CarRelativeCams.xml. If a file called CarRelativeCams.xml.before-roadside is there, rename it to CarRelativeCams.xml (it must be from another mod).

In mediapc\Stripped\StringTables there's a folder for each language. In each one, delete InGame.str  and InGame.str.roadside. If a file InGame.str.before-roadside is there (another mod's text file), rename that one to InGame.str.

Nothing else is changed in the game folder. With these files deleted the game will go back to using its own internal copies.


CREDITS AND LICENCE
-------------------
Roadside Camera Mod for Forza Horizon 6 by Minnty Labs.

Source code: https://github.com/minntylabs/roadside-camera-mod
(open source, MIT licence: see LICENSE.txt in this folder).

GameCameras.xml is the game's own replay camera file, copied unchanged
so the mod can install while the game is closed; it is not covered by
the mod's licence. Forza Horizon is a trademark
of Microsoft; this is an unofficial fan mod, not supported by Playground
Games or Microsoft. Use at your own risk; offline single-player only.
