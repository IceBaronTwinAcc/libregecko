#include "gex/game/object_intro_data.h"

#include <cassert>
#include <cstdlib>

extern "C" int gScriptObiIntroduceAllImmediateStateFlag;

namespace {
struct InvalidIntro {};
size_t requested_size;
unsigned mask, calls, immediate_mask;

void introduced(unsigned char *entry, ObjectIntroTracker *) {
    const auto flags = gex::archive_word(entry + 4);
    mask |= 1u << (flags & 0x3fff);
    if (gScriptObiIntroduceAllImmediateStateFlag)
        immediate_mask = mask;
    ++calls;
    gex::write_archive_word(entry + 4, flags | 0x8000);
}

void reset() {
    mask = calls = immediate_mask = 0;
}

void record(unsigned char *entry, uint32_t position, uint32_t flags) {
    gex::write_archive_word(entry, position);
    gex::write_archive_word(entry + 4, flags);
    gex::write_archive_word(entry + 8, 0x12345678);
    gex::write_archive_word(entry + 12, 0x100003);
}

void traversal(unsigned parity) {
    alignas(uint32_t) unsigned char storage[49]{};
    auto *entries = storage + parity;
    record(entries, 10u << 16 | 10, 0x4000);
    record(entries + 16, 170u << 16 | 20, 1u << 16 | 1);
    record(entries + 32, 500u << 16 | 30, 2u << 16 | 2);
    auto *tracker = OBI_NewObjectIntroTracker(entries, 3, introduced, 320 << 16, 240 << 16, 7, 8, 0, 640 << 16);
    assert(tracker && requested_size == sizeof(ObjectIntroTracker));
    assert(tracker->objects == entries && tracker->callback == introduced);
    assert(tracker->unk0c == 7 && tracker->unk10 == 8 && tracker->remove_radius == 640 << 16);
    reset();
    OBI_IntroduceAllImmediate(tracker);
    assert(mask == 1 && immediate_mask == 1 && calls == 1 && !gScriptObiIntroduceAllImmediateStateFlag);
    OBI_IntroduceObjects(tracker, 0, 0, 1);
    assert(mask == 3 && calls == 2);
    OBI_IntroduceObjects(tracker, 260 << 16, 0, 0);
    OBI_IntroduceObjects(tracker, 260 << 16, 0, 0);
    assert(mask == 7 && calls == 3 && immediate_mask == 1);
    std::free(tracker);

    record(entries, 10u << 16 | 500, 1u << 16);
    record(entries + 16, 20u << 16 | 10, 2u << 16 | 1);
    record(entries + 32, 30u << 16 | 170, 2);
    tracker = OBI_NewObjectIntroTracker(entries, 3, introduced, 320 << 16, 240 << 16, 0, 0, 0, 640 << 16);
    reset();
    OBI_IntroduceObjects(tracker, 0, 0, 1);
    assert(mask == 6 && calls == 2);
    OBI_IntroduceObjects(tracker, 0, 260 << 16, 0);
    assert(mask == 7 && calls == 3);
    gex::write_archive_word(entries + 20, gex::archive_word(entries + 20) & ~0x8000u);
    gex::write_archive_word(entries + 36, gex::archive_word(entries + 36) & ~0x8000u);
    OBI_IntroduceObjects(tracker, 0, 0, 0);
    assert(mask == 7 && calls == 5 && !immediate_mask);
    assert(tracker->xFirst == 0 && tracker->xLast == 2 && tracker->yFirst == 0 && tracker->yLast == 1);
    for (unsigned i = 0; i < 3; ++i) {
        assert(gex::archive_word(entries + i * 16 + 8) == 0x12345678);
        assert(gex::archive_word(entries + i * 16 + 12) == 0x100003);
    }
    std::free(tracker);
}

void approach_after_retreat() {
    unsigned char entries[32]{};
    record(entries, 700u << 16 | 80, 0);
    record(entries + 16, 780u << 16 | 90, 1u << 16 | 1);
    auto *tracker = OBI_NewObjectIntroTracker(entries, 2, introduced, 320 << 16, 240 << 16, 0, 0, 0, 640 << 16);
    reset();
    OBI_IntroduceObjects(tracker, 100 << 16, 300 << 16, 1);
    OBI_IntroduceObjects(tracker, 90 << 16, 300 << 16, 0);
    OBI_IntroduceObjects(tracker, 90 << 16, 0, 0);
    assert(calls == 0);

    OBI_IntroduceObjects(tracker, 380 << 16, 0, 0);
    assert(mask == 1 && calls == 1);
    OBI_IntroduceObjects(tracker, 460 << 16, 0, 0);
    assert(mask == 3 && calls == 2);
    std::free(tracker);
}
} // namespace

extern "C" {
int gScriptObiIntroduceAllImmediateStateFlag;
void *MEM_AllocMem(int bytes) {
    requested_size = static_cast<size_t>(bytes);
    return std::malloc(requested_size);
}
void assert_fail(const char *, ...) {
    throw InvalidIntro{};
}
}

int main() {
    traversal(0);
    traversal(1);
    approach_after_retreat();
    auto *empty = OBI_NewObjectIntroTracker(nullptr, 0, nullptr, 0, 0, 0, 0, 0, 0);
    OBI_IntroduceAllImmediate(empty);
    OBI_IntroduceObjects(empty, INT32_MAX, INT32_MIN, 1);
    assert(empty->xFirst == -1 && empty->yLast == -1 && !gScriptObiIntroduceAllImmediateStateFlag);
    assert(empty->prevX == INT32_MAX && empty->prevY == INT32_MIN);
    std::free(empty);
    unsigned char entry[16]{};
    auto *tracker = OBI_NewObjectIntroTracker(entry, 1, introduced, 1, 1, 0, 0, 1, 0);
    reset();
    OBI_IntroduceObjects(tracker, INT32_MAX, 0, 1);
    assert(!calls && tracker->prevX == INT32_MAX);
    record(entry, 0xfffbfffe, 0);
    tracker->width = tracker->height = 20 << 16;
    tracker->radius = 0;
    OBI_IntroduceObjects(tracker, -(10 << 16), -(10 << 16), 1);
    assert(mask == 1 && calls == 1);
    gex::write_archive_word(entry + 4, 1u << 16);
    try {
        OBI_IntroduceObjects(tracker, 0, 0, 1);
        assert(false);
    } catch (const InvalidIntro &) {
    }
    std::free(tracker);
    const int invalid_counts[]{-1, 65537};
    for (int count : invalid_counts) {
        try {
            OBI_NewObjectIntroTracker(entry, count, introduced, 0, 0, 0, 0, 0, 0);
            assert(false);
        } catch (const InvalidIntro &) {
        }
    }
    return 0;
}
