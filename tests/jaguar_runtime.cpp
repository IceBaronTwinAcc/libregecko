#include "../src/platform/jaguar/runtime_bounds.h"

#include <cassert>
#include <limits>

int main() {
    using namespace gex::jaguar;
    std::uintptr_t next;
    assert(move_heap_break(0x4000, 0x4000, 0x1fc000, 0x1f8000, next) && next == 0x1fc000);
    assert(!move_heap_break(next, 0x4000, 0x1fc000, 1, next) && next == 0x1fc000);
    assert(move_heap_break(next, 0x4000, 0x1fc000, -0x1f8000, next) && next == 0x4000);
    assert(!move_heap_break(next, 0x4000, 0x1fc000, -1, next) && next == 0x4000);
    assert(!move_heap_break(next, 0x4000, 0x1fc000, std::numeric_limits<std::ptrdiff_t>::min(), next));
    assert(!move_heap_break(0x3000, 0x4000, 0x1fc000, 0, next));

    std::uint32_t position = 3;
    assert(seek_position(position, 16, -2, AssetOrigin::End, position) && position == 14);
    assert(seek_position(position, 16, -14, AssetOrigin::Current, position) && position == 0);
    assert(!seek_position(position, 16, -1, AssetOrigin::Current, position) && position == 0);
    assert(!seek_position(position, 16, 17, AssetOrigin::Begin, position) && position == 0);
    assert(!seek_position(position, 16, 0, static_cast<AssetOrigin>(-1), position));
    assert(!seek_position(position, 16, std::numeric_limits<std::int64_t>::min(), AssetOrigin::End, position));
    assert(!seek_position(position, 16, std::numeric_limits<std::int64_t>::max(), AssetOrigin::Current, position));
    assert(seek_position(0, UINT32_MAX, -1, AssetOrigin::End, position) && position == UINT32_MAX - 1);
    assert(!seek_position(position, UINT32_MAX, 2, AssetOrigin::Current, position));
}
