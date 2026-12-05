#include "gex/engine/native_lists.h"

extern "C" void LST_Remove(void *node) {
    auto *previous = gex::list_pointer(node, 1);
    auto *next = gex::list_pointer(node, 0);
    gex::set_list_pointer(previous, 0, next);
    gex::set_list_pointer(next, 1, previous);
}
