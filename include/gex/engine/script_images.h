#pragma once

#include <stddef.h>

namespace gex {
void register_script_image(const void *base, size_t bytes);
void unregister_script_image(const void *base);
bool script_image_odd_offset(const void *operand);

struct ScopedScriptImage {
    const void *base;

    ScopedScriptImage(const void *image_base, size_t bytes) : base(image_base) {
        register_script_image(image_base, bytes);
    }

    ~ScopedScriptImage() {
        unregister_script_image(base);
    }

    ScopedScriptImage(const ScopedScriptImage &) = delete;
    ScopedScriptImage &operator=(const ScopedScriptImage &) = delete;
};
} // namespace gex
