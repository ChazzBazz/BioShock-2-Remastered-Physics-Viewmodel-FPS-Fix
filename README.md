# PhysicsAndViewmodelFPSFix - uncapped physics and viewmodel for BioShock 2 Remastered

BioShock 2 Remastered can run at a high frame rate, but some things in it still only move 60 times per second.
PhysicsAndViewmodelFPSFix is an ASI plugin that makes them follow your frame rate:

- **Viewmodel:** your hands, weapons and plasmids, including bob, sway and recoil. The original 2010 game already did this.
- **Physics:** ragdolls and loose objects. This can also be limited if you want to save performance.
- **Characters:** the game sometimes skips an animation update for a frame. The mod makes that happen less often.

Does not replace any game files. Everything is changed in memory while the game runs.

**Code written by Claude, directed/tested by a human**

## Requirements

- BioShock 2 Remastered, now called **BioShock 2: Legacy Edition**, **Steam version**. Tested in English. Other languages
  and regions should work but haven't been tested. The GOG and Epic versions haven't been tested either.
- Not for the original 2010 version of BioShock 2.
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), the **32-bit (x86)** version. The mod was tested
  using it as `dinput8.dll`.

## Install

1. Install Ultimate ASI Loader next to `Bioshock2HD.exe` in `steamapps\common\BioShock 2 Remastered\Build\Final`
2. Put `PhysicsAndViewmodelFPSFix.asi` and `PhysicsAndViewmodelFPSFix.ini` next to `Bioshock2HD.exe`
3. Start the game.

Uninstall: delete `PhysicsAndViewmodelFPSFix.asi` and `PhysicsAndViewmodelFPSFix.ini`, and the ASI Loader if nothing else
uses it.

## Settings

There is one setting, in `PhysicsAndViewmodelFPSFix.ini`. You can change it while the game is running: save the file and it
applies within a few seconds.

| Setting | Default | What it does |
| --- | --- | --- |
| `PhysicsFPS` | 0 | How many times per second ragdolls and loose objects move. 0 = uncapped, follows your frame rate. For a limit, use a number from 60 to 300. 60 is the game's normal value. |

The viewmodel always follows your frame rate. A physics limit can save some performance on slower PCs, but don't expect a big
difference.

## Good to know

- Works at any frame rate. Physics follows your frame rate up to about 300 fps. Above that it updates every second or third
  frame, which is still well above the game's normal 60.
- If a game update changes the code the mod relies on, the affected part does nothing and the game behaves as it does
  without the mod. There is no message when that happens.
- Don't use it together with another mod that changes the physics rate or the viewmodel frame rate.

## Compatibility

Tested together with:

- [WheelMouseHD](https://github.com/ChazzBazz/BioShock-2-Remastered-Plasmid-Weapon-Wheels) 1.0.0
- [Visual Fixes for BioShock 2 Remastered](https://www.nexusmods.com/bioshock2/mods/34) 1.7 and its Extended Fixes 1.1
- [Speargun Physics Fix](https://www.nexusmods.com/bioshock2/mods/80) 1.2
- Luma (HDR) and ReShade

## Building from source

You only need this if you want to build `PhysicsAndViewmodelFPSFix.asi` yourself instead of using the release.

1. Click the green **Code** button on this page, then **Download ZIP**, and unzip it.
2. Install [Visual Studio Community](https://visualstudio.microsoft.com/vs/community/) (free) and tick the
   **Desktop development with C++** workload in the installer.
3. Double-click `build_physicsandviewmodelfpsfix.bat`. It finds Visual Studio and builds the 32-bit
   `PhysicsAndViewmodelFPSFix.asi` in the same folder.

Your build will not have the same SHA-256 as the release file (builds embed small details such as a timestamp),
but it is built from the same source.

## What it does (for anyone who wants to check)

- At start-up it searches the game's code in memory for known byte patterns, instead of using fixed addresses. The viewmodel
  part and the physics part are checked separately. If a part does not match exactly, that part changes nothing.
- **Viewmodel:** the game updates the hands and camera animations in fixed steps of 1/60 second. The mod runs the game's own
  update once per frame instead, with the real length of that frame.
- **Physics:** the game moves physics in fixed steps of 1/60 second. The mod gives each frame one step as long as that frame.
  Below about 50 fps a frame is split into shorter steps, so that physics stays stable.
- Water drag, spin drag, turbulence and wake are applied once per step, so more steps would make them stronger. The mod scales
  them so they stay as strong as they normally are.
- **Characters:** the game only updates a character's pose if it was drawn in the previous frame, and checks that with a very
  tight time comparison that sometimes fails. The mod makes that comparison less strict.
- It does not read your keyboard or mouse.
- It never touches the network or the registry, and the only file it reads is its own ini. It does not write any files.

## Credits

- Code written by Claude, directed/tested by a human
- Thanks to ThirteenAG for Ultimate ASI Loader

## Antivirus

A few heuristic scanners flag the `.asi` on VirusTotal
([scan of the 1.0.0 release](https://www.virustotal.com/gui/file/c7fe1b3284c531519005df44e2d21416e14d68168639622d69392c83b8844a3e)).
This is expected for this kind of plugin: it changes the game's code in memory while it runs, which is also something
malware can do. The full source is in this repository so you can read it or build the file yourself.

SHA-256 of `PhysicsAndViewmodelFPSFix.asi` 1.0.0:

```
c7fe1b3284c531519005df44e2d21416e14d68168639622d69392c83b8844a3e
```

## Licence

MIT, see `LICENSE`.

BioShock is a trademark of its owners. This project is not affiliated with or endorsed by them, and contains no game
files or game code.
