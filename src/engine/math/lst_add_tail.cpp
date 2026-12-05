#include "gex/engine/native_lists.h"

extern "C" void LST_AddTail(void *list, void *node) {
    LST_InsertBefore(static_cast<unsigned char *>(list) + sizeof(void *), node);
}
