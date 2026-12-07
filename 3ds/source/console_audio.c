/* GPL-3.0-or-later. */
#include "../../shared/console_audio.h"
#include "../../shared/walkerclassic.h"
#include <3ds.h>
#include "pokewalker_bgm_bin.h"
#include <string.h>
#include "menu_select_pcm.h"

enum { SAMPLE_RATE = 22050, SAMPLE_LIMIT = 220500 };
static enum { SILENT, NDSP, CSND } backend;
static int16_t *pcm[2];
static unsigned nextBuffer;
static ndspWaveBuf waves[2];
static int csndChannel;
static bool csndPlaying;
static int16_t *bgmPcm;
static ndspWaveBuf bgmWave;
static int16_t *menuPcm;
static ndspWaveBuf menuWave;

bool consoleAudioInit(void) {
    pcm[0] = linearAlloc(SAMPLE_LIMIT * sizeof(**pcm));
    pcm[1] = linearAlloc(SAMPLE_LIMIT * sizeof(**pcm));
    if (pcm[0] && pcm[1]) {
        if (R_SUCCEEDED(ndspInit())) {
            backend = NDSP;
            ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
            ndspChnSetRate(0, SAMPLE_RATE);
            ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);
            ndspChnSetInterp(2, NDSP_INTERP_LINEAR);
            ndspChnSetRate(2, 44100.0f);
            ndspChnSetFormat(2, NDSP_FORMAT_MONO_PCM16);
            float menuMix[12] = {0.75f, 0.75f};
            ndspChnSetMix(2, menuMix);
            return true;
        }
        /* Installed CIA builds can use CSND when no DSP component is present. */
        if (R_SUCCEEDED(csndInit())) {
            if (csndChannels) {
                backend = CSND;
                csndChannel = __builtin_ctz(csndChannels);
                return true;
            }
            csndExit();
        }
    }
    consoleAudioExit();
    return false;
}

void consoleAudioStop(void) {
    if (backend == NDSP) {
        ndspChnWaveBufClear(0);
    } else if (backend == CSND && csndPlaying) {
        CSND_SetPlayState(csndChannel, 0);
        csndExecCmds(true);
        csndPlaying = false;
    }
}

void consoleAudioBgmStop(void) {
    if (backend == NDSP) {
        ndspChnWaveBufClear(1);
    }
}

void consoleAudioBgmStart(void) {
    if (backend != NDSP)
        return;

    if (!bgmPcm) {
        bgmPcm = linearAlloc(pokewalker_bgm_bin_size);
        if (!bgmPcm)
            return;

        memcpy(bgmPcm, pokewalker_bgm_bin,
               pokewalker_bgm_bin_size);

        DSP_FlushDataCache(bgmPcm, pokewalker_bgm_bin_size);
    }

    consoleAudioBgmStop();

    ndspChnReset(1);
    ndspChnSetInterp(1, NDSP_INTERP_LINEAR);
    ndspChnSetRate(1, 22050.0f);
    ndspChnSetFormat(1, NDSP_FORMAT_MONO_PCM16);

    float mix[12] = {0.28f, 0.28f};
    ndspChnSetMix(1, mix);

    bgmWave = (ndspWaveBuf){
        .data_pcm16 = bgmPcm,
        .nsamples = pokewalker_bgm_bin_size / sizeof(int16_t),
        .looping = true
    };

    ndspChnWaveBufAdd(1, &bgmWave);
}

void consoleAudioMenuSelect(void) {
    if (backend != NDSP && backend != CSND) return;
    if (!menuPcm) {
        size_t bytes = sizeof(menuSelectPcm);
        menuPcm = linearAlloc(bytes);
        if (!menuPcm) return;
        memcpy(menuPcm, menuSelectPcm, bytes);
        if (backend == NDSP) DSP_FlushDataCache(menuPcm, bytes);
        else GSPGPU_FlushDataCache(menuPcm, bytes);
    }
    if (backend == NDSP) {
        ndspChnWaveBufClear(2);
        menuWave = (ndspWaveBuf){.data_pcm16 = menuPcm, .nsamples = MENU_SELECT_PCM_SAMPLES};
        ndspChnWaveBufAdd(2, &menuWave);
    } else {
        if (csndPlaying) consoleAudioStop();
        csndPlaying = csndPlaySound(csndChannel, SOUND_FORMAT_16BIT | SOUND_ONE_SHOT,
                                    44100, .75f, 0, menuPcm, menuPcm,
                                    sizeof(menuSelectPcm)) == 0;
        csndExecCmds(true);
    }
}

void consoleAudioPlay(const uint8_t *eeprom, int request, int volume) {
    if (!volume) {
        consoleAudioStop();
        return;
    }
    if (backend == SILENT || request <= 0)
        return;

    unsigned index = nextBuffer;
    unsigned count = walkerClassicSound(eeprom, request - 1, pcm[index], SAMPLE_LIMIT);
    consoleAudioStop();
    if (!count)
        return;

    if (backend == CSND && (count & 1))
        pcm[index][count++] = 0;
    unsigned bytes = count * sizeof(**pcm);
    float gain = volume == 1 ? .25f : .5f;
    nextBuffer ^= 1;
    if (backend == NDSP) {
        float mix[12] = {gain, gain};
        ndspChnSetMix(0, mix);
        DSP_FlushDataCache(pcm[index], bytes);
        waves[index] = (ndspWaveBuf){.data_pcm16 = pcm[index], .nsamples = count};
        ndspChnWaveBufAdd(0, &waves[index]);
    } else {
        GSPGPU_FlushDataCache(pcm[index], bytes);
        csndPlaying = csndPlaySound(csndChannel, SOUND_FORMAT_16BIT | SOUND_ONE_SHOT,
                                    SAMPLE_RATE, gain, 0, pcm[index], pcm[index], bytes) == 0;
    }
}

void consoleAudioExit(void) {
    consoleAudioStop();
    consoleAudioBgmStop();

    if (backend == NDSP)
        ndspExit();
    else if (backend == CSND)
        csndExit();

    backend = SILENT;

    for (unsigned i = 0; i < 2; i++) {
        if (pcm[i])
            linearFree(pcm[i]);
        pcm[i] = NULL;
    }

    if (bgmPcm) {
        linearFree(bgmPcm);
        bgmPcm = NULL;
    }
    if (menuPcm) {
        linearFree(menuPcm);
        menuPcm = NULL;
    }
}
