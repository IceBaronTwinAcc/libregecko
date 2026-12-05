#include "gex/platform/input.h"

extern "C" {
extern unsigned char gInputCharacterCode;
extern int gInputMovementFrozen;

int INPUT_GetActiveKeys()
{
    gex::InputFrame frame{};
    const bool sample_primary = !gInputMovementFrozen;
    gex_read_actions(&frame, sample_primary);
    constexpr unsigned char menu_keys[]{0, 0x25, 0x27, 0x26, 0x28};
    const unsigned direction = unsigned(frame.direction);
    gInputCharacterCode = frame.focused ? (frame.character ? frame.character :
        (direction < sizeof(menu_keys) ? menu_keys[direction] : 0)) : 0;
    if (!frame.focused) return 0;

    constexpr uint16_t retail_masks[]{0x1000, 0x4000, 0x8000, 0x2000, 0x40, 0x20, 0x80, 4, 0x100, 0x800};
    const auto to_retail_mask = [&](uint16_t actions) {
        int mask = 0;
        for (unsigned i = 0; i < sizeof(retail_masks) / sizeof(*retail_masks); ++i)
            if (actions & (1u << i)) mask |= retail_masks[i];
        return mask;
    };
    // The original input sampler adds the two devices, and freezes only the primary one.
    return (sample_primary ? to_retail_mask(frame.primary) : 0) +
        to_retail_mask(frame.secondary);
}
}
