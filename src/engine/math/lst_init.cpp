#include "gex/engine/native_lists.h"

extern "C" void LST_Init(void *list) {
    gex::set_list_pointer(list, 0, static_cast<unsigned char *>(list) + sizeof(void *));
    gex::set_list_pointer(list, 1, nullptr);
    gex::set_list_pointer(list, 2, list);
}
