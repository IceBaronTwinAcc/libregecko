#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace gex {
inline void *list_pointer(const void *record, unsigned slot) {
    void *pointer;
    memcpy(&pointer, static_cast<const unsigned char *>(record) + slot * sizeof(void *), sizeof(pointer));
    return pointer;
}

inline void set_list_pointer(void *record, unsigned slot, const void *pointer) {
    void *value = const_cast<void *>(pointer);
    memcpy(static_cast<unsigned char *>(record) + slot * sizeof(void *), &value, sizeof(value));
}
} // namespace gex

extern "C" {
void *LST_InsertBefore(void *, void *);
void LST_InsertAfter(void *, void *);
void LST_Remove(void *);
void LST_AddTail(void *, void *);
void *LST_RemTail(void *);
void LST_Init(void *);
}
