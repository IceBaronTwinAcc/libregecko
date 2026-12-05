#pragma once

#include <cstddef>

void *gex_allocate(std::size_t size, bool zero);
void gex_deallocate(void *memory);
