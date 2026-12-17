# Third-party material

GTA6RichPresence is licensed under the GNU GPL v3 or later (`LICENSE`). It includes or links to the following
material, under its own licence.

## Included

- `SDK/`: the SDK folder of the ViceHook 0.13.0 release, by Ethan Aldrich (0x000NULL), MIT
  (`SDK/LICENSE-vicehook`, https://github.com/0x000NULL/vicehook).
- `SDK/inc/natives.h`: adapted by ViceHook from the GTA VI NativeDB of ScriptHook VI (`github.com/modpapi/scripthook-vi`,
  no longer online), licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (`SDK/LICENSE-nativedb`).
  The licence grants nothing over GTA VI or other Rockstar Games / Take-Two material.
- `data/placelist.h`: ViceHook's list of the map's areas (`menu/placelist.h`), MIT (`data/LICENSE-vicehook`).
  `src/zones.h` is generated from it by `tools/gen_zones.py`.
- Native ids and stat scopes from ViceHook's documentation (`docs/research/player-model.md`, `menu/menu.cpp`), MIT.

## Linked, not included

The plugin's default settings point Discord to these images:

- The Grand Theft Auto VI logo, on Rockstar Games' website. It is not in this repository. Grand Theft Auto and the
  GTA VI logo are trademarks and copyright of Take-Two Interactive Software, Inc. / Rockstar Games.
- The criminal profile faces in `assets/profile`, exported from Grand Theft Auto VI's HUD. They are the copyright of
  Take-Two Interactive Software, Inc. / Rockstar Games. They are not covered by this project's GPL licence, and are
  here only so Discord can show them.

This project is not affiliated with or endorsed by Rockstar Games or Take-Two Interactive.
