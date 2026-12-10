#pragma once

#include <cstddef>
#include <cstdint>

void dc_spu_memload(std::uintptr_t dst, const void *src, std::size_t length);
void dc_spu_memset(std::uintptr_t dst, std::uint32_t value, std::size_t length);
