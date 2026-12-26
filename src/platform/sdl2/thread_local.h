#pragma once

#include <SDL_thread.h>

#include <memory>
#include <new>
#include <utility>

namespace gex {

template <typename T> class SdlThreadLocal {
  public:
    SdlThreadLocal() : id(SDL_TLSCreate()) {
        if (!id)
            throw std::bad_alloc();
    }
    SdlThreadLocal(const SdlThreadLocal &) = delete;
    SdlThreadLocal &operator=(const SdlThreadLocal &) = delete;

    template <typename... Args> T &get(Args &&...args) {
        auto *value = static_cast<T *>(SDL_TLSGet(id));
        if (!value) {
            auto created = std::make_unique<T>(std::forward<Args>(args)...);
            if (SDL_TLSSet(id, created.get(), destroy) < 0)
                throw std::bad_alloc();
            value = created.release();
        }
        return *value;
    }

  private:
    static void SDLCALL destroy(void *value) {
        delete static_cast<T *>(value);
    }
    SDL_TLSID id;
};

} // namespace gex
