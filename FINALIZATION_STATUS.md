# Pokéwalker 3DS Edition — integration status

This archive contains the integrated source and artwork for the approved Pages 1–3.

## Integrated
- Page 1: supplied welcome, no-Pokémon instructions, and HeartGold/SoulSilver selection artwork, scaled to native screen dimensions.
- Page 1: two game-selection hitboxes only; the former Touch/Back controls are no longer handled as selectable options. Selection movement and activation use `menu_select.wav`.
- Page 2: supplied green Open Pokéwalker bottom-screen artwork, with the START save hint and a static red selection frame; touch input is limited to the button area. B is ignored on this menu.
- Page 2: supplied green device artwork is used as the complete top-screen background when a Pokémon is present. The no-Pokémon instruction artwork remains visible when no Pokémon is transferred.
- Page 3: the six supplied transparent frame assets and the revised status layout are integrated. Labels and values use the shared 3DS/Citro2D text renderer, with centered sizing and uppercase Pokémon name; the course label reads COURSE.
- Makefile: `.bin` and `.otf` are included as embedded data; the license `.txt` is excluded from binary object generation. The `.otf` conversion rule is present.

## Verification status
- ZIP structure and required PNG/`.t3s` pairs were checked.
- Source-level references for the new textures, Page 1/2 hitboxes, Page 3 COURSE label, and sound hooks were checked.
- A CIA build was **not run**: this environment does not contain devkitARM, `tex3ds`, `makerom`, `bannertool`, or `3dstool`.
- The final CIA and actual New Nintendo 3DS XL behavior therefore remain unverified. Run the `Build Nintendo 3DS CIA` GitHub Actions workflow, then test the resulting CIA on hardware before treating it as release-ready.

## Build
From the repository root, run the GitHub Actions workflow named **Build Nintendo 3DS CIA** using `workflow_dispatch`, or build in a configured devkitPro/devkitARM environment:

```sh
cd 3ds
make clean
make banner
make cia -j$(nproc)
```
