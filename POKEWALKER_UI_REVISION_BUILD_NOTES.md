# Pokéwalker 3DS UI revision – build candidate

Applied in this source package:
- Startup now begins the walker scan immediately instead of showing the welcome prompt.
- Walker discovery/selection remains the real interactive file-list flow.
- Pokémon sprite and grass platform are enlarged; sprite placement is lowered to overlap the platform surface so the feet visually meet the grass.
- The selected route label was removed from the bottom edge of the top status screen and moved into the top-screen title area.
- Walker selection rows use larger text and white selection panels.
- Special/Event Courses heading is centered; its instructions are placed on a white panel; the displayed walker path/name is hidden.
- Phone-target heading is changed from “Return destination” to “SELECT POKÉWALKER COMPANION”, centered and underlined.
- Menu tiles use white backgrounds.
- Selection/footer hints are centered with a slight leftward bias to keep “B - Back” from sitting too close to the right edge.

Important:
- This is a source revision package, not a compiled CIA.
- A local devkitARM/3DS toolchain is not available in this environment, so no CIA compilation or runtime test has been performed here.
- Use the included `.github/workflows/build-3ds-banner.yml` workflow in GitHub Actions to compile. Check the full build log; a successful artifact upload is not a substitute for testing on the 3DS.
- Existing game data, save, synchronization, and audio code were not intentionally modified by these UI edits.
