#include "gex/game/string_resources.h"
#include "gex/game/retail_data.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace {
std::array<std::uint8_t, 1130> catalog;
std::array<std::size_t, 48> offsets;
bool loaded;
} // namespace

extern "C" {
char gex_string_buffer[0x2000];
char *STRING_CurrentBufferPtr;
int STRING_BufferSizeRemaining;
char *STRING_Up_Down, *STRING_Enter_Password;
char *STRING_Enter, *STRING_PasswordMenuPrompt, *STRING_Use_Password;
char *STRING_Esc, *STRING_Cancel, *STRING_WRONG;
char *STRING_START, *STRING_PASSWORD, *STRING_EXIT;
char *STRING_DEMO, *STRING_PRESSJUMPTOSTART;
char *STRING_PRESSTAILWHIPTOTURNONATV, *STRING_CHOOSEREMOTEANDPRESSJUMP;
char *STRING_TOENTERALEVEL, *STRING_PressAnyKeyToContinue;
char *STRING_SUREYOUWANTTOENDTHECURRENTGAME;
void STRING_Init();

void gex_copy_retail_string(unsigned int id, char *destination, int capacity) {
    if (!loaded || id >= offsets.size() || !catalog[offsets[id]]) {
        std::fprintf(stderr, "Retail string resource %u was not loaded\n", id);
        std::abort();
    }
    const auto *text = reinterpret_cast<const char *>(catalog.data() + offsets[id]);
    const auto bytes = std::strlen(text) + 1;
    if (capacity <= 0 || bytes > static_cast<unsigned int>(capacity)) {
        std::fprintf(stderr, "Retail string resource %u exceeds remaining string storage\n", id);
        std::abort();
    }
    std::memcpy(destination, text, bytes);
}
}

bool gex::load_retail_strings(const char *path) {
    decltype(catalog) bytes;
    if (!read_retail_table(path, bytes, 0xb1739e3fu))
        return false;
    decltype(offsets) index;
    auto next = bytes.begin();
    for (auto &offset : index) {
        offset = next - bytes.begin();
        next = std::find(next, bytes.end(), 0);
        if (next == bytes.end()) {
            std::fprintf(stderr, "%s: truncated retail string catalog\n", path);
            return false;
        }
        ++next;
    }
    if (next != bytes.end()) {
        std::fprintf(stderr, "%s: excess data in retail string catalog\n", path);
        return false;
    }
    catalog = bytes;
    offsets = index;
    loaded = true;
    STRING_Init();
    return true;
}
