#include "gex/engine/native_lists.h"

extern "C" void *LST_InsertBefore(void *anchor, void *node) {
    auto *previous = gex::list_pointer(anchor, 1);
    gex::set_list_pointer(node, 1, previous);
    gex::set_list_pointer(node, 0, anchor);
    gex::set_list_pointer(previous, 0, node);
    gex::set_list_pointer(anchor, 1, node);
    return previous;
}
