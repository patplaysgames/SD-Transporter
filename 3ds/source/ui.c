/* 3DS interface. GPL-3.0-or-later. Game sprites are read from the user's
 * EEPROM at runtime. See CREDITS.md for the Pokéwalker shell artwork. */
#include "ui.h"
#include "../../shared/companion_language.h"
#include "species.h"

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
#include <citro2d.h>
static C3D_RenderTarget *targets[2];
static C2D_TextBuf textbuf, measurebuf;
static C2D_SpriteSheet walkerShell;
static C2D_SpriteSheet routeBackground;
static char routeBackgroundPath[96];
static const uint8_t walkerShellTexture[] __attribute__((aligned(4))) = {
#embed "../../shared/walker-shell-3ds.t3x"
};
#define RGB(r, g, b) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | 0xff000000u)
/* Forest-green Pokéwalker palette: deep evergreen text, leaf-green accents,
 * warm amber highlights, and soft sage panels. */
static const uint32_t INK = RGB(31, 55, 39),
                      MUTED = RGB(91, 116, 91),
                      TEAL = RGB(55, 132, 78),
                      GOLD = RGB(205, 157, 62),
                      PANEL = RGB(235, 243, 222),
                      RED = RGB(177, 66, 65),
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
static float textWidth(const char *str, float scale) {
    C2D_Text text;
    float width;
    C2D_TextBufClear(measurebuf);
    C2D_TextParse(&text, measurebuf, str);
    C2D_TextGetDimensions(&text, scale, scale, &width, 0);
    return width;
}
static unsigned previousGlyph(const char *str, unsigned length) {
    if (!length)
        return 0;
    length--;
    while (length && ((unsigned char)str[length] & 0xc0) == 0x80)
        length--;
    return length;
}
static void label(float x, float y, float scale, uint32_t c, const char *str, float maxwidth) {
    char fitted[512];
    {
        float minimum = bottomText ? .55f : .5f;
        if (scale < minimum)
            scale = minimum;
        snprintf(fitted, sizeof(fitted), "%s", str);
        unsigned length = (unsigned)strlen(fitted);
        if (textWidth(fitted, scale) > maxwidth) {
            do {
                length = previousGlyph(fitted, length);
                memcpy(fitted + length, "...", 4);
            } while (length && textWidth(fitted, scale) > maxwidth);
        }
        str = fitted;
    }
    C2D_Text t;
    C2D_TextParse(&t, textbuf, str);
    C2D_TextOptimize(&t);
    float w;
    C2D_TextGetDimensions(&t, scale, scale, &w, 0);
    (void)w;
    C2D_DrawText(&t, C2D_WithColor, x, y, 0, scale, scale, c);
}
static void paragraph(float x, float y, float scale, uint32_t color, const char *text, float width,
                      unsigned lines, float spacing) {
    char line[512];
    if (bottomText && scale < .55f)
        scale = .55f;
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
    roundbox(x, y, w, h, h / 2, RGB(196, 218, 185));
    if (f * w > h)
        roundbox(x, y, f * w, h, h / 2, color);
    else if (f > 0)
        rect(x, y, f * w, h, color);
}
static void routeKey(const char *source, char *dest, size_t size) {
    size_t n = 0;
    while (*source && n + 1 < size) {
        unsigned char c = (unsigned char)*source++;
        if (isalnum(c)) dest[n++] = (char)tolower(c);
    }
    dest[n] = 0;
}
static const char *routeTexturePath(const char *route) {
    static const struct { const char *key, *path; } routes[] = {
        {"refreshingfield", "romfs:/gfx/PRE_01_Refreshing_Field.t3x"},
        {"noisyforest", "romfs:/gfx/PRE_02_Noisy_Forest.t3x"},
        {"ruggedroad", "romfs:/gfx/PRE_03_Rugged_Road.t3x"},
        {"beautifulbeach", "romfs:/gfx/PRE_04_Beautiful_Beach.t3x"},
        {"suburbanarea", "romfs:/gfx/PRE_05_Suburban_Area.t3x"},
        {"dimcave", "romfs:/gfx/PRE_06_Dim_Cave.t3x"},
        {"bluelake", "romfs:/gfx/PRE_07_Blue_Lake.t3x"},
        {"townoutskirts", "romfs:/gfx/PRE_08_Town_Outskirts.t3x"},
        {"hoennfield", "romfs:/gfx/POST_01_Hoenn_Field.t3x"},
        {"warmbeach", "romfs:/gfx/POST_02_Warm_Beach.t3x"},
        {"volcanopath", "romfs:/gfx/POST_03_Volcano_Path.t3x"},
        {"treehouse", "romfs:/gfx/POST_04_Treehouse.t3x"},
        {"scarycave", "romfs:/gfx/POST_05_Scary_Cave.t3x"},
        {"sinnohfield", "romfs:/gfx/POST_06_Sinnoh_Field.t3x"},
        {"icymountainrd", "romfs:/gfx/POST_07_Icy_Mountain_Rd.t3x"},
        {"bigforest", "romfs:/gfx/POST_08_Big_Forest.t3x"},
        {"whitelake", "romfs:/gfx/POST_09_White_Lake.t3x"},
        {"stormybeach", "romfs:/gfx/POST_10_Stormy_Beach.t3x"},
        {"resort", "romfs:/gfx/POST_11_Resort.t3x"},
        {"quietcave", "romfs:/gfx/POST_12_Quiet_Cave.t3x"},
        {"beyondthesea", "romfs:/gfx/SPECIAL_01_Beyond_the_Sea.t3x"},
        {"nightskysedge", "romfs:/gfx/SPECIAL_02_Night_Skys_Edge.t3x"},
        {"yellowforest", "romfs:/gfx/SPECIAL_03_Yellow_Forest.t3x"},
        {"rally", "romfs:/gfx/SPECIAL_04_Rally.t3x"},
        {"sightseeing", "romfs:/gfx/SPECIAL_05_Sightseeing.t3x"},
        {"winnerspath", "romfs:/gfx/SPECIAL_06_Winners_Path.t3x"},
        {"amitymeadow", "romfs:/gfx/SPECIAL_07_Amity_Meadow.t3x"}
    };
    char key[80];
    routeKey(route ? route : "", key, sizeof(key));
    for (unsigned i = 0; i < sizeof(routes) / sizeof(routes[0]); i++)
        if (!strcmp(key, routes[i].key)) return routes[i].path;
    return NULL;
}
static void drawRouteBackground(const UIState *s) {
    const char *path = routeTexturePath(s->info.route);
    if (!path) return;
    if (strcmp(path, routeBackgroundPath)) {
        if (routeBackground) C2D_SpriteSheetFree(routeBackground);
        routeBackground = C2D_SpriteSheetLoad(path);
        snprintf(routeBackgroundPath, sizeof(routeBackgroundPath), "%s", routeBackground ? path : "");
    }
    if (routeBackground)
        C2D_DrawImageAt(C2D_SpriteSheetGetImage(routeBackground, 0), 0, 0, 0, NULL, 1.0f, 1.0f);
}
static void background(int width, unsigned frame) {
    /* Layered evergreen-to-leaf gradient, shared by both LCDs. */
    for (int y = 0; y < 240; y += 4) {
        int r = 20 + y / 15;
        int g = 66 + y / 3;
        int b = 39 + y / 12;

        if (r > 55) r = 55;
        if (g > 142) g = 142;
        if (b > 62) b = 62;

        rect(0, y, width, 4, RGB(r, g, b));
    }

    /* Small sage pixels frame the content without competing with text. */
    for (int y = 8; y < 225; y += 13) {
        for (int x = 7; x < width - 7; x += 13) {
            if (x < 23 || x > width - 24) {
                int offset = ((x / 13) + (y / 13)) % 3;
                uint32_t pixel =
                    offset == 0 ? RGB(103, 157, 103) :
                    offset == 1 ? RGB(76, 137, 83) :
                                  RGB(139, 177, 116);
                rect(x, y, 3, 3, pixel);
            }
        }
    }

    /* Fine horizontal lines evoke the Pokéwalker LCD while staying subtle. */
    for (int y = 35; y < 220; y += 32)
        rect(25, y, width - 50, 1, RGB(71, 126, 76));

    rect(0, 231, width, 9, RGB(24, 78, 47));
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
static void device(const UIState *s) {
    WalkerShellLayout layout = walkerShellAt(27, 48, 168);
    drawShell(&layout, LCD);
    if (s->loaded && s->info.hasPokemon && s->ee) {
        if (s->screen == UI_BATTLE) {
            raster(s->ee, 0x91be + ((s->frame / 24) & 1) * 192, 32, 24, 68, 109, 1.25f);
            raster(s->ee, 0x9a7e + s->battle.encounter * 384 + ((s->frame / 24) & 1) * 192, 32, 24,
                   114, 109, 1.25f);
        } else {
            raster(s->ee, 0x933e + ((s->frame / 24) & 1) * 768, 64, 48, 71, 94, 1.25f);
        }
    }
}
static void infoTop(const UIState *s) {
    device(s);
    roundbox(212, 57, 168, 55, 10, PANEL);
    label(225, 63, .32f, MUTED, "STROLL STEPS", 142);
    fmt(225, 82, .8f, INK, 140, "%lu", (unsigned long)(s->info.strollSteps + s->pending));
    roundbox(212, 120, 79, 53, 9, PANEL);
    label(223, 128, .3f, MUTED, "WATTS", 60);
    fmt(223, 146, .65f, GOLD, 60, "%u", s->info.watts);
    roundbox(299, 120, 81, 53, 9, PANEL);
    label(310, 128, .3f, MUTED, "TODAY", 60);
    fmt(310, 146, .53f, TEAL, 61, "%lu", (unsigned long)(s->info.todaySteps + s->pending));
    unsigned toward = (s->info.stepsThisWatt + s->pending) % 20;
    float frac = (float)toward / 20;
    if (s->secondsPerStep && s->now >= s->info.lastCredited)
        frac += ((s->now - s->info.lastCredited) % s->secondsPerStep) / (20.f * s->secondsPerStep);
    label(214, 180, .3f, MUTED,
          s->walkingEnabled  ? "NEXT WATT"
          : s->sensorEnabled ? "PEDOMETER"
                             : "PAUSED",
          110);
    fmt(325, 180, .3f, TEAL, 52, "%u/20", toward);
    bar(214, 197, 164, 7, frac, TEAL);
    label(24, 217, .34f, INK, s->info.route[0] ? s->info.route : "YOUR NEXT ADVENTURE", 260);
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
    roundbox(12, 182, 296, 37, 6, RGB(218, 233, 205));
    paragraph(21, 183, .55f, INK, text, 278, 2, 17);
}
int uiInit(void) {
    gfxInitDefault();
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))
        return 0;
    if (!C2D_Init(12000))
        return 0;
    C2D_Prepare();
    walkerShell = C2D_SpriteSheetLoadFromMem(walkerShellTexture, sizeof(walkerShellTexture));
    /* Citro2D applies linear filtering to the shared system font. */
    targets[0] = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    targets[1] = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    textbuf = C2D_TextBufNew(8192);
    measurebuf = C2D_TextBufNew(1024);
    return walkerShell && textbuf && measurebuf && targets[0] && targets[1];
}
void uiExit(void) {
    if (routeBackground) C2D_SpriteSheetFree(routeBackground);
    C2D_SpriteSheetFree(walkerShell);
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
    C2D_TargetClear(targets[bottom], RGB(17, 48, 30));
    C2D_SceneBegin(targets[bottom]);
}
void uiEnd(void) {
    C3D_FrameEnd(0);
}
void uiTop(const UIState *s) {
    language = s->language;
    bottomText = 0;
    background(400, s->frame);
    if (s->screen == UI_CLASSIC) drawRouteBackground(s);
    label(115, 12, .7f, INK, "3DS Pokéwalker", 170);
    rect(24, 43, 352, 1, RGB(83, 119, 78));
    if (s->screen == UI_WELCOME) {
        roundbox(24, 57, 352, 158, 12, PANEL);
        paragraph(42, 72, .47f, INK,
          "Your Pokéwalker adventure begins here! Using the built-in pedometer of your Nintendo 3DS, this app brings the walking experience of the classic Pokéwalker to your console. Take your Pokémon along, earn Watts as you walk, explore different routes, and strengthen the bond between you and your partner.", 316, 7, 18);
        label(42, 193, .5f, TEAL, "Press A button to begin!", 316);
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
        WalkerShellLayout layout = walkerShellAt(116, 48, 168);
        drawShell(&layout, LCD);
        if (s->info.hasPokemon && s->ee)
            raster(s->ee, 0x933e, 64, 48, 160, 94, 1.25f);
        label(24, 216, .4f, MUTED, s->info.route[0] ? s->info.route : "Pokéwalker companion", 352);
        return;
    }
    if (s->screen == UI_HOME) {
        if (s->info.hasPokemon && s->ee) {
            roundbox(143, 61, 114, 91, 8, PANEL);
            raster(s->ee, 0x933e, 64, 48, 168, 82, 1.0f);
        }
        if (s->info.hasPokemon) {
            roundbox(105, 166, 190, 35, 8, PANEL);
            label(120, 173, .62f, INK, speciesName(s->info.species), 160);
        } else {
            roundbox(24, 55, 352, 151, 10, PANEL);
            paragraph(39, 66, .43f, INK,
              "No Pokémon transferred to the Pokéwalker. Please open your Pokémon HeartGold/Soul Silver game and transfer one to the Pokéwalker. Use select button to complete the transfer.", 322, 6, 20);
        }
        label(24, 216, .4f, MUTED, s->info.route[0] ? s->info.route : "Your Pokéwalker adventure", 352);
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
            roundbox(225 + i * 35, 110, 29, 10, 3, i < s->battle.enemyHp ? GOLD : RGB(76, 91, 69));
            roundbox(225 + i * 35, 148, 29, 10, 3, i < s->battle.playerHp ? TEAL : RGB(76, 91, 69));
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
static void tile(float x, float y, float w, float h, const char *a, const char *b, int chosen,
                 uint32_t accent) {
    roundbox(x, y, w, h, 9,
         chosen ? RGB(190, 222, 174) : PANEL);
    rect(x + 7, y + 7, 4, h - 14, chosen ? GOLD : accent);
    if (chosen) {
        rect(x + 8, y, w - 16, 2, GOLD);
        rect(x + 8, y + h - 2, w - 16, 2, GOLD);
    }
    label(x + 19, y + 5, .55f, INK, a, w - 25);
    label(x + 19, y + 25, .55f, INK, b, w - 25);
}
void uiBottom(const UIState *s) {
    language = s->language;
    bottomText = 1;
    background(320, s->frame);
    if (s->screen == UI_WELCOME) {
        label(17, 12, .68f, INK, "Welcome, Trainer!", 286);
        roundbox(12, 48, 296, 145, 10, PANEL);
        paragraph(25, 65, .56f, INK, "Your Pokéwalker adventure begins here! Walk with your Pokémon, collect Watts, and discover new routes.", 270, 5, 21);
        label(17, 218, .55f, TEAL, "A Begin   START Exit", 286);
        return;
    }
    if (s->saving) {
        label(17, 12, .7f, INK, "Saving...", 290);
        roundbox(12, 48, 296, 150, 8, PANEL);
        paragraph(23, 60, .6f, INK, s->saveStage, 274, 3, 22);
        paragraph(23, 128, .55f, GOLD,
                  "Please wait. Keep the console on until saving finishes.", 274, 3, 20);
        label(17, 221, .5f, INK, "Controls locked while saving", 287);
        return;
    }
    if (s->saveError) {
        label(17, 12, .7f, INK, s->discardPrompt ? "Discard changes?" : "Save failed", 290);
        roundbox(12, 48, 296, 125, 8, RGB(247, 224, 216));
        if (s->discardPrompt) {
            paragraph(23, 60, .6f, INK, "Discard unsaved changes and reload the SD file?", 274, 3,
                      22);
            paragraph(23, 137, .55f, INK, "A Discard changes. B Keep changes.", 274, 2, 20);
        } else {
            paragraph(23, 57, .6f, INK, s->saveStage, 274, 2, 22);
            paragraph(23, 106, .55f, INK, s->saveReason, 274, 3, 20);
        }
        if (!s->discardPrompt) {
            for (int n = 0; n < 2; n++) {
                roundbox(15 + n * 153, 181, 137, 30, 6,
                         s->saveChoice == n ? RGB(190, 222, 174) : PANEL);
                label(27 + n * 153, 185, .6f, s->saveChoice == n ? GOLD : INK,
                      n ? "Discard..." : "Retry save", 113);
            }
        }
        label(17, 218, .55f, INK,
              s->discardPrompt ? "A Discard   B Keep" : "D-pad  A Select  Y Retry", 290);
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
            roundbox(12, y, 296, 20, 5, index == s->folderCursor ? RGB(190, 222, 174) : PANEL);
            label(20, y + 2, .5f, INK, strrchr(s->folderPaths[index], '/') + 1, 278);
        }
        label(17, 202, .47f, s->folderLimited ? GOLD : MUTED,
              s->folderLimited ? "Folder list limit reached" : "Y Scan /roms   X Cancel", 286);
        label(17, 222, .5f, INK, "B Up   START Scan here", 286);
        return;
    }
    if (s->screen == UI_SCAN) {
        label(20, 29, .63f, INK, s->validation ? "Checking walkers" : "Finding walkers", 280);
        paragraph(20, 64, .55f, INK,
                  s->validation ? "Reading the 64 KiB EEPROM files"
                                : s->scanRoot,
                  280, 2, 18);
        roundbox(20, 110, 280, 14, 7, RGB(67, 91, 66));
        if (s->validation)
            bar(20, 110, 280, 14, s->progress, TEAL);
        else {
            float x = 20 + (s->frame % 120) / 119.f * 210;
            roundbox(x, 110, 70, 14, 7, TEAL);
        }
        fmt(20, 135, .43f, INK, 280, "%d folders   ·   %d files", s->dirs, s->files);
        if (s->validation)
            fmt(20, 159, .36f, TEAL, 280, "%d of %d walkers checked", s->done, s->total);
        label(20, 214, .3f, MUTED, "START Cancel", 280);
        return;
    }
    if (s->screen == UI_LIST) {
        label(17, 12, .55f, INK, "Select your Pokéwalker companion!", 290);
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
            roundbox(12, y, 296, 22, 5, selected ? RGB(190, 222, 174) : PANEL);
            const char *p = strrchr(s->paths[index], '/');
            p = p ? p + 1 : s->paths[index];
            char displayName[160];
            snprintf(displayName, sizeof(displayName), "%s", p);
            char *extension = strrchr(displayName, '.');
            if (extension && !strcmp(extension, ".walker")) *extension = 0;
            label(23, y + 3, .55f, INK, displayName, s->statuses[index] >= 2 ? 205 : 250);
            if (s->statuses[index] >= 2)
                label(239, y + 3, .55f, GOLD, s->statuses[index] == 3 ? "Phone" : "Empty", 60);
            else
                circle(292, y + 11, 3, s->statuses[index] == 1 ? TEAL : RED);
        }
        if (s->scanLimited)
            label(16, 212, .55f, GOLD, "Search limit reached", 288);
        label(16, 223, .55f, INK, "D-pad / Touch   A Select   B Back", 288);
        return;
    }
    if(s->screen==UI_COURSE_CONFIRM){
        label(17,12,.6f,INK,"Special/event courses",290);
        paragraph(20,45,.5f,INK,"Activate special/event courses supported by this HGSS save's language. Normal watt unlocks stay unchanged. The game save is verified and backed up first.",280,6,20);
        paragraph(20,168,.42f,GOLD,s->phonePaths[s->phoneCursor],280,2,17);label(17,220,.5f,INK,"A Activate  B Cancel",290);return;
    }
    if(s->screen==UI_PHONE_TARGET || s->screen==UI_PHONE_RECEIVE_CONFIRM){
        label(17,12,.6f,INK,s->screen==UI_PHONE_TARGET?"Return destination":"Receive phone copy?",290);
        if(s->screen==UI_PHONE_TARGET){
            for(int row=0;row<6;row++){int n=(s->phoneCursor/6)*6+row;if(n>=s->phoneCount)break;
                const char *name=strrchr(s->phonePaths[n],'/');roundbox(12,42+row*27,296,24,5,n==s->phoneCursor?RGB(190,222,174):PANEL);label(20,46+row*27,.45f,INK,name?name+1:s->phonePaths[n],280);
            }
            label(17,220,.5f,INK,"A Phone  X Courses  B Cancel",290);
        }else{
            paragraph(20,45,.5f,INK,"Use only if the console walker is missing. Receive the phone's current copy into this game's saves folder. Existing active walkers cannot be overwritten.",280,6,20);
            paragraph(20,168,.42f,GOLD,s->phonePaths[s->phoneCursor],280,2,17);label(17,220,.48f,INK,"A Receive phone  B Cancel",290);
        }return;
    }
    if(s->screen==UI_REWARD_SETTINGS) {
        label(17,12,.6f,INK,"Dowsing rewards",290);
        paragraph(20,45,.5f,INK,"Adds Master Ball, PP items, TMs, vitamins, Rare Candy, EV-training items, evolution items, held items and Heart Scales. 92% of Dowsing finds still use the course. Off by default.",280,7,20);
        label(20,191,.5f,TEAL,s->expandedItems?"Currently enabled":"Currently disabled",280);
        label(17,220,.48f,INK,"A Opt in  X Disable  B Back",290);return;
    }
    if(s->screen==UI_RESTORE_BACKUP) {
        label(17,12,.6f,INK,"Restore selected backup?",290);
        paragraph(20,48,.5f,INK,"A restores the backup and revokes the phone. X receives matching phone progress into a missing target. Old data may duplicate Pokemon already received in HGSS.",280,6,19);
        paragraph(20,168,.43f,GOLD,s->backupName,280,2,18);
        label(17,220,.48f,INK,"A Restore  X From phone  B Cancel",290);return;
    }
    if(s->screen==UI_RECOVER_SAVE) {
        label(17,12,.6f,INK,"Recover interrupted save?",290);
        paragraph(20,48,.5f,INK,"The final walker is missing. Choose a verified file to restore. The originals are kept.",280,3,19);
        paragraph(20,109,.48f,GOLD,s->backupName,280,2,18);
        paragraph(20,153,.48f,INK,s->backupDetail,280,2,18);
        label(17,220,.43f,INK,"L/R File  A Recover  B Cancel",290);return;
    }
    if(s->screen==UI_BACKUPS || s->screen==UI_BACKUP_DELETE || s->screen==UI_DELETE_ACTIVE) {
        int active=s->screen==UI_DELETE_ACTIVE,confirm=s->screen!=UI_BACKUPS;
        label(17,12,.6f,INK,active?"Delete active walker?":confirm?"Delete recovery copy?":"Recovery copies",290);
        if(confirm) {
            paragraph(20,50,.55f,INK,active?"Remove this device's active walker? A recovery copy is preserved first. A walker on the phone keeps its return permission.":"Permanently delete this recovery snapshot? The active walker and ownership records stay intact.",280,5,21);
            paragraph(20,161,.42f,GOLD,active?s->backupWalker:s->backupName,280,2,18);
            label(17,220,.55f,INK,"A Confirm delete    B Cancel",290);
        } else {
            fmt(20,44,.5f,TEAL,280,"%d / %d copies%s",s->backupCount?s->backupIndex+1:0,s->backupCount,s->backupLimited?" (first 128)":"");
            paragraph(20,68,.4f,INK,s->backupCount?s->backupName:"No recovery snapshots yet.",280,2,18);
            paragraph(20,100,.5f,MUTED,s->backupDetail,280,2,18);
            label(20,136,.4f,TEAL,"START Restore  SELECT Missing file",280);
              roundbox(12,150,296,27,7,PANEL);label(22,155,.5f,INK,"A Delete selected backup",275);
            roundbox(12,181,296,27,7,PANEL);label(22,186,.5f,GOLD,"X Delete active walker",275);
            label(17,222,.48f,INK,"L/R Copy   Y Walker   B Back",290);
        }
        return;
    }
    if (s->screen == UI_SYNC) {
        label(17, 12, .65f, INK, "Phone Wi-Fi sync", 290);
        fmt(20, 48, .6f, TEAL, 280, "%s:30820", s->syncAddress);
        label(20, 77, .55f, GOLD, "Enter this IP on your phone.", 280);
        paragraph(20, 110, .55f, INK, s->syncStatus, 280, 3, 20);
        paragraph(20, 174, .55f, MUTED, "Keep both devices on the same local Wi-Fi.", 280, 2, 18);
        label(17, 221, .55f, INK, s->phoneLocked ? "B Back  X Force unlock" : "B Back  START Save and exit",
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
              force ? "A Restore and revoke  B Cancel" : "A Sync  X Recover  R Backups  B Back", 287);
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
    label(17, 12, .52f, INK, heading, 290);
    if (s->screen == UI_HOME) {
        const char *labels[] = {"Navigate Pokéwalker", "Extras"};
        for (int i = 0; i < 2; i++)
            tile(12,64+i*65,296,52,labels[i],"",i==s->selection,i==0?GOLD:TEAL);
        label(16, 198, .55f, s->saveError ? RED : TEAL,
              s->saveError ? "Save failed: Y retry, X discard" : s->toast, 288);
    } else if (s->screen == UI_PACK || s->screen == UI_REPLACE) {
        int replace=s->screen==UI_REPLACE;
        for(int i=0;i<3;i++) {
            unsigned id=replace&&s->replaceKind?walkerItemId(s->ee,i):walkerPokemonId(s->ee,i);
            const char *name=replace&&s->replaceKind?itemName(id):(id&&id!=65535?speciesName(id):"Empty");
            int y=replace?48+i*44:42+i*26;
            roundbox(12,y,296,replace?38:24,6,replace&&s->selection==i?RGB(190,222,174):PANEL);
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
    roundbox(12, 40 + n * 39, 296, 33, 6,
             s->selection == n ? RGB(190, 222, 174) : PANEL);

    label(22, 47 + n * 39, .55f, INK, labels[n], 170);

    label(224, 47 + n * 39, .55f, TEAL,
          n == 0 ? "Open" : n == 1 ? "Open" : s->expandedItems ? "On" : "Off", 74);
}


    } else if (s->screen == UI_RESULT || s->screen == UI_DISCARD_WALKER) {
        roundbox(15, 43, 290, 168, 10, PANEL);
        paragraph(26, 49, .6f, INK, s->message, 268, 2, 21);
        paragraph(26, 96, .55f, INK, s->detail, 268, 6, 18);
        label(20, 220, .55f, TEAL, s->screen == UI_DISCARD_WALKER ? "A Discard   B Keep" : "A Continue   B Back", 280);
    }
    if (s->screen != UI_RESULT && s->screen != UI_DISCARD_WALKER) {
        if (s->screen == UI_HOME)
            label(54, 222, .55f, INK, "Start – Save and Exit, B – Back", 250);
        else
            label(17, 222, .55f, INK,
                  s->saveError ? "Y Retry save   ·   Keep app open"
                               : "D-pad / Touch   A Select   B Back",
                  287);
    }
}
