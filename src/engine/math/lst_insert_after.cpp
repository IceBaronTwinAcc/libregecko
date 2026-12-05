#include "gex/engine/native_lists.h"

extern "C" void LST_InsertAfter(void *anchor, void *node) {
    auto *next = gex::list_pointer(anchor, 0);
    gex::set_list_pointer(node, 1, anchor);
    gex::set_list_pointer(node, 0, next);
    gex::set_list_pointer(next, 1, node);
    gex::set_list_pointer(anchor, 0, node);
}
