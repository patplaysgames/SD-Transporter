/* 3DS interface. GPL-3.0-or-later. Game sprites are read from the user's
 * EEPROM at runtime. See CREDITS.md for the Pokéwalker shell artwork. */
#include "ui.h"
#include "../../shared/companion_language.h"
#include "species.h"
#include "pokemon_ds_font_glyphs.h"

static int language = 0;

const char *uiLocal(const char *text) {
    return companionText(language, text);
}
#include "../../shared/walker_shell.h"
#include <math.h>
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <citro2d.h>
static C3D_RenderTarget *targets[2];
static C2D_SpriteSheet topBackground, bottomBackground, selectionFrame;
static C2D_SpriteSheet welcomeMessage, noPokemonMessage, grassPlatform, pokemonFont;
static C2D_SpriteSheet pwWelcomeTop, pwNoPokemonTop, pwNoPokemonBottom, pwHomeTop;
static C2D_SpriteSheet pwVersionSelect, pwMenuBottom, pwSavingBottom;
static C2D_SpriteSheet pwSpriteFrame, pwUiFrames;
static C2D_SpriteSheet pwFrameWide, pwFrameSmallLeft, pwFrameSmallRight, pwFrameLong;
static C2D_SpriteSheet pwStatusPortrait, pwStatusName, pwStatusSteps, pwStatusWatts, pwStatusToday, pwStatusCourse;
static C2D_SpriteSheet gen4Sheet, routeBackground;
static int gen4SheetIndex = -1;
static char routeBackgroundName[64];
static C2D_TextBuf textbuf, measurebuf;
static C2D_SpriteSheet walkerShell;
static const uint8_t walkerShellTexture[] __attribute__((aligned(4))) = {
#embed "../../shared/walker-shell-3ds.t3x"
};
#define RGB(r, g, b) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | 0xff000000u)
#define RGBA(r, g, b, a) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))
static const uint32_t INK = RGB(35, 48, 39),
                      MUTED = RGB(91, 112, 96),
                      TEAL = RGB(47, 132, 82),
                      GOLD = RGB(219, 151, 48),
                      PANEL = RGB(246, 248, 235),
                      RED = RGB(190, 67, 76),
                      LCD = RGB(165, 165, 155);
static void rect(float x, float y, float w, float h, uint32_t c) {
    C2D_DrawRectSolid(x, y, 0, w, h, c);
}
static uint32_t shellColor(uint32_t rgb) {
    return RGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
}
static void drawShell(const WalkerShellLayout *layout, uint32_t lcdColor) {
    float scale = (float)layout->size / WALKER_SHELL_3DS_SIZE;
    C2D_DrawImageAt(C2D_SpriteSheetGetImage(walkerShell, 0),
                    layout->x, layout->y, 0, NULL, scale, scale);
    for (int row = 0; row < layout->lcdHeight; row++) {
        int inset = walkerShellLcdInset(layout, row);
        rect(layout->lcdX + inset, layout->lcdY + row,
             layout->lcdWidth - 2 * inset, 1, lcdColor);
    }
}
static void classicShell(const UIState *s) {
    WalkerShellLayout layout = walkerShellLayout(320, 240);
    const uint32_t *palette = walkerShellPalette(s->classicContrast);
    uint32_t shades[4];
    for (int shade = 0; shade < 4; shade++)
        shades[shade] = shellColor(palette[shade]);
    drawShell(&layout, shades[0]);

    for (int y = 0; y < 64; y++) {
        int top = (y * layout.pixelsHeight + 32) / 64;
        int bottom = ((y + 1) * layout.pixelsHeight + 32) / 64;
        const uint8_t *row = s->classicPixels + y * 96;
        for (int x = 0; x < 96;) {
            int start = x;
            uint8_t shade = row[x++];
            while (x < 96 && row[x] == shade)
                x++;
            if (shade) {
                int left = (start * layout.pixelsWidth + 48) / 96;
                int right = (x * layout.pixelsWidth + 48) / 96;
                rect(layout.pixelsX + left, layout.pixelsY + top,
                     right - left, bottom - top, shades[shade]);
            }
        }
    }
}
static void circle(float x, float y, float radius, uint32_t c) {
    C2D_DrawCircleSolid(x, y, 0, radius, c);
}
static void triangle(float x, float y, float w, float h, uint32_t c) {
    C2D_DrawTriangle(x, y, c, x - w / 2, y + h, c, x + w / 2, y + h, c, 0);
}
/* Bottom-screen text has a readable minimum size. Measure and wrap/clip
 * content instead of shrinking whole sentences into a few pixels. */
static int bottomText;
static unsigned utf8Codepoint(const char *s, unsigned *bytes) {
    const unsigned char *p = (const unsigned char *)s;
    if (p[0] < 0x80) { *bytes = 1; return p[0]; }
    if ((p[0] & 0xe0) == 0xc0 && p[1]) { *bytes = 2; return ((p[0] & 0x1f) << 6) | (p[1] & 0x3f); }
    if ((p[0] & 0xf0) == 0xe0 && p[1] && p[2]) { *bytes = 3; return ((p[0] & 0x0f) << 12) | ((p[1] & 0x3f) << 6) | (p[2] & 0x3f); }
    if ((p[0] & 0xf8) == 0xf0 && p[1] && p[2] && p[3]) { *bytes = 4; return ((p[0] & 7) << 18) | ((p[1] & 0x3f) << 12) | ((p[2] & 0x3f) << 6) | (p[3] & 0x3f); }
    *bytes = 1; return '?';
}
static const PokemonGlyph *fontGlyph(unsigned cp) {
    for (unsigned i = 0; i < POKEMON_GLYPH_COUNT; i++)
        if (pokemonGlyphs[i].codepoint == cp) return &pokemonGlyphs[i];
    return NULL;
}
static int supportsBitmapFont(const char *str) {
    while (*str) {
        unsigned bytes = 1, cp = utf8Codepoint(str, &bytes);
        if (!fontGlyph(cp)) return 0;
        str += bytes;
    }
    return 1;
}
static float textWidth(const char *str, float scale) {
    if (!supportsBitmapFont(str)) {
        C2D_Text text;
        float width = 0;
        C2D_TextBufClear(measurebuf);
        C2D_TextParse(&text, measurebuf, str);
        C2D_TextGetDimensions(&text, scale, scale, &width, 0);
        return width;
    }
    float width = 0;
    while (*str) {
        unsigned bytes = 1, cp = utf8Codepoint(str, &bytes);
        const PokemonGlyph *g = fontGlyph(cp);
        if (g) width += g->advance * scale;
        str += bytes;
    }
    return width;
}
static unsigned previousGlyph(const char *str, unsigned length) {
    if (!length) return 0;
    length--;
    while (length && ((unsigned char)str[length] & 0xc0) == 0x80) length--;
    return length;
}
static void label(float x, float y, float scale, uint32_t c, const char *str, float maxwidth) {
    char fitted[512];
    float minimum = bottomText ? .66f : .62f;
    if (scale < minimum) scale = minimum;
    snprintf(fitted, sizeof(fitted), "%s", str ? str : "");
    unsigned length = (unsigned)strlen(fitted);
    if (textWidth(fitted, scale) > maxwidth) {
        do {
            length = previousGlyph(fitted, length);
            memcpy(fitted + length, "...", 4);
        } while (length && textWidth(fitted, scale) > maxwidth);
    }
    if (!supportsBitmapFont(fitted)) {
        C2D_Text fallback;
        C2D_TextParse(&fallback, textbuf, fitted);
        C2D_TextOptimize(&fallback);
        C2D_DrawText(&fallback, C2D_WithColor, x, y, 0, scale, scale, c);
        return;
    }
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, c, 1.0f);
    const char *q = fitted;
    while (*q) {
        unsigned bytes = 1, cp = utf8Codepoint(q, &bytes);
        const PokemonGlyph *g = fontGlyph(cp);
        if (g && pokemonFont) {
            if (cp != ' ')
                C2D_DrawImageAt(C2D_SpriteSheetGetImage(pokemonFont, g->image), x, y, 0, &tint, scale, scale);
            x += g->advance * scale;
        }
        q += bytes;
    }
}
static void centeredLabel(float centerX, float y, float scale, uint32_t color,
                          const char *text, float maxwidth) {
    float width = textWidth(text ? text : "", scale);
    if (width > maxwidth) width = maxwidth;
    label(centerX - width / 2.0f, y, scale, color, text, maxwidth);
}
/* Native 3DS shared-font renderer for the Pokéwalker status panels.
 * C2D_TextParse with a NULL font uses the system shared font. A tiny second
 * pass creates a restrained bold appearance without adding a font asset. */
