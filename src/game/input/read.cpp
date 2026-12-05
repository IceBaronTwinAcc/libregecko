#include "gex/game/input_api.h"
#include "gex/engine/debug.h"
#include "gex/game/input_record.h"

// --- read_axis_from_ai ---
extern "C" {
extern int (*gInputReadCallback)(int, int, int, int, int *, int, int);
}

extern "C" int ReadAxisFromAI(int player, int axis) {
    int axisValue = 0;
    if (gInputReadCallback != 0) {
        gInputReadCallback(player, 1, axis, 0, &axisValue, 0, 0);
    }
    return axisValue;
}

// --- read_bits_from_analog ---
extern "C" {

extern "C" {
extern const char kStrInputControlsReadControllerAnalogInputNotSupported[];
}

extern "C" unsigned int ReadBitsFromAnalog() {
    TracePrintf_Debug(kStrInputControlsReadControllerAnalogInputNotSupported);
    return 0;
}
}

// --- read_bits_from_digital ---
extern "C" int PCTranslateBits(int, int, unsigned int *);

extern "C" unsigned int ReadBitsFromDigital(int controllerIndex) {
    unsigned int currentInputBits;
    int inputStatus = PCTranslateBits(controllerIndex + 1, 0, &currentInputBits);
    if (inputStatus >= 0) {
        return (currentInputBits >> 0x1c | currentInputBits) & 0xffc000f;
    }
    return 0;
}

// --- read_bits_from_keyboard ---
extern "C" {

extern "C" {
extern const char kStrInputControlsReadControllerKeyboardInputNotSupported[];
}

extern "C" unsigned int ReadBitsFromKeyboard() {
    TracePrintf_Debug(kStrInputControlsReadControllerKeyboardInputNotSupported);
    return 0;
}
}

// --- read_bits_from_mouse ---
extern "C" {

extern "C" {
extern const char kStrInputControlsReadControllerMouseInputNotSupported[];
}

extern "C" unsigned int ReadBitsFromMouse() {
    TracePrintf_Debug(kStrInputControlsReadControllerMouseInputNotSupported);
    return 0;
}
}

// --- read_bits_from_unknown ---
extern "C" {

extern "C" {
extern const char kStrInputControlsReadControllerUnknownInputNotSupported[];
}

extern "C" unsigned int ReadBitsFromUnknown() {
    TracePrintf_Debug(kStrInputControlsReadControllerUnknownInputNotSupported);
    return 0;
}
}

// --- read_controller ---
extern "C" {
int ReadControllerNoPlayback(int);
unsigned int GetRecordedBits(InputPlayback *);
}

extern "C" unsigned int read_controller_state(int controllerIndex) {
    unsigned int KeyInput;
    if (gInputRecords[controllerIndex].playback.playing != 0)
        KeyInput = GetRecordedBits(&gInputRecords[controllerIndex].playback);
    else
        KeyInput = ReadControllerNoPlayback(controllerIndex);
    gInputRecords[controllerIndex].currentButtons = KeyInput;
    return KeyInput;
}

// --- read_controller_no_playback ---
extern "C" int (*gControllerInputReaders[])(int);

extern "C" int ReadControllerNoPlayback(int controllerIndex) {
    int keyInput;
    keyInput = gControllerInputReaders[gInputRecords[controllerIndex].readerIndex](controllerIndex);
    CheckIdle((unsigned int)(keyInput != 0));
    return keyInput;
}
