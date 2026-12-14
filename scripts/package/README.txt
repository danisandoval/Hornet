{port} {version} (build {commit})
==============================

{port} is a native Windows port of the Sega Saturn game Daytona USA. It contains no game data: it reads everything from your own
disc image while it runs, and never copies or unpacks it.

What you need
- Windows 10 or 11, 64-bit, with a Direct3D 12 graphics driver.
- Your own disc image of the game as a .chd file.

First start
1. Unzip this folder anywhere you can write to.
2. Tell the port where the disc image is, one of:
   - put the .chd file in this folder (beside hornet.exe), or
   - open hornet.ini and set its full path under [game], for example
       disc = D:\Saturn\Game.chd
     (quotes around the path are fine; a relative path is read from this folder).
3. Double-click hornet.exe. If no image is found, a message lists every place it looked. (Play.bat starts it too,
   with a console that shows what it is doing.)

Keys
- Arrows: move. Enter: Start.
- Z X C: A B C.   A S D: X Y Z.   Q W: L R.
- A gamepad works too. For analog steering with its left stick, set STEERING to ANALOG in the settings menu
  (F1 or the pad's Back / View button); it applies from the next race.
- Esc quits.
- It starts full screen with the game logic at 60. The settings menu's SCREEN row switches to a window, and its
  GAME LOGIC row back to the original rate.

Where things live (all in this folder)
- hornet.ini   your settings. Edit while the game is closed; it is made again with its defaults if you delete it.
- hornet.sav   your saves, written each time the game saves. Delete the file to start over.
- local\logs\   a crash report, if the program ever crashes.

Updates
At a start, {port} asks GitHub whether there is a newer release. If there is, it asks you once whether to update.
Yes downloads it from this project's GitHub releases, checks it, puts it in place of hornet.exe (with this README,
LICENSE and the notices) and starts again; hornet.ini, hornet.sav and Play.bat are kept. Not now asks no more
about that release. To turn the check off, set check_updates = false under [game] in hornet.ini, or use the UPDATE
CHECK row of the settings menu.

Options for one run go after Play.bat, for example:  Play.bat --scale 4
  --disc <file.chd>   another disc image      --scale N    window size
  --save <file>       another save file       --fields N   stop after N fields (60 a second)

Licence
{port} is free software under the GNU General Public License version 3 (LICENSE in this folder).
THIRD_PARTY_NOTICES.txt names the libraries built into hornet.exe (SDL, libchdr and the decoders it brings) and
gives their licences.
