#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include "gex/engine/sound_bank.h"
#include "gex/engine/archive_file.h"
#include "gex/platform/audio.h"

extern "C" {

void *CDIO_FileOpen(const char *name);
void CDIO_FileClose(void *file);
extern char kStrAudioBankSfxGexSfx[];
void gex_sound_bank_error(const char *, const char *);
void SFX_Open(void) {
    gex::open_sound_bank();
}
}

bool gex::open_sound_bank() {
    auto *backend = gex::active_sound_engine();
    if (backend && backend->open_sound_bank())
        return true;
    void *file;
    uint32_t bytes;
    unsigned char **soundDataEntry;
    int *soundSizeEntry;
    if (!gex_sound_bank_bytes) {
        gex_sound_bank_error(kStrAudioBankSfxGexSfx, "sound size table is not loaded");
        return false;
    }
    file = CDIO_FileOpen(kStrAudioBankSfxGexSfx);
    bytes = CDIO_FileSize(file);
    if (bytes != gex_sound_bank_bytes) {
        CDIO_FileClose(file);
        gex_sound_bank_error(kStrAudioBankSfxGexSfx, "archive length does not match the sample table");
        return false;
    }
    gSFXTable = (unsigned char *)gex_allocate(bytes, false);
    if (!gSFXTable) {
        CDIO_FileClose(file);
        gex_sound_bank_error(kStrAudioBankSfxGexSfx, "could not allocate the sound bank");
        return false;
    }
    CDIO_FileRead(file, gSFXTable, bytes);
    CDIO_FileClose(file);
    unsigned char *data = gSFXTable;
    soundSizeEntry = gSndSizes;
    soundDataEntry = gSNDPointerArray;
    do {
        *soundDataEntry = data;
        int soundSize = *soundSizeEntry;
        data += soundSize;
        ++soundDataEntry;
        ++soundSizeEntry;
    } while (soundDataEntry < &gSNDPointerArray[gex::sound_count]);
    return true;
}