static void statusSystemText(const char *value, float centerX, float y,
                             float maxWidth, float maxHeight, float preferredScale,
                             uint32_t color) {
    C2D_Text text;
    float width = 0.0f, height = 0.0f;
    if (!value || !value[0] || !textbuf) return;
    C2D_TextBufClear(textbuf);
    C2D_TextParse(&text, textbuf, value); /* NULL font = shared 3DS system font */
    C2D_TextGetDimensions(&text, 1.0f, 1.0f, &width, &height);
    if (width <= 0.0f || height <= 0.0f) return;
    float scale = preferredScale;
    if (width * scale > maxWidth) scale = maxWidth / width;
    if (height * scale > maxHeight) scale = maxHeight / height;
    if (scale <= 0.0f) return;
    float drawWidth = width * scale;
    float x = centerX - drawWidth * 0.5f;
    C2D_TextOptimize(&text);
    C2D_DrawText(&text, C2D_WithColor, x, y, 0.0f, scale, scale, color);
    /* Citro2D has no font-weight flag; a sub-pixel offset gives a subtle bold. */
    C2D_DrawText(&text, C2D_WithColor, x + 0.45f, y, 0.0f, scale, scale, color);
}
static void paragraph(float x, float y, float scale, uint32_t color, const char *text, float width,
                      unsigned lines, float spacing) {
    char line[512];
    if (bottomText && scale < .66f)
        scale = .66f;
    while (*text == ' ')
        text++;
    for (unsigned row = 0; row < lines && *text; row++) {
        unsigned count = 0, lastSpace = 0;
        while (text[count] && text[count] != '\n' && count < sizeof(line) - 5) {
            unsigned next = count + 1;
            while (text[next] && ((unsigned char)text[next] & 0xc0) == 0x80)
                next++;
            memcpy(line, text, next);
            line[next] = 0;
            if (textWidth(line, scale) > width)
                break;
            if (text[count] == ' ')
                lastSpace = count;
            count = next;
        }
        if (text[count] && text[count] != '\n' && lastSpace)
            count = lastSpace;
        if (!count)
            count = 1;
        memcpy(line, text, count);
        line[count] = 0;
        const char *remaining = text + count;
        while (*remaining == ' ' || *remaining == '\n')
            remaining++;
        if (row + 1 == lines && *remaining) {
            unsigned n = count;
            do {
                n = previousGlyph(line, n);
                memcpy(line + n, "...", 4);
            } while (n && textWidth(line, scale) > width);
        }
        label(x, y + row * spacing, scale, color, line, width);
        text = remaining;
    }
}
static void fmt(float x, float y, float scale, uint32_t c, float width, const char *f, ...) {
    char text[200];
    va_list a;
    va_start(a, f);
    vsnprintf(text, sizeof(text), f, a);
    va_end(a);
    label(x, y, scale, c, text, width);
}
static void roundbox(float x, float y, float w, float h, float r, uint32_t c) {
    rect(x + r, y, w - r * 2, h, c);
    rect(x, y + r, w, h - r * 2, c);
    circle(x + r, y + r, r, c);
    circle(x + w - r, y + r, r, c);
    circle(x + r, y + h - r, r, c);
    circle(x + w - r, y + h - r, r, c);
}
static void bar(float x, float y, float w, float h, float f, uint32_t color) {
    if (f < 0)
        f = 0;
    if (f > 1)
        f = 1;
    roundbox(x, y, w, h, h / 2, RGB(183, 222, 240));
    if (f * w > h)
        roundbox(x, y, f * w, h, h / 2, color);
    else if (f > 0)
        rect(x, y, f * w, h, color);
}
static void background(int width, unsigned frame) {
    C2D_SpriteSheet sheet = width == 400 ? topBackground : bottomBackground;
    if (sheet)
        C2D_DrawImageAt(C2D_SpriteSheetGetImage(sheet, 0), 0, 0, 0, NULL, 1.0f, 1.0f);
    else {
        for (int y = 0; y < 240; y += 4) rect(0, y, width, 4, RGB(44, 178, 104));
    }
    (void)frame;
}
static void raster(const uint8_t *ee, unsigned off, int width, int height, float x, float y,
                   float scale) {
    if (!ee || off + (unsigned)width * height / 4 > WALKER_FILE_SIZE)
        return;
    const uint32_t colors[4] = {LCD, RGB(153, 180, 132), RGB(92, 126, 91), RGB(43, 69, 57)};
    int flip=width==32 && height==24 && off>=0x91be && off<0x933e && !(ee[WALKER_ROUTE+14]&1);
    for (int py = 0; py < height; py++)
        for (int px = 0; px < width; px++) {
            unsigned pos = off + ((py / 8) * width + px) * 2;
            unsigned bit = py & 7;
            unsigned c = ((ee[pos] >> bit) & 1) * 2 + ((ee[pos + 1] >> bit) & 1);
            if (c)
                rect(x + (flip?width-1-px:px) * scale, y + py * scale, scale, scale, colors[c]);
        }
}
static C2D_Image pokemonImage(unsigned dex) {
    C2D_Image none = {0};
    if (!dex || dex > 493) return none;
    int sheetIndex = (int)((dex - 1) / 64);
    if (sheetIndex != gen4SheetIndex) {
        if (gen4Sheet) C2D_SpriteSheetFree(gen4Sheet);
        char path[64];
        snprintf(path, sizeof(path), "romfs:/gfx/gen4_%02d.t3x", sheetIndex);
        gen4Sheet = C2D_SpriteSheetLoad(path);
        gen4SheetIndex = gen4Sheet ? sheetIndex : -1;
    }
    if (!gen4Sheet) return none;
    return C2D_SpriteSheetGetImage(gen4Sheet, (dex - 1) % 64);
}
static void pokemonCard(const UIState *s, float x, float y, float w, float h) {
    /* Transparent presentation: no white panel or dark outline behind Pokémon. */
    if (s->info.hasPokemon) {
        C2D_Image sprite = pokemonImage(s->info.species);
        float spriteScale = 1.18f, platformScale = 1.10f;
        float platformW = 150.0f * platformScale;
        float platformH = 50.0f * platformScale;
        float platformX = x + (w - platformW) / 2.0f;
        float platformY = y + h - platformH - 22.0f;
        if (grassPlatform)
            C2D_DrawImageAt(C2D_SpriteSheetGetImage(grassPlatform, 0),
                            platformX, platformY, 0, NULL, platformScale, platformScale);
        if (sprite.tex) {
            float spriteW = 96.0f * spriteScale;
            float spriteX = x + (w - spriteW) / 2.0f;
            /* Lower the sprite into the platform so its feet visibly rest on the grass. */
            float spriteY = platformY - 77.0f * spriteScale;
            C2D_DrawImageAt(sprite, spriteX, spriteY, 0, NULL, spriteScale, spriteScale);
        }
        centeredLabel(x + w / 2.0f, y + h - 23, .70f, INK,
                      speciesName(s->info.species), w - 8);
    } else {
        centeredLabel(x + w / 2.0f, y + h / 2.0f - 8, .65f, INK,
                      "No Pokémon transferred", w - 12);
    }
}
static void device(const UIState *s) {
    pokemonCard(s, 24, 48, 166, 160);
}
static void frameImage(C2D_SpriteSheet sheet, float x, float y, float w, float h,
                       float sourceW, float sourceH) {
    if (sheet) C2D_DrawImageAt(C2D_SpriteSheetGetImage(sheet, 0), x, y, 0, NULL,
                               w / sourceW, h / sourceH);
}
static void infoTop(const UIState *s) {
    /* HGSS-inspired status arrangement using the user's individual cream frames.
       Coordinates are authored for the native 400x240 top display. */
    frameImage(pwStatusPortrait, 5, 49, 126, 116, 256, 256);
    if (s->info.hasPokemon) {
        C2D_Image sprite = pokemonImage(s->info.species);
        if (sprite.tex) {
            /* A slightly larger sprite, centered and kept inside the portrait frame. */
            float scale = 0.90f;
            float sw = 96.0f * scale;
            C2D_DrawImageAt(sprite, 20 + (96.0f - sw) / 2.0f, 66, 0, NULL, scale, scale);
        }
    }

    frameImage(pwStatusSteps, 164, 7, 231, 59, 512, 144);
    statusSystemText("STROLL STEPS", 279.5f, 14, 196, 20, 0.57f, INK);
    char steps[32];
    snprintf(steps, sizeof(steps), "%lu", (unsigned long)(s->info.strollSteps + s->pending));
    statusSystemText(steps, 279.5f, 35, 185, 25, 0.78f, INK);

    frameImage(pwStatusWatts, 164, 72, 106, 53, 256, 144);
    statusSystemText("WATTS", 217.0f, 78, 83, 17, 0.48f, INK);
    char watts[24];
    snprintf(watts, sizeof(watts), "%u", s->info.watts);
    statusSystemText(watts, 217.0f, 96, 82, 21, 0.66f, INK);

    frameImage(pwStatusToday, 278, 72, 117, 53, 256, 144);
    statusSystemText("TODAY", 336.5f, 78, 92, 17, 0.48f, INK);
    char today[24];
    snprintf(today, sizeof(today), "%lu", (unsigned long)(s->info.todaySteps + s->pending));
    statusSystemText(today, 336.5f, 96, 92, 21, 0.66f, INK);

    frameImage(pwStatusName, 5, 176, 145, 55, 320, 128);
    char pokemonName[96];
    snprintf(pokemonName, sizeof(pokemonName), "%s",
             s->info.hasPokemon ? speciesName(s->info.species) : "NO POKEMON");
    for (char *q = pokemonName; *q; ++q) *q = (char)toupper((unsigned char)*q);
    statusSystemText(pokemonName, 77.5f, 194, 116, 22, 0.56f, INK);

    frameImage(pwStatusCourse, 164, 176, 231, 55, 512, 160);
    statusSystemText("COURSE", 279.5f, 181, 190, 17, 0.48f, INK);
    statusSystemText(s->info.route[0] ? s->info.route : "UNKNOWN",
                     279.5f, 199, 190, 22, 0.54f, INK);
}

