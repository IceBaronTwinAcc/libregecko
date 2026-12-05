#pragma once
#include <cstdint>

struct TitleMenuEntry {
    const char *name;
    std::uint32_t value;
};

using TitleEntry = TitleMenuEntry;
