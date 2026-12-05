#include "gex/engine/archive_file.h"
#include "gex/engine/color_hsv.h"
#include "gex/engine/fixed_arithmetic.h"

#include <cstring>

extern "C" void AdjustPlut(void *source, void *destination, int32_t hueAdjustment, int32_t saturationAdjustment,
                           int32_t valueAdjustment) {
    const auto *src = static_cast<const unsigned char *>(source);
    auto *dst = static_cast<unsigned char *>(destination);
    const uint32_t header = gex::archive_word(src - 4) | 0xffffff00u;
    gex::write_archive_word(dst - 4, header);
    saturationAdjustment = gex::wrap_multiply(saturationAdjustment, 255) / 100;
    valueAdjustment = gex::wrap_multiply(valueAdjustment, 255) / 100;
    if (!hueAdjustment && !saturationAdjustment && !valueAdjustment)
        return;

    const unsigned count = (header & 0xff) ? 256 : 16;
    for (unsigned i = 0; i < count; ++i) {
        const uint16_t packed = gex::archive_half(src + i * 2);
        uint16_t output = 0;
        if (packed) {
            ColourHSV hsv{};
            hsv.r = (packed & 0x1f) * 255 / 31;
            hsv.g = ((packed >> 5) & 0x1f) * 255 / 31;
            hsv.b = ((packed >> 10) & 0x1f) * 255 / 31;
            color_convert_rgb_to_hsv(&hsv);
            hsv.h = gex::wrap_add(gex::wrap_add(hsv.h, hueAdjustment), 360) % 360;
            const int saturationRange = saturationAdjustment >= 0 ? 255 - hsv.s : hsv.s;
            hsv.s = gex::wrap_add(hsv.s, gex::wrap_multiply(saturationAdjustment, saturationRange) / 255);
            hsv.s = hsv.s < 255 ? hsv.s : 255;
            hsv.s = hsv.s > 0 ? hsv.s : 0;
            const int valueRange = valueAdjustment >= 0 ? 255 - hsv.v : hsv.v;
            hsv.v = gex::wrap_add(hsv.v, gex::wrap_multiply(valueAdjustment, valueRange) / 255);
            hsv.v = hsv.v < 255 ? hsv.v : 255;
            hsv.v = hsv.v > 0 ? hsv.v : 0;
            color_convert_hsv_to_rgb(&hsv);
            output = static_cast<uint16_t>(0x8000u | ((hsv.b & 0xf8) << 7) | ((hsv.g & 0xf8) << 2) | (hsv.r >> 3));
        }
        std::memcpy(dst + i * 2, &output, sizeof(output));
    }
}