/* Transient notices do not share storage with game prompts or result titles. */
void uiNotify(UIState *s, const char *text, uint64_t now) {
    snprintf(s->toast, sizeof(s->toast), "%s", text);
    s->toastScreen = s->screen;
    s->toastUntil = now + 5000;
}
void uiUpdateClock(UIState *s, uint64_t now) {
    s->clockMs = now;
    if (now >= s->toastUntil || s->screen != s->toastScreen) {
        s->toast[0] = 0;
        s->toastUntil = 0;
    }
}
static void status(const UIState *s) {
    const char *text = (s->screen == UI_SETTINGS || s->screen == UI_PACK) ? s->toast : s->message;
    if (!text[0])
        return;
    roundbox(12, 182, 296, 37, 6, RGB(28, 66, 67));
    paragraph(21, 183, .55f, INK, text, 278, 2, 17);
}
int uiInit(void) {
    gfxInitDefault();
    /* Use libctru Wide Mode: C2D_CreateScreenTarget now creates an 800x240 top target. */
    gfxSetWide(true);
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))
        return 0;
    if (!C2D_Init(12000))
        return 0;
    C2D_Prepare();
    walkerShell = C2D_SpriteSheetLoadFromMem(walkerShellTexture, sizeof(walkerShellTexture));
    topBackground = C2D_SpriteSheetLoad("romfs:/gfx/bg_top.t3x");
    bottomBackground = C2D_SpriteSheetLoad("romfs:/gfx/bg_bottom.t3x");
    selectionFrame = C2D_SpriteSheetLoad("romfs:/gfx/menu_selection.t3x");
    welcomeMessage = C2D_SpriteSheetLoad("romfs:/gfx/welcome_message.t3x");
    noPokemonMessage = C2D_SpriteSheetLoad("romfs:/gfx/no_pokemon_message.t3x");
    grassPlatform = C2D_SpriteSheetLoad("romfs:/gfx/grass_platform.t3x");
    pokemonFont = C2D_SpriteSheetLoad("romfs:/gfx/pokemon_ds_font.t3x");
    pwWelcomeTop = C2D_SpriteSheetLoad("romfs:/gfx/pw_welcome_top.t3x");
    pwHomeTop = C2D_SpriteSheetLoad("romfs:/gfx/pw_home_top.t3x");
    pwNoPokemonTop = C2D_SpriteSheetLoad("romfs:/gfx/pw_no_pokemon_top.t3x");
    pwNoPokemonBottom = C2D_SpriteSheetLoad("romfs:/gfx/pw_no_pokemon_bottom.t3x");
    pwVersionSelect = C2D_SpriteSheetLoad("romfs:/gfx/pw_version_select_bottom.t3x");
    pwMenuBottom = C2D_SpriteSheetLoad("romfs:/gfx/pw_menu_bottom.t3x");
    pwSavingBottom = C2D_SpriteSheetLoad("romfs:/gfx/pw_saving_bottom.t3x");
    pwSpriteFrame = C2D_SpriteSheetLoad("romfs:/gfx/pw_sprite_frame.t3x");
    pwUiFrames = C2D_SpriteSheetLoad("romfs:/gfx/pw_ui_frames.t3x");
    pwFrameWide = C2D_SpriteSheetLoad("romfs:/gfx/pw_frame_wide.t3x");
    pwFrameSmallLeft = C2D_SpriteSheetLoad("romfs:/gfx/pw_frame_small_left.t3x");
    pwFrameSmallRight = C2D_SpriteSheetLoad("romfs:/gfx/pw_frame_small_right.t3x");
    pwFrameLong = C2D_SpriteSheetLoad("romfs:/gfx/pw_frame_long.t3x");
    pwStatusPortrait = C2D_SpriteSheetLoad("romfs:/gfx/frame_pokemon_portrait.t3x");
    pwStatusName = C2D_SpriteSheetLoad("romfs:/gfx/frame_pokemon_name.t3x");
    pwStatusSteps = C2D_SpriteSheetLoad("romfs:/gfx/frame_stroll_steps.t3x");
    pwStatusWatts = C2D_SpriteSheetLoad("romfs:/gfx/frame_watts.t3x");
    pwStatusToday = C2D_SpriteSheetLoad("romfs:/gfx/frame_today.t3x");
    pwStatusCourse = C2D_SpriteSheetLoad("romfs:/gfx/frame_route_area.t3x");
    targets[0] = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    targets[1] = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    textbuf = C2D_TextBufNew(8192);
    measurebuf = C2D_TextBufNew(1024);
    return walkerShell && topBackground && bottomBackground && pwHomeTop && selectionFrame && welcomeMessage && noPokemonMessage && grassPlatform && pokemonFont && pwWelcomeTop && pwNoPokemonTop && pwNoPokemonBottom && pwVersionSelect && pwMenuBottom && pwSavingBottom && pwSpriteFrame && pwUiFrames && pwFrameWide && pwFrameSmallLeft && pwFrameSmallRight && pwFrameLong && pwStatusPortrait && pwStatusName && pwStatusSteps && pwStatusWatts && pwStatusToday && pwStatusCourse && targets[0] && targets[1] && textbuf && measurebuf;
}
void uiExit(void) {
    if (gen4Sheet) C2D_SpriteSheetFree(gen4Sheet);
    C2D_SpriteSheetFree(walkerShell);
    C2D_SpriteSheetFree(topBackground);
    C2D_SpriteSheetFree(bottomBackground);
    C2D_SpriteSheetFree(selectionFrame);
    C2D_SpriteSheetFree(welcomeMessage);
    C2D_SpriteSheetFree(noPokemonMessage);
    C2D_SpriteSheetFree(grassPlatform);
    C2D_SpriteSheetFree(pokemonFont);
    C2D_SpriteSheetFree(pwWelcomeTop);
    C2D_SpriteSheetFree(pwHomeTop);
    C2D_SpriteSheetFree(pwNoPokemonTop);
    C2D_SpriteSheetFree(pwNoPokemonBottom);
    C2D_SpriteSheetFree(pwVersionSelect);
    C2D_SpriteSheetFree(pwMenuBottom);
    C2D_SpriteSheetFree(pwSavingBottom);
    C2D_SpriteSheetFree(pwSpriteFrame);
    C2D_SpriteSheetFree(pwUiFrames);
    C2D_SpriteSheetFree(pwFrameWide);
    C2D_SpriteSheetFree(pwFrameSmallLeft);
    C2D_SpriteSheetFree(pwFrameSmallRight);
    C2D_SpriteSheetFree(pwFrameLong);
    C2D_SpriteSheetFree(pwStatusPortrait);
    C2D_SpriteSheetFree(pwStatusName);
    C2D_SpriteSheetFree(pwStatusSteps);
    C2D_SpriteSheetFree(pwStatusWatts);
    C2D_SpriteSheetFree(pwStatusToday);
    C2D_SpriteSheetFree(pwStatusCourse);
    C2D_TextBufDelete(textbuf);
    C2D_TextBufDelete(measurebuf);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
}
void uiBegin(int bottom) {
    if (!bottom) {
        C2D_TextBufClear(textbuf);
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    }
    C2D_TargetClear(targets[bottom], RGB(10, 24, 35));
    C2D_SceneBegin(targets[bottom]);
}
void uiEnd(void) {
    C3D_FrameEnd(0);
}
/* Match complete route names, not broad words such as "Forest" or "Beach":
 * several HGSS routes share those words but have different artwork. */
