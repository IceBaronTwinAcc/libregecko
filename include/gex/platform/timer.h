#pragma once

#include <cstdint>

std::uint32_t gex_milliseconds();
std::uint32_t gex_worker_milliseconds();
void gex_sleep(std::uint32_t milliseconds);
void gex_debug_break();
