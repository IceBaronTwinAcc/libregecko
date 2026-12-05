#include "gex/engine/archive_api.h"
#include "gex/engine/block_requests.h"
extern "C" {

void BLOC_Loaded(gex::BlockSectorRead *request) {
    auto *list = request->list;
    auto *data = request->data;
    list->sectors[request->index] = data;
    if (++list->loaded == list->total) {
        auto *first = reinterpret_cast<unsigned char *>(list->sectors[0]);
        *list->table_output = list->sectors;
        *list->root_output = first + (list->total + 1) * gex::retail_block_word_bytes;
        list->sectors = nullptr;
    }
    request->busy = 0;
    while (gArchiveCurrentBlockNumber != gArchiveLevelFileFieldFour &&
           !READ_REQUEST_2_ARRAY[gArchiveLevelFileFieldFour].busy) {
        if (++gArchiveLevelFileFieldFour == 9)
            gArchiveLevelFileFieldFour = 0;
        gArchiveLevelFileFieldFive--;
    }
}
}
