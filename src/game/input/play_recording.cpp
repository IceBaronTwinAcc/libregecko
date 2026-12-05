#include "gex/game/input_record.h"
extern "C" void PlayRecording(InputPlayback *playbackState) {
    unsigned int inputByte1, inputByte2, inputByte3, inputByte4;
    unsigned char opcode;
    unsigned char *dataCursor;

    if (playbackState->repeatCount > 1) {
        playbackState->repeatCount--;
        return;
    }

    for (;;) {
        opcode = *playbackState->cursor;
        dataCursor = playbackState->cursor + 1;
        playbackState->cursor = dataCursor;

        if ((opcode & 0x80) != 0) {
            playbackState->cursor = reinterpret_cast<unsigned char *(*)(unsigned char *)>(
                playbackState->callbacks[opcode & 0x7f])(playbackState->cursor);
            continue;
        }

        switch (opcode) {
        case 1:
            dataCursor = playbackState->cursor;
            playbackState->repeatCount = *dataCursor++;
            playbackState->cursor = dataCursor;
            inputByte1 = *dataCursor++;
            playbackState->cursor = dataCursor;
            inputByte2 = *dataCursor++;
            playbackState->cursor = dataCursor;
            inputByte3 = *dataCursor++;
            playbackState->cursor = dataCursor;
            inputByte4 = *dataCursor++;
            playbackState->cursor = dataCursor;
            playbackState->buttons = ((inputByte1 << 16) | inputByte3) << 8 | (inputByte2 << 16) | inputByte4;
            return;

        case 2:
            dataCursor = playbackState->cursor;
            playbackState->repeatCount = *dataCursor++;
            playbackState->cursor = dataCursor;
            playbackState->extra = *dataCursor++;
            playbackState->cursor = dataCursor;
            return;

        case 3:
            playbackState->playing = 0;
            return;
        }
    }
}
