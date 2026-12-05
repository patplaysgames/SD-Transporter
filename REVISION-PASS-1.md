# Pokéwalker fork revisions — pass 1

This pass applies a limited, source-level UI/audio update to the uploaded fork.

## Applied
- Top-screen application title is now `3DS Pokéwalker` and centered.
- The Pokéwalker shell is centered on the 400×240 top screen; the companion sprite was repositioned with it.
- The top-screen walker summary no longer displays trainer name or trainer ID.
- The walker selection heading is now `Select your Pokéwalker companion!`.
- `.walker` is removed from displayed filenames only; actual filenames and save paths are unchanged.
- The home-screen heading is `Pokéwalker Menu` and its first/third entries are `Navigate Pokéwalker` and `Extras`.
- The home-screen button hint now uses the requested dash-separated wording and is centered.
- Embedded BGM channel mix was increased from 0.18 to 0.30 per channel.
- The no-companion state now displays a transfer reminder on the top screen.

## Not yet implemented in this pass
- HGSS Pokéwalker-style background artwork and welcome screen.
- Route-specific top-screen backgrounds and route-name lookup.
- Replacing the current Extras controls with Special Event/Courses and Expanded Items entries. Existing course-unlock and expanded-item logic is preserved, but its navigation still needs a dedicated UI pass.
- A larger boxed Pokémon sprite on the menu screen.
- A device-side build and CIA validation.

## Build note
The source archive was edited, but this environment does not have the devkitARM/libctru toolchain installed, so a 3DS compile or CIA launch test could not be performed here. Build it with the repository's existing GitHub Actions workflow before installing it on hardware.
