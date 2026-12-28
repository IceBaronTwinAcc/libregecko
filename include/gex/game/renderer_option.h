#pragma once

#include "gex/platform/graphics_api.h"

namespace gex::menu {

class RendererOption {
  public:
    GraphicsApi value() const {
        return pending_ == GraphicsApi::automatic ? active_graphics_api() : pending_;
    }

    GraphicsApi adjust(int delta) {
        const int count = graphics_api_count();
        const auto api = value();
        int index = 0;
        for (int i = 1; i < count; ++i)
            if (graphics_api_at(i) == api)
                index = i;
        pending_ = graphics_api_at((index + delta + count) % count);
        return pending_;
    }

  private:
    GraphicsApi pending_{GraphicsApi::automatic};
};

} // namespace gex::menu
