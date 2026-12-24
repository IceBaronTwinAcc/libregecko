#include "spu_transfer.h"
#include "frame_diagnostics.h"

#include <dc/spu.h>

#include <mutex>

namespace {
std::mutex spu_upload_mutex;
}

void dc_spu_memload(std::uintptr_t dst, const void *src, std::size_t length) {
    if (!src || length == 0)
        return;
    gex::dc::FrameWorkScope profile{gex::dc::FrameWork::spu_upload};
    // Serialize KOS's FIFO wait with other uploads, including movie PCM.
    std::lock_guard<std::mutex> guard(spu_upload_mutex);
    spu_memload(dst, const_cast<void *>(src), length);
}

void dc_spu_memset(std::uintptr_t dst, std::uint32_t value, std::size_t length) {
    if (length == 0)
        return;
    gex::dc::FrameWorkScope profile{gex::dc::FrameWork::spu_upload};
    std::lock_guard<std::mutex> guard(spu_upload_mutex);
    spu_memset(dst, value, length);
}
