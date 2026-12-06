#pragma once

#include <cstddef>
#include <cstdint>

namespace gex {

bool load_retail_level_data(const char *path);
bool load_retail_level_data_from_bytes(const std::uint8_t *data, std::size_t size, const char *source_name);
bool load_retail_demo_sequence(const char *path);
bool load_retail_demo_sequence_from_bytes(const std::uint8_t *data, std::size_t size, const char *source_name);

} // namespace gex
