#include "gex/engine/native_lists.h"

extern "C" void *LST_RemTail(void *list) {
    auto *node = gex::list_pointer(list, 2);
    if (!gex::list_pointer(node, 1))
        return nullptr;
    LST_Remove(node);
    return node;
}