static const char *routeBackgroundAsset(const char *route) {
    static const struct { const char *route; const char *asset; } routes[] = {
        {"Refreshing Field", "PRE_01_Refreshing_Field"},
        {"Noisy Forest", "PRE_02_Noisy_Forest"},
        {"Rugged Road", "PRE_03_Rugged_Road"},
        {"Beautiful Beach", "PRE_04_Beautiful_Beach"},
        {"Suburban Area", "PRE_05_Suburban_Area"},
        {"Dim Cave", "PRE_06_Dim_Cave"},
        {"Blue Lake", "PRE_07_Blue_Lake"},
        {"Town Outskirts", "PRE_08_Town_Outskirts"},
        {"Hoenn Field", "POST_01_Hoenn_Field"},
        {"Warm Beach", "POST_02_Warm_Beach"},
        {"Volcano Path", "POST_03_Volcano_Path"},
        {"Treehouse", "POST_04_Treehouse"},
        {"Scary Cave", "POST_05_Scary_Cave"},
        {"Sinnoh Field", "POST_06_Sinnoh_Field"},
        {"Icy Mountain Rd", "POST_07_Icy_Mountain_Rd"},
        {"Big Forest", "POST_08_Big_Forest"},
        {"White Lake", "POST_09_White_Lake"},
        {"Stormy Beach", "POST_10_Stormy_Beach"},
        {"Resort", "POST_11_Resort"},
        {"Quiet Cave", "POST_12_Quiet_Cave"},
        {"Beyond the Sea", "SPECIAL_01_Beyond_the_Sea"},
        {"Night Sky's Edge", "SPECIAL_02_Night_Skys_Edge"},
        {"Night Skys Edge", "SPECIAL_02_Night_Skys_Edge"},
        {"Yellow Forest", "SPECIAL_03_Yellow_Forest"},
        {"Rally", "SPECIAL_04_Rally"},
        {"Sightseeing", "SPECIAL_05_Sightseeing"},
        {"Winners Path", "SPECIAL_06_Winners_Path"},
        {"Winner's Path", "SPECIAL_06_Winners_Path"},
        {"Amity Meadow", "SPECIAL_07_Amity_Meadow"}
    };
    for (unsigned i = 0; i < sizeof(routes) / sizeof(routes[0]); i++)
        if (strcasecmp(route, routes[i].route) == 0)
            return routes[i].asset;
    return NULL;
}

