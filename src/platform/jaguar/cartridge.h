#pragma once

#include <cstddef>
#include <cstdint>

namespace gex::jaguar {

struct RomFile {
    const std::uint8_t *data{};
    std::uint32_t size{};
};

class Cartridge {
  public:
    bool mount(const void *image, std::size_t capacity);
    RomFile find(const char *path) const;
    const std::uint8_t *native4(const void *source, std::size_t size) const;

  private:
    const std::uint8_t *image_{};
    std::uint32_t count_{};
};

Cartridge &cartridge();
void initialize_hardware();
void initialize_renderer();
void initialize_silent_audio();

} // namespace gex::jaguar
