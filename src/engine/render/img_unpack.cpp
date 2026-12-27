#include "gex/engine/debug.h"
#include "gex/engine/archive_file.h"
#include "gex/engine/fixed_arithmetic.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

#include <cstring>

extern "C" {

void assert_fail(const char *, ...);
}

extern "C" void IMG_Unpack(void *destination, const void *packet, int output_bytes) {
    const auto *input = static_cast<const unsigned char *>(packet);
    const auto displacement = gex::signed_word_value(gex::archive_word(input));
    if (output_bytes < 0 || (output_bytes & 3) || displacement < 4) {
        assert_fail("Invalid image unpack size %d or data displacement %d\n", output_bytes, displacement);
        gex_debug_break();
        return;
    }
    const auto *data_start = input + displacement;
    const auto *source = data_start;
    const auto *control = input + 4;
    auto *output = static_cast<unsigned char *>(destination);
    auto remaining = static_cast<unsigned>(output_bytes);
    TracePrintf_Debug("Unpacking %d image bytes, controls %p, data %p\n", output_bytes,
                      static_cast<const void *>(control), static_cast<const void *>(source));
    while (remaining) {
        if (control > data_start) {
            assert_fail("Image unpack controls overlap data at %p\n", static_cast<const void *>(control));
            gex_debug_break();
            return;
        }
        const auto token = *control++;
        const unsigned count = (token & 0x7fu) ? token & 0x7fu : 128u;
        if (count > remaining / 4) {
            assert_fail("Image unpack run %u exceeds %u remaining bytes\n", count, remaining);
            gex_debug_break();
            return;
        }
        for (unsigned i = 0; i < count; ++i) {
            std::memcpy(output, source, 4);
            output += 4;
            if (!(token & 0x80))
                source += 4;
        }
        if (token & 0x80)
            source += 4;
        remaining -= count * 4;
    }
}