void uiTop(const UIState *s) {
    language = s->language;
    bottomText = 0;
    C2D_ViewReset();
    /* Existing top UI is authored in 400x240 coordinates; map it to 800x240. */
    C2D_ViewScale(2.0f, 1.0f);
    background(400, s->frame);
    if ((s->screen == UI_HOME || s->screen == UI_CLASSIC) && s->loaded && s->info.route[0]) {
        const char *asset = routeBackgroundAsset(s->info.route);
        if (asset) {
            char path[96];
            snprintf(path, sizeof(path), "romfs:/gfx/%s.t3x", asset);
            if (strcmp(routeBackgroundName, asset) != 0) {
                if (routeBackground) C2D_SpriteSheetFree(routeBackground);
                routeBackground = C2D_SpriteSheetLoad(path);
                snprintf(routeBackgroundName, sizeof(routeBackgroundName), "%s",
                         routeBackground ? asset : "");
            }
            if (routeBackground)
                C2D_DrawImageAt(C2D_SpriteSheetGetImage(routeBackground, 0),
                                0, 0, 0, NULL, 1.0f, 1.0f);
        } else if (routeBackground) {
            C2D_SpriteSheetFree(routeBackground);
            routeBackground = NULL;
            routeBackgroundName[0] = '\0';
        }
    }
    if (s->screen != UI_HOME && s->screen != UI_SETTINGS && s->screen != UI_WELCOME && s->screen != UI_CLASSIC) {
        centeredLabel(200, 8, .82f, INK, "3DS Pokéwalker", 360);
        if (s->screen == UI_HOME || s->screen == UI_CLASSIC ||
            s->screen == UI_RADAR || s->screen == UI_DOWSE ||
            s->screen == UI_BATTLE || s->screen == UI_PACK ||
            s->screen == UI_CARD) {
            if (s->info.route[0])
                centeredLabel(200, 29, .43f, TEAL, s->info.route, 350);
        }
        rect(24, 49, 352, 1, RGB(137, 111, 105));
    }
    if (s->screen == UI_WELCOME || s->screen == UI_VERSION_SELECT) {
        if (s->screen == UI_VERSION_SELECT &&
            !s->gameAvailable[0] && !s->gameAvailable[1]) {
            /* Legacy 400x240 no-Pokemon artwork is scaled to the wide target. */
            C2D_DrawImageAt(C2D_SpriteSheetGetImage(pwNoPokemonTop, 0), 0, 0, 0, NULL, 1.0f, 1.0f);
        } else {
            /* This texture is 1024x256 storage with 800x240 artwork at its top-left.
               Draw at native texture size; the 800x240 render target clips padding. */
            C2D_ViewReset();
            C2D_DrawImageAt(C2D_SpriteSheetGetImage(pwWelcomeTop, 0), 0, 0, 0, NULL, 1.0f, 1.0f);
        }
        return;
    }
    if (s->screen == UI_SCAN) {
        device(s);
        label(215, 72, .55f, INK, "A little discovery", 165);
        label(215, 99, .37f, MUTED, "Finding your walkers", 165);
        label(215, 117, .37f, MUTED, "and its subfolders.", 165);
        fmt(215, 151, .4f, TEAL, 165, "%d found", s->count);
        label(24, 215, .32f, MUTED, "Your next adventure is waiting.", 350);
        return;
    }
    if (s->screen == UI_LIST && !s->count) {
        device(s);
        label(214, 74, .55f, INK, "A fresh start", 165);
        label(214, 106, .35f, MUTED, "No walkers found.", 165);
        label(214, 128, .35f, MUTED, "Start one in HGSS first.", 165);
        return;
    }
    if(s->screen==UI_LIST && s->loaded) {
        pokemonCard(s, 116, 45, 168, 166);
        return;
    }
    if (s->screen == UI_HOME) {
        /* The menu uses the supplied green Pokéwalker-device artwork as its
           complete top-screen background; no route background or sprite. */
        C2D_DrawImageAt(C2D_SpriteSheetGetImage(s->info.hasPokemon ? pwHomeTop : pwNoPokemonTop, 0),
                        0, 0, 0, NULL, 1.0f, 1.0f);
        return;
    }
    infoTop(s);
    if (s->screen == UI_CLASSIC && s->toast[0])
        label(24, 203, .40f, GOLD, s->toast, 352);
    if (s->screen == UI_BATTLE) {
        roundbox(211, 57, 170, 116, 10, PANEL);
        fmt(224, 66, .55f, INK, 145, "%s",
            speciesName(walkerRoutePokemonId(s->ee, s->battle.encounter)));
        label(225, 94, .3f, MUTED, "WILD", 60);
        label(225, 132, .3f, MUTED, "PARTNER", 80);
        for (int i = 0; i < 4; i++) {
            roundbox(225 + i * 35, 110, 29, 10, 3, i < s->battle.enemyHp ? GOLD : RGB(45, 65, 70));
            roundbox(225 + i * 35, 148, 29, 10, 3, i < s->battle.playerHp ? TEAL : RGB(45, 65, 70));
        }
        return;
    }
    if (s->screen == UI_RADAR) {
        label(215, 63, .48f, INK, "Poké Radar", 160);
        fmt(215, 86, .34f, MUTED, 160, "Rustle %d / %d", s->round + 1, s->rounds);
        label(215, 181, .3f, GOLD, "RESPONSE WINDOW", 160);
        bar(214, 197, 164, 7, s->progress, GOLD);
    }
}
static void selectionBox(float x, float y, float w, float h, int selected, float radius, uint32_t normal) {
    if (selected && selectionFrame)
        C2D_DrawImageAt(C2D_SpriteSheetGetImage(selectionFrame, 0), x, y, 0, NULL, w / 382.0f, h / 73.0f);
    else
        roundbox(x, y, w, h, radius, normal);
}
static void tile(float x, float y, float w, float h, const char *a, const char *b, int chosen,
                 uint32_t accent) {
    if (chosen && selectionFrame)
        C2D_DrawImageAt(C2D_SpriteSheetGetImage(selectionFrame, 0), x, y, 0, NULL, w / 382.0f, h / 73.0f);
    else
        roundbox(x, y, w, h, 9, PANEL);
    if (!chosen) rect(x + 7, y + 7, 4, h - 14, accent);
    centeredLabel(x + w / 2, y + 10, .78f, INK, a, w - 24);
    label(x + 19, y + 25, .55f, INK, b, w - 25);
}
void uiBottom(const UIState *s) {
    language = s->language;
    bottomText = 1;
    /* Bottom screen remains standard 320x240; do not inherit top Wide Mode transform. */
    C2D_ViewReset();
    background(320, s->frame);
    if (s->screen == UI_WELCOME) {
        C2D_DrawImageAt(C2D_SpriteSheetGetImage(pwNoPokemonBottom, 0), 0, 0, 0, NULL, 1.0f, 1.0f);
        return;
    }
    if (s->screen == UI_VERSION_SELECT) {
        C2D_DrawImageAt(C2D_SpriteSheetGetImage(pwVersionSelect, 0), 0, 0, 0, NULL, 1.0f, 1.0f);
        /* Dim only the unavailable game button artwork; leave the surrounding UI intact. */
        for (int game = 0; game < 2; game++) {
            if (!s->gameAvailable[game]) {
                float y = game == 0 ? 72.0f : 136.0f;
                rect(50, y, 220, 60, RGBA(0, 0, 0, 125));
            }
        }
        /* Focus border tracks the actual button bounds and is omitted for disabled choices. */
        if (s->gameAvailable[s->selection]) {
            float y = s->selection == 0 ? 71.0f : 135.0f;
            rect(49, y, 222, 2, RED); rect(49, y + 61, 222, 2, RED);
            rect(49, y, 2, 63, RED); rect(269, y, 2, 63, RED);
        }
        if (s->pressedControl >= 1 && s->pressedControl <= 2 &&
            s->frame < s->pressUntilFrame) {
            float y = s->pressedControl == 1 ? 72.0f : 136.0f;
            rect(50, y, 220, 60, RGBA(0, 0, 0, 95));
        }
        return;
    }
    if (s->saving) {
        C2D_DrawImageAt(C2D_SpriteSheetGetImage(pwSavingBottom, 0), 0, 0, 0, NULL, 1.0f, 1.0f);
        return;
    }
    if (s->screen == UI_HOME) {
        if (!s->info.hasPokemon) {
            /* Empty existing save: top shows transfer instructions; bottom is only bg_bottom. */
            C2D_DrawImageAt(C2D_SpriteSheetGetImage(bottomBackground, 0), 0, 0, 0, NULL, 1.0f, 1.0f);
            return;
        }
        C2D_DrawImageAt(C2D_SpriteSheetGetImage(pwMenuBottom, 0), 0, 0, 0, NULL, 1.0f, 1.0f);
        /* Selection frame follows the visible Open Pokéwalker button artwork. */
        rect(48, 87, 224, 2, RED);
        rect(48, 150, 224, 2, RED);
        rect(48, 87, 2, 65, RED);
        rect(270, 87, 2, 65, RED);
        if (s->pressedControl == 3 && s->frame < s->pressUntilFrame)
            rect(50, 89, 220, 60, RGBA(0, 0, 0, 95));
        return;
    }
    if (s->saveError) {
        label(17, 12, .7f, INK, s->discardPrompt ? "Discard changes?" : "Save failed", 290);
        roundbox(12, 48, 296, 125, 8, RGB(64, 29, 36));
        if (s->discardPrompt) {
            paragraph(23, 60, .6f, INK, "Discard unsaved changes and reload the SD file?", 274, 3,
                      22);
            paragraph(23, 137, .55f, INK, "A - Discard Changes   B - Keep Changes", 274, 2, 20);
        } else {
            paragraph(23, 57, .6f, INK, s->saveStage, 274, 2, 22);
            paragraph(23, 106, .55f, INK, s->saveReason, 274, 3, 20);
        }
        if (!s->discardPrompt) {
            for (int n = 0; n < 2; n++) {
                roundbox(15 + n * 153, 181, 137, 30, 6,
                         s->saveChoice == n ? RGB(34, 97, 87) : PANEL);
                label(27 + n * 153, 185, .6f, s->saveChoice == n ? GOLD : INK,
                      n ? "Discard..." : "Retry save", 113);
            }
        }
        label(17, 218, .55f, INK,
              s->discardPrompt ? "A - Discard   B - Keep" : "D-pad - Navigate   A - Select   Y - Retry", 290);
        return;
    }
    if (s->screen == UI_CLASSIC && s->classicPixels) {
        classicShell(s);
        return;
    }
    if (s->screen == UI_FOLDER_PICKER) {
        label(17, 12, .6f, INK, "Choose search folder", 290);
        paragraph(17, 37, .5f, TEAL, s->folderPath, 290, 2, 15);
        if (!s->folderCount)
            label(20, 70, .5f, INK, "No subfolders", 280);
        int first = s->folderCursor / 6 * 6;
        for (int row = 0; row < 6 && first + row < s->folderCount; row++) {
            int index = first + row, y = 69 + row * 22;
            if (index == s->folderCursor && selectionFrame) C2D_DrawImageAt(C2D_SpriteSheetGetImage(selectionFrame, 0), 12, y - 1, 0, NULL, 296 / 382.0f, 22 / 73.0f);
            else roundbox(12, y, 296, 20, 5, PANEL);
            label(20, y + 2, .5f, INK, strrchr(s->folderPaths[index], '/') + 1, 278);
        }
        label(17, 202, .47f, s->folderLimited ? GOLD : MUTED,
              s->folderLimited ? "Folder list limit reached" : "Y - Scan /roms   X - Cancel", 286);
        label(17, 222, .5f, INK, "B - Up   START - Scan here", 286);
        return;
    }
    if (s->screen == UI_SCAN) {
        label(20, 29, .63f, INK, s->validation ? "Checking walkers" : "Finding walkers", 280);
        paragraph(20, 64, .55f, INK,
                  s->validation ? "Reading the 64 KiB EEPROM files"
                                : s->scanRoot,
                  280, 2, 18);
        roundbox(20, 110, 280, 14, 7, RGB(37, 65, 72));
        if (s->validation)
            bar(20, 110, 280, 14, s->progress, TEAL);
        else {
            float x = 20 + (s->frame % 120) / 119.f * 210;
            roundbox(x, 110, 70, 14, 7, TEAL);
        }
        fmt(20, 135, .43f, INK, 280, "%d folders   ·   %d files", s->dirs, s->files);
        if (s->validation)
            fmt(20, 159, .36f, TEAL, 280, "%d of %d walkers checked", s->done, s->total);
        label(20, 214, .3f, MUTED, "START - Cancel", 280);
        return;
    }
    if (s->screen == UI_LIST) {
        centeredLabel(160, 8, .78f, INK, "SELECT YOUR POKÉWALKER COMPANION", 300);
        fmt(232, 17, .55f, TEAL, 75, "%d", s->count);
        if (!s->count) {
            label(20, 58, .43f, INK, "No .walker files yet", 280);

        }
        for (int row = 0; row < 7; row++) {
            int index = s->page + row;
            if (index >= s->count)
                break;
            float y = 43 + row * 24;
            int selected = index == s->cursor;
            roundbox(10, y - 1, 300, 24, 5,
                     selected ? RGB(255, 255, 255) : RGBA(255, 255, 255, 220));
            if (selected) rect(12, y, 296, 2, TEAL);
            const char *p = strrchr(s->paths[index], '/');
            p = p ? p + 1 : s->paths[index];
            char displayName[160];
            snprintf(displayName, sizeof(displayName), "%s", p);
            char *extension = strrchr(displayName, '.');
            if (extension && !strcmp(extension, ".walker")) *extension = 0;
            label(22, y + 2, .76f, INK, displayName, s->statuses[index] >= 2 ? 205 : 250);
            if (s->statuses[index] >= 2)
                label(239, y + 3, .55f, GOLD, s->statuses[index] == 3 ? "Phone" : "Empty", 60);
            else
                circle(292, y + 11, 3, s->statuses[index] == 1 ? TEAL : RED);
        }
        if (s->scanLimited)
            label(16, 212, .55f, GOLD, "Search limit reached", 288);
        centeredLabel(150, 220, .58f, INK, "D-pad / Touch - Navigate   A - Select   B - Back", 294);
        return;
    }
    if(s->screen==UI_COURSE_CONFIRM){
        centeredLabel(160, 9, .72f, INK, "SPECIAL/EVENT COURSES", 300);
        rect(24, 37, 272, 2, INK);
        /* Keep this confirmation screen free of explanatory hint text. */
        centeredLabel(160, 112, .68f, INK, "Activate courses?", 280);
        centeredLabel(150, 220, .58f, INK, "A - Activate   B - Cancel", 286);
        return;
    }
    if(s->screen==UI_PHONE_TARGET || s->screen==UI_PHONE_RECEIVE_CONFIRM){
        centeredLabel(150, 9, .68f, INK,
                      s->screen==UI_PHONE_TARGET ? "SELECT POKÉWALKER COMPANION" : "RECEIVE PHONE COPY?", 292);
        if (s->screen==UI_PHONE_TARGET) rect(20, 35, 280, 2, INK);
        if(s->screen==UI_PHONE_TARGET){
            for(int row=0;row<6;row++){int n=(s->phoneCursor/6)*6+row;if(n>=s->phoneCount)break;
                selectionBox(12,42+row*27,296,24,n==s->phoneCursor,5,RGB(255,255,255));
                label(22,46+row*27,.60f,INK,"Pokéwalker companion",270);
            }
            centeredLabel(150,220,.58f,INK,"A - Phone   X - Courses   B - Cancel",286);
        }else{
            paragraph(20,45,.5f,INK,"Use only if the console walker is missing. Receive the phone's current copy into this game's saves folder. Existing active walkers cannot be overwritten.",280,6,20);
            centeredLabel(150,220,.56f,INK,"A - Receive phone   B - Cancel",286);
        }return;
    }
    if(s->screen==UI_REWARD_SETTINGS) {
        label(17,12,.6f,INK,"Dowsing rewards",290);
        paragraph(20,45,.5f,INK,"Adds Master Ball, PP items, TMs, vitamins, Rare Candy, EV-training items, evolution items, held items and Heart Scales. 92% of Dowsing finds still use the course. Off by default.",280,7,20);
        label(20,191,.5f,TEAL,s->expandedItems?"Currently enabled":"Currently disabled",280);
        label(17,220,.48f,INK,"A - Opt In   X - Disable   B - Back",290);return;
    }
    if(s->screen==UI_RESTORE_BACKUP) {
        label(17,12,.6f,INK,"Restore selected backup?",290);
        paragraph(20,48,.5f,INK,"A restores the backup and revokes the phone. X receives matching phone progress into a missing target. Old data may duplicate Pokemon already received in HGSS.",280,6,19);
        paragraph(20,168,.43f,GOLD,s->backupName,280,2,18);
        label(17,220,.48f,INK,"A - Restore   X - From phone   B - Cancel",290);return;
    }
    if(s->screen==UI_RECOVER_SAVE) {
        label(17,12,.6f,INK,"Recover interrupted save?",290);
        paragraph(20,48,.5f,INK,"The final walker is missing. Choose a verified file to restore. The originals are kept.",280,3,19);
        paragraph(20,109,.48f,GOLD,s->backupName,280,2,18);
        paragraph(20,153,.48f,INK,s->backupDetail,280,2,18);
        label(17,220,.43f,INK,"L/R - File   A - Recover   B - Cancel",290);return;
    }
    if(s->screen==UI_BACKUPS || s->screen==UI_BACKUP_DELETE || s->screen==UI_DELETE_ACTIVE) {
        int active=s->screen==UI_DELETE_ACTIVE,confirm=s->screen!=UI_BACKUPS;
        label(17,12,.6f,INK,active?"Delete active walker?":confirm?"Delete recovery copy?":"Recovery copies",290);
        if(confirm) {
            paragraph(20,50,.55f,INK,active?"Remove this device's active walker? A recovery copy is preserved first. A walker on the phone keeps its return permission.":"Permanently delete this recovery snapshot? The active walker and ownership records stay intact.",280,5,21);
            paragraph(20,161,.42f,GOLD,active?s->backupWalker:s->backupName,280,2,18);
            label(17,220,.55f,INK,"A - Confirm delete   B - Cancel",290);
        } else {
            fmt(20,44,.5f,TEAL,280,"%d / %d copies%s",s->backupCount?s->backupIndex+1:0,s->backupCount,s->backupLimited?" (first 128)":"");
            paragraph(20,68,.4f,INK,s->backupCount?s->backupName:"No recovery snapshots yet.",280,2,18);
            paragraph(20,100,.5f,MUTED,s->backupDetail,280,2,18);
            label(20,136,.4f,TEAL,"START - Restore   SELECT - Missing File",280);
              roundbox(12,150,296,27,7,PANEL);label(22,155,.5f,INK,"A - Delete Selected Backup",275);
            roundbox(12,181,296,27,7,PANEL);label(22,186,.5f,GOLD,"X - Delete Active Walker",275);
            label(17,222,.48f,INK,"L/R - Copy   Y - Walker   B - Back",290);
        }
        return;
    }
    if (s->screen == UI_SYNC) {
        label(17, 12, .65f, INK, "Phone Wi-Fi sync", 290);
        fmt(20, 48, .6f, TEAL, 280, "%s:30820", s->syncAddress);
        label(20, 77, .55f, GOLD, "Enter this IP on your phone.", 280);
        paragraph(20, 110, .55f, INK, s->syncStatus, 280, 3, 20);
        paragraph(20, 174, .55f, MUTED, "Keep both devices on the same local Wi-Fi.", 280, 2, 18);
        label(17, 221, .55f, INK, s->phoneLocked ? "B - Back   X - Force Unlock" : "B - Back   START - Save and Exit",
              287);
        return;
    }
    if (s->screen == UI_LOCKED || s->screen == UI_FORCE) {
        int force = s->screen == UI_FORCE;
        label(17, 12, .65f, INK, force ? "Force unlock?" : "Walker is on phone", 290);
        paragraph(20, 53, .55f, INK,
                  force ? "Restore the console snapshot? Recovery copies are kept. The old "
                          "phone session can no longer sync back until a fresh handoff."
                        : "Console loading is locked while a phone owns this walker. Return it "
                          "over Wi-Fi, or recover the local snapshot if the phone is unavailable.",
                  280, 7, 20);
        label(17, 218, .55f, GOLD,
              force ? "A - Restore and Revoke   B - Cancel" : "A - Sync   X - Recover   R - Backups   B - Back", 287);
        return;
    }
    const char *heading = s->screen == UI_HOME       ? "Pokéwalker Menu"
                          : s->screen == UI_RADAR    ? "Find the rustling patch"
                          : s->screen == UI_DOWSE    ? "Dowsing"
                          : s->screen == UI_BATTLE   ? "Choose your move"
                          : s->screen == UI_PACK     ? "Pokémon & items"
                          : s->screen == UI_REPLACE  ? "Pack full — choose a slot"
                          : s->screen == UI_CARD     ? "Trainer card"
                          : s->screen == UI_SETTINGS ? "Extras"
                                                     : "Adventure journal";
    centeredLabel(160, 8, .82f, INK, heading, 300);
    if (s->screen == UI_HOME) {
        /* Artwork is drawn as a full-screen image above; no duplicate labels. */
    } else if (s->screen == UI_PACK || s->screen == UI_REPLACE) {
        int replace=s->screen==UI_REPLACE;
        for(int i=0;i<3;i++) {
            unsigned id=replace&&s->replaceKind?walkerItemId(s->ee,i):walkerPokemonId(s->ee,i);
            const char *name=replace&&s->replaceKind?itemName(id):(id&&id!=65535?speciesName(id):"Empty");
            int y=replace?48+i*44:42+i*26;
            selectionBox(12,y,296,replace?38:24,replace&&s->selection==i,6,PANEL);
            label(22,y+3,.55f,INK,name,replace?270:205);
            if(replace)fmt(22,y+23,.38f,TEAL,270,"Replace slot %d",i+1);
            else label(239,y+5,.4f,TEAL,"Pokémon",60);
        }
        if(!replace) {
            for(int i=0;i<3;i++) {
                int y=134+i*26;
                roundbox(12,y,296,24,6,PANEL);
                label(22,y+3,.55f,INK,itemName(walkerItemId(s->ee,i)),210);
                label(260,y+5,.4f,GOLD,"Item",38);
            }
        } else status(s);
    } else if (s->screen == UI_CARD) {
        fmt(20, 52, .53f, INK, 280, "Trainer  %s",
            s->info.trainer[0] ? s->info.trainer : "Not registered");
        if(s->info.hasPokemon) fmt(20, 85, .55f, INK, 280, "%s · Lv %u", speciesName(s->info.species), s->info.level);
        else label(20,85,.55f,INK,"No partner · send a Pokémon from HGSS",280);
        fmt(20, 112, .43f, MUTED, 280, "Bond  %u / 255", s->info.friendship);
        fmt(20, 139, .43f, MUTED, 280, "%u Pokémon   ·   %u items packed", s->info.pokemonCount,
            s->info.itemCount);
        fmt(20, 167, .55f, TEAL, 280, "Lifetime: %lu steps", (unsigned long)s->info.totalSteps);
    } else if (s->screen == UI_SETTINGS) {
        const char *labels[] = {"Phone sync", "Special Event/Courses", "Expanded Items"};

for (int n = 0; n < 3; n++) {
    selectionBox(12, 40 + n * 39, 296, 33, s->selection == n, 6, PANEL);

    label(22, 47 + n * 39, .55f, INK, labels[n], 170);

    label(224, 47 + n * 39, .55f, TEAL,
          n == 0 ? "Open" : n == 1 ? "Open" : s->expandedItems ? "On" : "Off", 74);
}


    } else if (s->screen == UI_RESULT || s->screen == UI_DISCARD_WALKER) {
        roundbox(15, 43, 290, 168, 10, PANEL);
        paragraph(26, 49, .6f, INK, s->message, 268, 2, 21);
        paragraph(26, 96, .55f, INK, s->detail, 268, 6, 18);
        label(20, 220, .55f, TEAL, s->screen == UI_DISCARD_WALKER ? "A - Discard   B - Keep" : "A - Continue   B - Back", 280);
    }
    if (s->screen != UI_RESULT && s->screen != UI_DISCARD_WALKER) {
        if (s->screen == UI_HOME)
            centeredLabel(160, 218, .64f, INK, "START - Save and Exit   B - Back", 306);
        else
            centeredLabel(160, 218, .62f, INK,
                  s->saveError ? "Y - Retry Save   ·   Keep App Open"
                               : "D-pad / Touch - Navigate   A - Select   B - Back",
                  287);
    }
}
