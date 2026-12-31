# Iron Meridian

A campaign game in the spirit of two 90s classics: the vertical shoot 'em up *Tyrian* and the
strategy and turn-based tactics of *Jagged Alliance 2*. All code, art, music and names are original.

You land on the island of Meridia with a gunship and some cash. Hire soldiers, take sectors, earn
income, train militia, survive counter-attacks and air raids, and capture the Citadel in the east.

## Starting the game

- **macOS 15 or later (Apple silicon and Intel):** unzip and open `Iron Meridian.app`. The app is not
  notarized by Apple, so the first time you may need System Settings > Privacy & Security > Open Anyway.
- **Windows 10 or 11 (64-bit):** unzip and run `IronMeridian.exe`. SmartScreen may ask first, because
  the program is not signed.
- **Linux (x86_64 or arm64, glibc 2.27+):** unpack and run `./iron-meridian`. It uses X11 (or XWayland)
  and ALSA, which desktop distributions normally include.

F11 toggles full screen and M toggles music everywhere. The campaign saves itself after each battle.

## How a turn of the war goes

1. **Strategy map.** Click the sector with your squad, then a flashing neighbour, then *Attack*.
2. **Air assault (optional).** Fly the gunship through the defences and beat the boss. Winning removes a
   third of the garrison and pays salvage. Losing wounds the squad. You can also attack on foot.
3. **Ground battle.** Turn based, with action points, cover, line of sight, aimed shots, burst fire,
   grenades, first aid, interrupts and destructible scenery.
4. **Between battles.** Upgrade the gunship in the hangar, equip soldiers in the armory, rest, train militia.

| In the air | |
|---|---|
| Arrows / WASD, or hold the mouse button | fly (the mouse also fires) |
| Space | fire |
| B, Ctrl or right click | bomb |
| Shift | fly slowly |
| P or Esc | pause |

| On the ground | |
|---|---|
| Click ground / enemy / soldier | move / shoot / select |
| Mouse wheel or 1-4 | aim longer for more AP |
| Z, F, C, R | body part, burst, crouch, reload |
| G, H | grenade, first aid |
| Tab or Space | next soldier |
| E or Enter | end turn |
| Arrows or screen edges | look around |

## Building

The whole game is written in [Blood](https://blood-lang.org) under `src/`. `plat/` holds one small native file per
system for the window, input and sound.

    blood test          # rules, AI, save files, map generation, sound
    ./build.sh          # all versions into dist/, from a Mac
    blood build -o iron # windowless build used for automated playtests

Playtest builds read `IRON_BOT=1..3` (plays easy, normal or hard by itself; 11..13 skips drawing),
`IRON_SEED`, `IRON_FRAMES`, `IRON_SHOTS` and `IRON_OUT`; see `plat/headless.c`.
