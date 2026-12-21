#include "gex/game/object_intro_data.h"

extern "C" void OBI_IntroduceObjects(ObjectIntroTracker *tracker, int camera_x, int camera_y, int initialize) {
    gex::validate_intro(*tracker);
    if (!tracker->count) {
        tracker->xFirst = tracker->xLast = tracker->yFirst = tracker->yLast = -1;
        tracker->prevX = camera_x;
        tracker->prevY = camera_y;
        return;
    }
    const auto last = tracker->count - 1;
    const auto left = gex::wrap_subtract(camera_x, tracker->radius);
    const auto right = gex::wrap_add(gex::wrap_add(camera_x, tracker->width), tracker->radius);
    const auto top = gex::wrap_subtract(camera_y, tracker->radius);
    const auto bottom = gex::wrap_add(gex::wrap_add(camera_y, tracker->height), tracker->radius);
    auto delta_x = gex::wrap_subtract(camera_x, tracker->prevX);
    auto delta_y = gex::wrap_subtract(camera_y, tracker->prevY);
    if (initialize) {
        int32_t index = 0;
        while (gex::intro_x(gex::intro_entry(*tracker, index)) < left && index != last)
            ++index;
        tracker->xFirst = index > 0 ? index - 1 : index;
        tracker->xLast = index;
        delta_x = 1;
        index = 0;
        while (gex::intro_y(gex::intro_sorted_y(*tracker, index)) < top && index != last)
            ++index;
        tracker->yFirst = index > 0 ? index - 1 : index;
        tracker->yLast = index;
        delta_y = 1;
    }
    const auto visit_x = [&](unsigned char *entry) {
        const auto y = gex::intro_y(entry);
        if (top <= y && y <= bottom && !(gex::archive_word(entry + 4) & 0x8000))
            tracker->callback(entry, tracker);
    };
    const auto visit_y = [&](unsigned char *entry) {
        const auto x = gex::intro_x(entry);
        if (left <= x && x <= right && !(gex::archive_word(entry + 4) & 0x8000))
            tracker->callback(entry, tracker);
    };
    if (delta_x < 0) {
        auto index = tracker->xFirst;
        while (left <= gex::intro_x(gex::intro_entry(*tracker, index))) {
            visit_x(gex::intro_entry(*tracker, index));
            if (!index)
                break;
            --index;
        }
        tracker->xFirst = index;
        index = tracker->xLast;
        while (right < gex::intro_x(gex::intro_entry(*tracker, index))) {
            if (!index)
                break;
            --index;
        }
        // If the window is left of every entry, the next rightward scan must start at zero.
        if (index < last && gex::intro_x(gex::intro_entry(*tracker, index)) <= right)
            ++index;
        tracker->xLast = index;
    } else if (delta_x > 0) {
        auto index = tracker->xLast;
        while (gex::intro_x(gex::intro_entry(*tracker, index)) <= right) {
            visit_x(gex::intro_entry(*tracker, index));
            if (index == last)
                break;
            ++index;
        }
        tracker->xLast = index;
        index = tracker->xFirst;
        while (gex::intro_x(gex::intro_entry(*tracker, index)) < left) {
            if (index == last)
                break;
            ++index;
        }
        if (index)
            --index;
        tracker->xFirst = index;
    }
    if (delta_y < 0) {
        auto index = tracker->yFirst;
        while (gex::intro_y(gex::intro_sorted_y(*tracker, index)) >= top) {
            visit_y(gex::intro_sorted_y(*tracker, index));
            if (!index)
                break;
            --index;
        }
        tracker->yFirst = index;
        index = tracker->yLast;
        while (bottom < gex::intro_y(gex::intro_sorted_y(*tracker, index)) && index)
            --index;
        tracker->yLast = index;
    } else if (delta_y > 0) {
        auto index = tracker->yLast;
        while (gex::intro_y(gex::intro_sorted_y(*tracker, index)) <= bottom) {
            visit_y(gex::intro_sorted_y(*tracker, index));
            if (index == last)
                break;
            ++index;
        }
        tracker->yLast = index;
        index = tracker->yFirst;
        while (gex::intro_y(gex::intro_sorted_y(*tracker, index)) < top) {
            if (index == last)
                break;
            ++index;
        }
        if (index)
            --index;
        tracker->yFirst = index;
    }
    tracker->prevX = camera_x;
    tracker->prevY = camera_y;
}
