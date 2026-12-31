#include "../src/platform/jaguar/cartridge.h"

#include <cassert>
#include <cstring>
#include <vector>

namespace {
void word(std::vector<std::uint8_t> &data, std::size_t offset, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i)
        data[offset + i] = static_cast<std::uint8_t>(value >> (24 - i * 8));
}

std::vector<std::uint8_t> image() {
    std::vector<std::uint8_t> data(24578);
    std::memcpy(data.data(), "LGJFS002", 8);
    word(data, 8, 2);
    word(data, 12, static_cast<std::uint32_t>(data.size()));
    std::memcpy(data.data() + 16, "IDL/A.IDL", 10);
    word(data, 16 + 48, 8192);
    word(data, 16 + 52, 4);
    word(data, 16 + 56, 16384);
    word(data, 16 + 60, 4);
    std::memcpy(data.data() + 80, "LEV/B.LEV", 10);
    word(data, 80 + 48, 24576);
    word(data, 80 + 52, 2);
    const std::uint8_t original[]{0x10, 0x32, 0x54, 0x76}, native[]{0x01, 0x23, 0x45, 0x67};
    std::memcpy(data.data() + 8192, original, 4);
    std::memcpy(data.data() + 16384, native, 4);
    return data;
}
} // namespace

int main() {
    gex::jaguar::Cartridge cartridge;
    auto data = image();
    assert(cartridge.mount(data.data(), data.size()));
    const auto file = cartridge.find(".\\idl\\a.idl");
    assert(file.data == data.data() + 8192 && file.size == 4);
    assert(cartridge.native4(file.data, 4) == data.data() + 16384);
    assert(cartridge.native4(file.data + 1, 2) == data.data() + 16385);
    assert(!cartridge.native4(file.data + 3, 2));
    assert(!cartridge.native4(file.data + 4, 1));
    assert(!cartridge.native4(cartridge.find("LEV/B.LEV").data, 1));
    assert(!cartridge.find("../IDL/A.IDL").data);
    assert(!cartridge.find("/IDL/A.IDL").data);

    for (const auto offset : {16u + 56, 16u + 60, 80u + 48}) {
        auto corrupt = image();
        word(corrupt, offset, offset == 16 + 60 ? 5 : 8192);
        assert(!cartridge.mount(corrupt.data(), corrupt.size()));
        assert(!cartridge.find("IDL/A.IDL").data);
    }
    data = image();
    std::memcpy(data.data() + 80, "idl/a.idl", 10);
    assert(!cartridge.mount(data.data(), data.size()));
    data = image();
    assert(!cartridge.mount(data.data(), data.size() - 1));
    assert(!cartridge.mount(data.data(), 15));
    data[7] = '1';
    assert(!cartridge.mount(data.data(), data.size()));
    word(data, 16 + 56, 0);
    word(data, 16 + 60, 0);
    assert(cartridge.mount(data.data(), data.size()));
    assert(!cartridge.native4(cartridge.find("IDL/A.IDL").data, 1));
}
