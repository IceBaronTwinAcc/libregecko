
#include "gex/game/input_record.h"

namespace {
template <unsigned int (*Read)(int)> int read_input(int index) {
    return Read(index);
}

template <unsigned int (*Read)()> int read_input_without_index(int) {
    return Read();
}
} // namespace

extern "C" {
unsigned int ReadBitsFromDigital(int);
unsigned int ReadBitsFromAnalog();
unsigned int ReadBitsFromMouse();
unsigned int ReadBitsFromKeyboard();
unsigned int ReadBitsFromUnknown();
int ReadBitsFromAI(int);

unsigned char gInputCharacterCode;
int gInputMovementFrozen;
unsigned int gInputPcTranslateBitsStateValue, gInputPcTranslateBitsStateFlag;
int gPlayerRuntimeStateValue;
InputRecord *gInputRecords;
InputRecord gInputControllerRecordBuffers[2];
void *gPlayerInputDeviceStatePointer;
int gInputReadPending, gInputRepeatSuppressed, gInputPreviousReadFrame;
int (*gInputReadCallback)(int, int, int, int, int *, int, int);
unsigned int gInputRepeatDelayFrames;
void (*gInputPostReadCallback)(), (*gInputPreReadCallback)();
int gVideoAviPlaybackState;
extern const char kStrInputControlsReadControllerAnalogInputNotSupported[] =
    "ReadController for Analog Input not supported yet\n";
extern const char kStrInputControlsReadControllerMouseInputNotSupported[] =
    "ReadController for Mouse Input not supported yet\n";
extern const char kStrInputControlsReadControllerKeyboardInputNotSupported[] =
    "ReadController for Keyboard Input not supported yet\n";
extern const char kStrInputControlsReadControllerUnknownInputNotSupported[] =
    "ReadController from Unknown Input not supported yet\n";

int (*gControllerInputReaders[])(int) = {
    read_input<ReadBitsFromDigital>,
    read_input_without_index<ReadBitsFromAnalog>,
    read_input_without_index<ReadBitsFromMouse>,
    read_input_without_index<ReadBitsFromKeyboard>,
    read_input_without_index<ReadBitsFromUnknown>,
    ReadBitsFromAI,
};
}
