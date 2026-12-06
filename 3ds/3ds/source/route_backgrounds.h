/* Embedded Pokéwalker route artwork. Loaded one texture at a time. */
#ifndef POKEWALKER_ROUTE_BACKGROUNDS_H
#define POKEWALKER_ROUTE_BACKGROUNDS_H
#include <stddef.h>
#include <stdint.h>
typedef struct { const char *name; const uint8_t *data; size_t size; } RouteBackgroundAsset;
static const uint8_t routeBgData0[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/01_refreshing_field.t3x"
};
static const uint8_t routeBgData1[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/02_noisy_forest.t3x"
};
static const uint8_t routeBgData2[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/03_rugged_road.t3x"
};
static const uint8_t routeBgData3[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/04_beautiful_beach.t3x"
};
static const uint8_t routeBgData4[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/05_suburban_area.t3x"
};
static const uint8_t routeBgData5[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/06_dim_cave.t3x"
};
static const uint8_t routeBgData6[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/07_blue_lake.t3x"
};
static const uint8_t routeBgData7[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/08_town_outskirts.t3x"
};
static const uint8_t routeBgData8[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/01_hoenn_field.t3x"
};
static const uint8_t routeBgData9[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/02_warm_beach.t3x"
};
static const uint8_t routeBgData10[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/03_volcano_path.t3x"
};
static const uint8_t routeBgData11[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/04_treehouse.t3x"
};
static const uint8_t routeBgData12[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/05_scary_cave.t3x"
};
static const uint8_t routeBgData13[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/06_sinnoh_field.t3x"
};
static const uint8_t routeBgData14[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/07_icy_mountain_rd.t3x"
};
static const uint8_t routeBgData15[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/08_big_forest.t3x"
};
static const uint8_t routeBgData16[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/09_white_lake.t3x"
};
static const uint8_t routeBgData17[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/10_stormy_beach.t3x"
};
static const uint8_t routeBgData18[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/11_resort.t3x"
};
static const uint8_t routeBgData19[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/12_quiet_cave.t3x"
};
static const uint8_t routeBgData20[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/01_beyond_the_sea.t3x"
};
static const uint8_t routeBgData21[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/02_night_skys_edge.t3x"
};
static const uint8_t routeBgData22[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/03_yellow_forest.t3x"
};
static const uint8_t routeBgData23[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/04_rally.t3x"
};
static const uint8_t routeBgData24[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/05_sightseeing.t3x"
};
static const uint8_t routeBgData25[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/06_winners_path.t3x"
};
static const uint8_t routeBgData26[] __attribute__((aligned(4))) = {
#embed "../../shared/route-backgrounds/07_amity_meadow.t3x"
};
static const RouteBackgroundAsset routeBackgroundAssets[] = {
    {"Refreshing Field", routeBgData0, sizeof(routeBgData0)},
    {"Noisy Forest", routeBgData1, sizeof(routeBgData1)},
    {"Rugged Road", routeBgData2, sizeof(routeBgData2)},
    {"Beautiful Beach", routeBgData3, sizeof(routeBgData3)},
    {"Suburban Area", routeBgData4, sizeof(routeBgData4)},
    {"Dim Cave", routeBgData5, sizeof(routeBgData5)},
    {"Blue Lake", routeBgData6, sizeof(routeBgData6)},
    {"Town Outskirts", routeBgData7, sizeof(routeBgData7)},
    {"Hoenn Field", routeBgData8, sizeof(routeBgData8)},
    {"Warm Beach", routeBgData9, sizeof(routeBgData9)},
    {"Volcano Path", routeBgData10, sizeof(routeBgData10)},
    {"Treehouse", routeBgData11, sizeof(routeBgData11)},
    {"Scary Cave", routeBgData12, sizeof(routeBgData12)},
    {"Sinnoh Field", routeBgData13, sizeof(routeBgData13)},
    {"Icy Mountain Rd", routeBgData14, sizeof(routeBgData14)},
    {"Big Forest", routeBgData15, sizeof(routeBgData15)},
    {"White Lake", routeBgData16, sizeof(routeBgData16)},
    {"Stormy Beach", routeBgData17, sizeof(routeBgData17)},
    {"Resort", routeBgData18, sizeof(routeBgData18)},
    {"Quiet Cave", routeBgData19, sizeof(routeBgData19)},
    {"Beyond the Sea", routeBgData20, sizeof(routeBgData20)},
    {"Night Skys Edge", routeBgData21, sizeof(routeBgData21)},
    {"Yellow Forest", routeBgData22, sizeof(routeBgData22)},
    {"Rally", routeBgData23, sizeof(routeBgData23)},
    {"Sightseeing", routeBgData24, sizeof(routeBgData24)},
    {"Winners Path", routeBgData25, sizeof(routeBgData25)},
    {"Amity Meadow", routeBgData26, sizeof(routeBgData26)},
};
#define ROUTE_BACKGROUND_COUNT (sizeof(routeBackgroundAssets) / sizeof(routeBackgroundAssets[0]))
#endif
