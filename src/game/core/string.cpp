#include "gex/game/globals.h"
#include "gex/game/globals.h"
#include <cstdint>
#include <cstring>
#include "gex/game/string_resources.h"

// --- string_copy_bounded_and_pad ---
extern "C" char *string_copy_bounded(char *dest, const char *src, unsigned int count) {
    char *destCursor = dest;
    bool foundNull = false;
    if (count == 0)
        return dest;
    while (count != 0 && (reinterpret_cast<uintptr_t>(src) & 3) != 0) {
        char c = *src++;
        *destCursor++ = c;
        count--;
        if (c == 0) {
            foundNull = true;
            break;
        }
    }
    if (!foundNull) {
        while (count >= 4) {
            unsigned int v = *(unsigned int *)src;
            if (((~v) ^ (v + 0x7efefeffu)) & 0x81010100u)
                break;
            *(unsigned int *)destCursor = v;
            src += 4;
            destCursor += 4;
            count -= 4;
        }
    }
    while (count != 0) {
        char c = *src++;
        *destCursor++ = c;
        count--;
        if (c == 0) {
            foundNull = true;
            break;
        }
    }
    while (foundNull && count != 0) {
        *destCursor++ = 0;
        count--;
    }
    return dest;
}

// --- string_init ---
extern "C" {
extern char *STRING_CurrentBufferPtr;

extern char *STRING_SUREYOUWANTTOENDTHECURRENTGAME;
char *STRING_Load(unsigned int);
extern char gex_string_buffer[0x2000];
extern char *STRING_PasswordMenuPrompt;
}

extern "C" void STRING_Init(void) {
    STRING_CurrentBufferPtr = gex_string_buffer;
    STRING_BufferSizeRemaining = 0x2000;
    STRING_Up_Down = STRING_Load(20);
    STRING_Enter_Password = STRING_Load(21);
    STRING_Enter = STRING_Load(22);
    STRING_Use_Password = STRING_Load(23);
    STRING_Esc = STRING_Load(24);
    STRING_Cancel = STRING_Load(25);
    STRING_WRONG = STRING_Load(26);
    STRING_START = STRING_Load(27);
    STRING_PASSWORD = STRING_Load(28);
    STRING_EXIT = STRING_Load(29);
    STRING_DEMO = STRING_Load(30);
    STRING_PRESSJUMPTOSTART = STRING_Load(31);
    STRING_PRESSTAILWHIPTOTURNONATV = STRING_Load(32);
    STRING_CHOOSEREMOTEANDPRESSJUMP = STRING_Load(33);
    STRING_TOENTERALEVEL = STRING_Load(34);
    STRING_PressAnyKeyToContinue = STRING_Load(35);
    STRING_PasswordMenuPrompt = STRING_Load(41);
    STRING_SUREYOUWANTTOENDTHECURRENTGAME = STRING_Load(42);
}

// --- string_load ---
extern "C" {
void gex_copy_retail_string(unsigned int, char *, int);
extern char *STRING_CurrentBufferPtr;

char *STRING_Load(unsigned int stringResourceId) {
    char *stringBuffer = STRING_CurrentBufferPtr;
    std::size_t stringLength;
    gex_copy_retail_string(stringResourceId, stringBuffer, STRING_BufferSizeRemaining);
    stringLength = std::strlen(stringBuffer) + 1;
    STRING_CurrentBufferPtr += stringLength;
    STRING_BufferSizeRemaining -= stringLength;
    return stringBuffer;
}
}
