# GTA6RichPresence

Discord Rich Presence for Grand Theft Auto VI story mode on PC, as a ViceHook plugin.

```
Playing Grand Theft Auto VI
Lucia · Little Cuba, Vice City
Psycho · Wanted ★★★☆☆
00:42:17 elapsed
```

The large picture is the GTA VI logo. The small picture is a face for the current criminal profile tier. Hovering over it shows "Lucia: Psycho".

## Features

- Shows the playable character, read from the game (`VI_GET_PLAYER_CHARACTER_HASH`).
- Shows the zone: the nearest of the 1,144 map areas of Leonida, taken from ViceHook's place list. Areas are named as neighbourhood + town, or town + county. Near a border, the card can name the neighbouring area.
- Shows the wanted level (`GET_PLAYER_WANTED_LEVEL`) as stars.
- Shows the criminal profile tier (Professional to Psycho). Until the game's real stat is found, this is an estimate. See [Criminal profile](#criminal-profile).
- Shows elapsed time.
- Large picture: the GTA VI logo, linked from Rockstar Games' website and cropped to a square on the fly by the free image proxy [wsrv.nl](https://wsrv.nl), so Discord does not cut it. It is not copied into this repository.
- Small picture: one face per criminal profile tier (Twemoji, CC BY 4.0, linked from jsDelivr).
- Works under the VODKA launcher, and under larp, VIctory, darner, or any other layer ViceHook supports.

## Requirements

- Grand Theft Auto VI for PC, story mode, run under the VODKA launcher (or another layer ViceHook supports).
- [ViceHook](https://github.com/0x000NULL/vicehook) 0.12.0 or newer.
- The Discord desktop app, running.
- A Discord application that you create yourself (see Installation).

## Installation

Download the zip of the [latest release](https://github.com/Clovis500c/gta6-rich-presence/releases/latest). It holds `GTA6RichPresence.asi`, `GTA6RichPresence.ini`, `rpc_test.exe` and this README.

1. Create a Discord application at https://discord.com/developers/applications and name it `Grand Theft Auto VI`. The card shows this name as "Playing Grand Theft Auto VI". Copy its Application ID. No image upload is needed.
2. Open `GTA6RichPresence.ini` and put the ID in `client_id` under `[discord]`.
3. Copy `GTA6RichPresence.asi` and `GTA6RichPresence.ini` into VODKA's `mods` folder, next to `ViceHook.dll`. That folder is one of:
   - the `mods` folder beside `vodka.exe` (VODKA launcher > Mods > Open folder),
   - `%LOCALAPPDATA%\VODKA\mods`,
   - `%LARP_MODS_DIR%`.
4. Optional check without the game:
   ```
   rpc_test.exe "path\to\GTA6RichPresence.ini"
   ```
   This shows a sample card for 30 seconds. If Discord reports "Invalid Client ID", the ID is wrong.
5. Start the game. A notification "Discord Rich Presence connected" appears.

If Discord is closed, the plugin retries every 15 seconds. The card updates at most every 5 seconds, which is Discord's limit.

## Criminal profile

The criminal profile is the game's own stat shown in the pause menu, from Professional to Psycho. The hash of that stat is not known yet. ViceHook's documentation says the game's stats file has no names.

### Estimate

Until the stat is configured, the plugin shows an estimate and marks it "(estimated)". It is computed from play:

- Shooting, melee fights and earning stars push it up.
- It cools down when you behave.
- Dying lowers it.

The tier names are the game's own, read from its English text tables: Professional, Hardened, Violent, Psycho and Irredeemable (French: Professionnel, Endurci, Violent, Psychopathe, Irrécupérable). They are editable in the `.ini`.

### Finding the criminal profile stat

Discovery mode finds the real stat. When it is on, the plugin watches every stat the game's scripts read (`STAT_ID_GET_INT`, `STAT_ID_GET_FLOAT`, `STAT_ID_GET_BOOL`) and the numbers scripts hand to the UI (`DATABINDING`).

1. Set `discovery = 1` in `[criminal_profile]` of `GTA6RichPresence.ini`.
2. Start the game and open the pause menu's "Jason and Lucia" page.
3. Wait 5 seconds, then press F12. A notification confirms "snapshot #n saved".
4. Repeat as the other lead.
5. Take one more snapshot on a different menu page, for comparison.
6. Snapshots are written to `GTA6RichPresence-discovery.txt`, next to the `.asi`.
7. Open an issue and attach that file. Say which profile each lead shows in the menu.

Once the stat is found, set `stat = 0x...` and `value_0` to `value_4` (one per tier) in `[criminal_profile]`, then set `discovery = 0`.

## Customizing

All texts, placeholders, images and show/hide switches are in `GTA6RichPresence.ini`.

Placeholders: `{character}`, `{zone}`, `{wanted}`, `{stars}`, `{level}`, `{profile}`.

French settings are in `examples/GTA6RichPresence.fr.ini`.

Press Insert in game to reload the settings after a change.

## Troubleshooting

The log is `ViceHook.log`, next to `ViceHook.dll`. Lines from this plugin start with `GTA6RichPresence:`.

| Symptom | Cause |
| --- | --- |
| Notification "put your Discord Application ID in GTA6RichPresence.ini" | `client_id` is empty, or the `.ini` is not next to the `.asi`. |
| Log line `Discord: Discord is not running` | The Discord desktop app is closed, or one of Discord and the game runs as administrator and the other does not. |
| "Invalid Client ID" | The ID was copied wrongly. |
| No pictures | Discord may take a moment to fetch linked images. Or a link changed: Rockstar's site can rename its files. Put another link in `[images]`. |

## Building

Requirements: Visual Studio 2022 or 2026 (C++ x64 workload) and CMake 3.21 or newer.

Use a short build folder path. MSBuild fails when paths go past 260 characters.

```
cmake -S . -B C:\b\gta6rp -A x64
cmake --build C:\b\gta6rp --config Release
C:\b\gta6rp\Release\presence_test.exe
```

GitHub Actions builds and tests every push.

## Project layout

- `src/plugin.cpp`: the game loop. Reads the game every second, samples shots and melee every frame, and talks to Discord.
- `src/presence.h`: card text, zones, `.ini` handling and the profile estimate. It makes no game calls and is tested by `tests/presence_test.cpp`.
- `src/discord_ipc.h`: Discord IPC over the local named pipe. No thread, no blocking read, no Discord DLL.
- `src/discovery.h`: discovery mode.
- `src/zones.h`: generated by `python tools/gen_zones.py` from `data/placelist.h`.
- `SDK/`: the ViceHook 0.13.0 SDK.

## Limits

- Story mode only.
- Tested outside the game only: texts, zones, settings and the Discord connection. It has not yet been run in game.
- Several of the natives it uses are only "corroborated", not verified in game, in ViceHook's native database.
- The criminal profile is an estimate until the real stat is found.
- Near a border between areas, the zone can name the neighbouring area.

## Credits and licences

- ViceHook SDK and place list: MIT, Ethan Aldrich / 0x000NULL.
- Native names: GTA VI NativeDB, CC BY 4.0.
- Twemoji graphics: CC BY 4.0, by Twitter, Inc. and other contributors (https://github.com/jdecked/twemoji).
- GTA VI logo: linked from Rockstar Games' website. It is the trademark and copyright of Take-Two Interactive / Rockstar Games and is not included in this repository.

This project is not affiliated with or endorsed by Rockstar Games or Take-Two Interactive.

See `NOTICE.md` for details.

## License

GNU General Public License v3 or later. Repository: https://github.com/Clovis500c/gta6-rich-presence