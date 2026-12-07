# Pokéwalker UI revision pass

This source revision integrates the supplied visual assets and applies the requested HGSS-style presentation to the 3DS interface.

## Included changes

- Added the welcome-box artwork to the top-screen welcome state with a slow vertical bob; the bottom welcome state uses the supplied companion-selection title.
- Added top- and bottom-screen menu-title atlases and applied the matching Pokéwalker Menu, Extras, Event Courses, and Dowsing Rewards titles.
- Added the supplied option-box artwork to the primary selectable lists and menu rows, with a pulsing thick red selection border.
- Generated runtime glyph atlases from the supplied HGSS OTF font. The normal atlas uses dark lettering; the option-label atlas uses white lettering with a black outline. The font license is retained in `3ds/data/hgss-font-license.txt`.
- Added the supplied Pokémon sprite frame and nameplate to the companion presentation. Stroll Steps, Watts, and Today now use semi-transparent framed panels; the pedometer bar was replaced by the current route name.
- Expanded route-background matching and enabled the same companion/status top-screen presentation in Extras.
- Removed Phone Sync from the Extras list. Special Event/Courses now opens the activation screen directly, which uses the supplied Activate/Cancel button artwork.
- Reworked Expanded Items text and status alignment.
- Reworked the leave-without-saving prompt: no Adventure Journal heading, HGSS body text, and option-box-backed A – Discard / B – Keep controls. Saving progress uses the HGSS font.
- Added the supplied menu-selection WAV as embedded PCM playback on the menu-select input path.
- Replaced generic bottom-screen hints with the Touch/Back artwork on ordinary screens. Screens with dedicated action artwork/dialog choices retain those controls; the classic Pokéwalker shell view is left untouched.

## Build

Build from the `3ds` directory in a devkitPro/devkitARM environment:

```sh
make clean
make cia -j$(nproc)
```

The supplied `.t3s` files are compiled by the normal devkitPro Makefile into `.t3x` RomFS textures. This environment does not have devkitARM or `tex3ds`, so a CIA build and on-console visual test could not be performed here. Please run the GitHub Actions CIA workflow or build locally, then test the screens on the New 3DS XL and adjust any final spacing based on the actual display.
