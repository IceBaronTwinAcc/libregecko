#include "dc_platform.h"
#include "gex/game/save.h"
#include "gex/game/settings.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <dc/maple.h>
#include <dc/maple/vmu.h>
#include <dc/vmu_pkg.h>
#include <dc/vmufs.h>

namespace {

constexpr const char *kVmuFilename = "GEX_SAVE";

maple_device_t *find_vmu_device() {
    return maple_enum_type(0, MAPLE_FUNC_MEMCARD);
}

/* 32x32 4-bit indexed ARGB4444 VMU icon (converted from GexSaveIcon.png). */
constexpr uint16_t kVmuIconPal[16] = {
    0xFFFFu, 0xFCE1u, 0xFFE0u, 0xFEE1u, 0xF9D3u, 0xF7D4u, 0xFDC0u, 0xF582u,
    0xF990u, 0xF444u, 0xFB7Du, 0xF87Fu, 0xFAAAu, 0xF777u, 0xF000u, 0xFE6Cu,
};

constexpr uint8_t kVmuIconData[512] = {
    0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu,
    0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu,
    0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu,
    0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xEEu, 0xEEu, 0xEFu, 0xFFu, 0xEEu, 0xEEu, 0xEEu, 0xEEu, 0xAAu, 0xAAu, 0xAAu, 0xAAu,
    0xFFu, 0xFFu, 0xFFu, 0xEEu, 0x55u, 0x55u, 0xEEu, 0xEEu, 0xE5u, 0x55u, 0x55u, 0x5Eu, 0xEEu, 0xEAu, 0xAAu, 0xAAu,
    0xFFu, 0xFFu, 0xFFu, 0xE5u, 0x55u, 0x55u, 0x55u, 0xE5u, 0x55u, 0xEEu, 0xEEu, 0x55u, 0x55u, 0xEEu, 0xEAu, 0xAAu,
    0xFFu, 0xFFu, 0xFEu, 0xE5u, 0x55u, 0x55u, 0x5Eu, 0x55u, 0xEEu, 0xEBu, 0xBBu, 0xE5u, 0x55u, 0x55u, 0xEEu, 0xAAu,
    0xFFu, 0xFFu, 0xFEu, 0x55u, 0x55u, 0x55u, 0x5Eu, 0x5Eu, 0xEBu, 0xBEu, 0x00u, 0x0Eu, 0x55u, 0x55u, 0x5Eu, 0xEAu,
    0xFFu, 0xFFu, 0xFEu, 0x55u, 0x5Eu, 0xE5u, 0xE5u, 0x5Eu, 0xB0u, 0xEEu, 0xE0u, 0x0Eu, 0x55u, 0x55u, 0x55u, 0xEEu,
    0xFFu, 0xFFu, 0xFEu, 0x55u, 0x5Eu, 0x55u, 0xE5u, 0x5Eu, 0xB0u, 0x0Eu, 0xEEu, 0xEEu, 0x55u, 0xEEu, 0xE5u, 0x5Eu,
    0xFFu, 0xFFu, 0xFEu, 0x75u, 0xEEu, 0x57u, 0xE5u, 0x5Eu, 0x00u, 0x0Eu, 0xEEu, 0x44u, 0xEEu, 0x45u, 0x55u, 0x5Eu,
    0xFFu, 0xFFu, 0xFEu, 0x77u, 0x75u, 0x57u, 0xE5u, 0x5Eu, 0x00u, 0xEEu, 0x11u, 0xEEu, 0x31u, 0x14u, 0x45u, 0x55u,
    0xFFu, 0xFFu, 0xEEu, 0xE7u, 0x75u, 0x57u, 0xEEu, 0x5Eu, 0xEEu, 0xE3u, 0x2Eu, 0xE2u, 0x22u, 0x38u, 0x44u, 0x55u,
    0xFFu, 0xEEu, 0xE7u, 0x77u, 0x55u, 0x55u, 0x5Eu, 0x55u, 0x41u, 0x32u, 0xEEu, 0x22u, 0x22u, 0x26u, 0x84u, 0x55u,
    0xFEu, 0xE5u, 0x77u, 0x75u, 0x55u, 0x55u, 0x55u, 0x54u, 0x13u, 0x2Eu, 0xE2u, 0x2Eu, 0xEEu, 0x22u, 0x84u, 0x45u,
    0xEEu, 0xEEu, 0xEEu, 0xEEu, 0xEEu, 0xEEu, 0x55u, 0x54u, 0x12u, 0xEEu, 0x22u, 0xEEu, 0x0Eu, 0xE2u, 0x68u, 0x45u,
    0xE9u, 0x99u, 0xDDu, 0xEEu, 0x99u, 0xEEu, 0xEEu, 0xEEu, 0xEEu, 0xE2u, 0x2Eu, 0xE0u, 0x00u, 0xE2u, 0x28u, 0x14u,
    0xEEu, 0x99u, 0x9Eu, 0x5Eu, 0x99u, 0x99u, 0x99u, 0xDCu, 0xCEu, 0x22u, 0xEEu, 0x00u, 0x0Eu, 0xE2u, 0x26u, 0x14u,
    0xFEu, 0xE9u, 0xEEu, 0x5Eu, 0xEDu, 0x99u, 0x99u, 0x9Du, 0xEEu, 0x22u, 0xE0u, 0x00u, 0xEEu, 0x22u, 0x61u, 0x45u,
    0xFAu, 0xEEu, 0xE5u, 0x55u, 0xEEu, 0xD9u, 0x99u, 0x9Eu, 0xE2u, 0x2Eu, 0x00u, 0x0Eu, 0xE2u, 0x26u, 0xE1u, 0x45u,
    0xAAu, 0xAEu, 0xE5u, 0x55u, 0x5Eu, 0xE9u, 0x99u, 0xEEu, 0x22u, 0xE0u, 0x0Eu, 0xEEu, 0x22u, 0x6Eu, 0xE4u, 0x5Eu,
    0xAAu, 0xAEu, 0x54u, 0x25u, 0x55u, 0xEEu, 0xEEu, 0xE2u, 0x2Eu, 0xEEu, 0xEEu, 0x22u, 0x26u, 0xEEu, 0x75u, 0x5Eu,
    0xAAu, 0xEEu, 0x42u, 0x25u, 0x44u, 0x13u, 0x22u, 0x22u, 0xEEu, 0xEEu, 0x22u, 0x22u, 0x8Eu, 0xE7u, 0x75u, 0x5Eu,
    0xAEu, 0xE1u, 0x12u, 0x34u, 0x11u, 0x32u, 0x22u, 0x2Eu, 0xEEu, 0x22u, 0x26u, 0x68u, 0xEEu, 0x87u, 0x75u, 0xEEu,
    0xAEu, 0x22u, 0x22u, 0x31u, 0x13u, 0x22u, 0x26u, 0xEEu, 0x22u, 0x22u, 0x88u, 0xEEu, 0xE7u, 0x77u, 0x77u, 0xEBu,
    0xEEu, 0x62u, 0x22u, 0x33u, 0x22u, 0x22u, 0xEEu, 0xE2u, 0x22u, 0x68u, 0xEEu, 0xE7u, 0x87u, 0x77u, 0x7Eu, 0xEBu,
    0xEEu, 0x82u, 0x22u, 0x22u, 0x22u, 0xEEu, 0xE8u, 0x62u, 0x26u, 0x8Eu, 0xEEu, 0x88u, 0x87u, 0x77u, 0xEEu, 0xBBu,
    0xEEu, 0x88u, 0x62u, 0x68u, 0xEEu, 0xEEu, 0x86u, 0x26u, 0x8Eu, 0xEEu, 0x88u, 0x88u, 0x87u, 0x77u, 0xEBu, 0xBBu,
    0xAEu, 0xEEu, 0xEEu, 0xEEu, 0xEEu, 0xE8u, 0x66u, 0xEEu, 0xEEu, 0xE8u, 0x88u, 0x88u, 0x47u, 0x7Eu, 0xEBu, 0xBBu,
    0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xEEu, 0xEEu, 0xEEu, 0xBEu, 0x88u, 0x86u, 0x61u, 0x47u, 0x7Eu, 0xBBu, 0xBBu,
    0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xBBu, 0xBEu, 0x26u, 0x22u, 0x21u, 0x57u, 0x7Eu, 0xBBu, 0xBBu,
    0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xAAu, 0xABu, 0xBBu, 0xBEu, 0x22u, 0x22u, 0x34u, 0x77u, 0xEEu, 0xBBu, 0xBBu,
};

void build_vmu_icon(uint16_t pal[16], uint8_t icon[512]) {
    std::memcpy(pal, kVmuIconPal, sizeof(kVmuIconPal));
    std::memcpy(icon, kVmuIconData, sizeof(kVmuIconData));
}

/* 48x32 1bpp VMU LCD bitmap (pre-rotated 180 deg for controller orientation, from GexDecompVMU.png). */
alignas(4) constexpr uint8_t kVmuLcdBitmap[192] = {
    0x4Eu, 0x01u, 0x92u, 0x49u, 0x25u, 0x80u, 0x24u, 0x0Bu, 0x49u, 0x24u, 0x92u, 0xC0u, 0x04u, 0x15u, 0x7Eu, 0x00u,
    0x00u, 0xC0u, 0x4Cu, 0x2Bu, 0xE3u, 0xFFu, 0x24u, 0xC0u, 0x98u, 0x57u, 0x07u, 0xFFu, 0xC9u, 0x60u, 0x18u, 0xBCu,
    0x0Eu, 0x03u, 0x80u, 0x21u, 0x71u, 0x78u, 0x38u, 0x01u, 0xA4u, 0xA1u, 0x22u, 0xE0u, 0x60u, 0x01u, 0x92u, 0x63u,
    0x61u, 0x81u, 0xC0u, 0x03u, 0x00u, 0x23u, 0x43u, 0x07u, 0x80u, 0x07u, 0x24u, 0xE3u, 0xC6u, 0x1Fu, 0x3Eu, 0x06u,
    0x49u, 0x46u, 0xCCu, 0x72u, 0x7Fu, 0x0Cu, 0x00u, 0xC6u, 0x88u, 0xC4u, 0xFFu, 0x8Fu, 0x24u, 0x8Eu, 0x81u, 0x89u,
    0xBFu, 0xDFu, 0x93u, 0x89u, 0x83u, 0x19u, 0xDFu, 0xD7u, 0x83u, 0x18u, 0x82u, 0x33u, 0xFFu, 0xFBu, 0xA7u, 0x12u,
    0x83u, 0x66u, 0x07u, 0xFFu, 0xCEu, 0x34u, 0x81u, 0xCCu, 0x00u, 0x03u, 0x06u, 0x20u, 0x80u, 0x18u, 0x18u, 0x0Fu,
    0x24u, 0x72u, 0x80u, 0x31u, 0xCCu, 0x3Cu, 0x94u, 0x6Bu, 0xC0u, 0x67u, 0x4Cu, 0x10u, 0x04u, 0x3Eu, 0x41u, 0x8Cu,
    0x4Du, 0x99u, 0x26u, 0x00u, 0xCEu, 0x3Eu, 0x4Du, 0x12u, 0x4Bu, 0x03u, 0x60u, 0x6Eu, 0xCBu, 0x10u, 0x01u, 0x8Eu,
    0x70u, 0x47u, 0xD0u, 0x19u, 0x24u, 0xFAu, 0x38u, 0x3Fu, 0x90u, 0x34u, 0x92u, 0x49u, 0x0Eu, 0x1Eu, 0x20u, 0x20u,
    0x00u, 0x00u, 0x4Bu, 0xC0u, 0xF8u, 0x69u, 0x24u, 0x92u, 0x92u, 0x7Fu, 0xAFu, 0x92u, 0x49u, 0x24u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u, 0x49u, 0x24u, 0x92u, 0x49u, 0x24u, 0x92u, 0x24u, 0x92u, 0x49u, 0x24u, 0x92u, 0x49u,
};

uint32_t g_vmu_lcd_drawn_mask = 0;

} // namespace

namespace gex::dc {

void update_vmu_lcd() {
    uint32_t present_mask = 0;
    for (int i = 0;; ++i) {
        maple_device_t *dev = maple_enum_type(i, MAPLE_FUNC_LCD);
        if (!dev)
            break;
        const unsigned slot = static_cast<unsigned>(dev->port) * 6u + static_cast<unsigned>(dev->unit);
        if (slot >= 32u)
            continue;
        const uint32_t bit = 1u << slot;
        present_mask |= bit;
        if ((g_vmu_lcd_drawn_mask & bit) == 0u) {
            if (vmu_draw_lcd(dev, kVmuLcdBitmap) == MAPLE_EOK)
                g_vmu_lcd_drawn_mask |= bit;
        }
    }
    g_vmu_lcd_drawn_mask &= present_mask;
}

} // namespace gex::dc

namespace {

constexpr std::size_t kProgressPayloadSize = 1852u;
constexpr std::size_t kMaxSettingsPayloadSize = GEX_SETTINGS_FILE_SIZE;
constexpr std::size_t kMaxCombinedPayloadSize = kProgressPayloadSize + kMaxSettingsPayloadSize;

maple_device_t *g_cached_dev = nullptr;
uint8_t g_cached_progress[kProgressPayloadSize]{};
bool g_progress_cached = false;
bool g_cached_save_exists = false;
uint8_t g_cached_settings[kMaxSettingsPayloadSize]{};
std::size_t g_cached_settings_len = 0;
bool g_settings_cached = false;

void cache_progress(maple_device_t *dev, const uint8_t *data, std::size_t len) {
    if (g_cached_dev != dev) {
        g_cached_dev = dev;
        g_settings_cached = false;
        g_cached_settings_len = 0;
    }
    const std::size_t copy_len = len < kProgressPayloadSize ? len : kProgressPayloadSize;
    if (copy_len > 0 && data)
        std::memcpy(g_cached_progress, data, copy_len);
    if (copy_len < kProgressPayloadSize)
        std::memset(g_cached_progress + copy_len, 0, kProgressPayloadSize - copy_len);
    g_progress_cached = true;
    g_cached_save_exists = copy_len > 0;
}

void cache_settings(maple_device_t *dev, const uint8_t *data, std::size_t len) {
    if (g_cached_dev != dev) {
        g_cached_dev = dev;
        g_progress_cached = false;
    }
    const std::size_t copy_len = len < kMaxSettingsPayloadSize ? len : kMaxSettingsPayloadSize;
    if (copy_len > 0 && data)
        std::memcpy(g_cached_settings, data, copy_len);
    g_cached_settings_len = copy_len;
    g_settings_cached = true;
}

bool read_vmu_pkg_payload(maple_device_t *dev, const char *filename, uint8_t *out, std::size_t max_bytes,
                          std::size_t *out_bytes) {
    if (out_bytes)
        *out_bytes = 0;
    void *raw = nullptr;
    int file_size = 0;
    if (vmufs_read(dev, filename, &raw, &file_size) < 0 || !raw || file_size <= 0 || file_size > 65536) {
        std::free(raw);
        return false;
    }

    vmu_pkg_t pkg{};
    if (vmu_pkg_parse(static_cast<uint8_t *>(raw), static_cast<size_t>(file_size), &pkg) < 0 || !pkg.data ||
        pkg.data_len <= 0) {
        std::free(raw);
        return false;
    }

    const std::size_t copy_len =
        static_cast<std::size_t>(pkg.data_len) < max_bytes ? static_cast<std::size_t>(pkg.data_len) : max_bytes;
    std::memcpy(out, pkg.data, copy_len);
    if (out_bytes)
        *out_bytes = copy_len;
    std::free(raw);
    return true;
}

bool write_vmu_save_payload(maple_device_t *dev, const uint8_t *data, std::size_t bytes) {
    uint8_t icon[512]{};
    vmu_pkg_t pkg{};
    std::strncpy(pkg.desc_short, "Gex", sizeof(pkg.desc_short) - 1);
    std::strncpy(pkg.desc_long, "Gex", sizeof(pkg.desc_long) - 1);
    std::strncpy(pkg.app_id, "GEX_DC", sizeof(pkg.app_id) - 1);
    pkg.icon_cnt = 1;
    pkg.icon_anim_speed = 0;
    pkg.eyecatch_type = VMUPKG_EC_NONE;
    pkg.data_len = static_cast<int>(bytes);
    pkg.data = data;
    build_vmu_icon(pkg.icon_pal, icon);
    pkg.icon_data = icon;

    uint8_t *pkg_out = nullptr;
    int pkg_size = 0;
    if (vmu_pkg_build(&pkg, &pkg_out, &pkg_size) < 0 || !pkg_out || pkg_size <= 0)
        return false;

    const int rc = vmufs_write(dev, kVmuFilename, pkg_out, pkg_size, VMUFS_OVERWRITE);
    std::free(pkg_out);
    return rc == 0;
}

} // namespace

bool gex::dc::has_loaded_vmu_save() {
    return g_progress_cached && g_cached_save_exists && g_cached_dev == find_vmu_device();
}

extern "C" int gex_platform_save_available(void) {
    return maple_enum_type(0, MAPLE_FUNC_MEMCARD) != nullptr ? 1 : 0;
}

extern "C" int gex_platform_save_read(void *buffer, std::size_t max_bytes, std::size_t *out_bytes) {
    if (out_bytes)
        *out_bytes = 0;
    if (!buffer || max_bytes == 0)
        return 0;

    maple_device_t *dev = find_vmu_device();
    if (!dev)
        return 0;

    uint8_t combined[kMaxCombinedPayloadSize]{};
    std::size_t combined_len = 0;
    if (!read_vmu_pkg_payload(dev, kVmuFilename, combined, sizeof(combined), &combined_len))
        return 0;

    const std::size_t prog_len = combined_len < kProgressPayloadSize ? combined_len : kProgressPayloadSize;
    cache_progress(dev, combined, prog_len);
    if (combined_len > kProgressPayloadSize)
        cache_settings(dev, combined + kProgressPayloadSize, combined_len - kProgressPayloadSize);
    else
        cache_settings(dev, nullptr, 0);

    const std::size_t copy_len = combined_len < max_bytes ? combined_len : max_bytes;
    std::memcpy(buffer, combined, copy_len);
    if (out_bytes)
        *out_bytes = copy_len;
    return 1;
}

extern "C" int gex_platform_save_write(const void *buffer, std::size_t bytes) {
    if (!buffer || bytes == 0 || bytes > kProgressPayloadSize)
        return 0;

    maple_device_t *dev = find_vmu_device();
    if (!dev)
        return 0;

    uint8_t combined[kMaxCombinedPayloadSize]{};
    std::size_t total_len = bytes;
    if (g_settings_cached && g_cached_dev == dev) {
        if (g_cached_settings_len > 0) {
            std::memcpy(combined + kProgressPayloadSize, g_cached_settings, g_cached_settings_len);
            total_len = kProgressPayloadSize + g_cached_settings_len;
        }
    } else {
        std::size_t existing_len = 0;
        if (read_vmu_pkg_payload(dev, kVmuFilename, combined, sizeof(combined), &existing_len) &&
            existing_len > kProgressPayloadSize) {
            cache_settings(dev, combined + kProgressPayloadSize, existing_len - kProgressPayloadSize);
            total_len = existing_len;
        } else {
            cache_settings(dev, nullptr, 0);
        }
    }

    std::memcpy(combined, buffer, bytes);
    if (bytes < kProgressPayloadSize && total_len > kProgressPayloadSize)
        std::memset(combined + bytes, 0, kProgressPayloadSize - bytes);

    if (!write_vmu_save_payload(dev, combined, total_len))
        return 0;

    cache_progress(dev, static_cast<const uint8_t *>(buffer), bytes);
    return 1;
}

extern "C" int gex_platform_settings_read(void *buffer, std::size_t max_bytes, std::size_t *out_bytes) {
    if (out_bytes)
        *out_bytes = 0;
    if (!buffer || max_bytes == 0)
        return 0;

    maple_device_t *dev = find_vmu_device();
    if (!dev)
        return 0;

    uint8_t combined[kMaxCombinedPayloadSize]{};
    std::size_t combined_len = 0;
    if (read_vmu_pkg_payload(dev, kVmuFilename, combined, sizeof(combined), &combined_len)) {
        const std::size_t prog_len = combined_len < kProgressPayloadSize ? combined_len : kProgressPayloadSize;
        cache_progress(dev, combined, prog_len);
        if (combined_len > kProgressPayloadSize) {
            const std::size_t opt_len = combined_len - kProgressPayloadSize;
            cache_settings(dev, combined + kProgressPayloadSize, opt_len);
            const std::size_t copy_len = opt_len < max_bytes ? opt_len : max_bytes;
            std::memcpy(buffer, combined + kProgressPayloadSize, copy_len);
            if (out_bytes)
                *out_bytes = copy_len;
            return 1;
        }
    } else {
        cache_progress(dev, nullptr, 0);
    }

    // Legacy fallback if a pre-merge GEX_OPT file exists on the VMU.
    std::size_t legacy_len = 0;
    if (read_vmu_pkg_payload(dev, "GEX_OPT", static_cast<uint8_t *>(buffer), max_bytes, &legacy_len)) {
        cache_settings(dev, static_cast<const uint8_t *>(buffer), legacy_len);
        if (out_bytes)
            *out_bytes = legacy_len;
        return 1;
    }

    cache_settings(dev, nullptr, 0);
    return 0;
}

extern "C" int gex_platform_settings_write(const void *buffer, std::size_t bytes) {
    if (!buffer || bytes == 0 || bytes > kMaxSettingsPayloadSize)
        return 0;

    maple_device_t *dev = find_vmu_device();
    if (!dev)
        return 0;

    uint8_t combined[kMaxCombinedPayloadSize]{};
    if (!g_progress_cached || g_cached_dev != dev) {
        std::size_t existing_len = 0;
        if (read_vmu_pkg_payload(dev, kVmuFilename, combined, kProgressPayloadSize, &existing_len))
            cache_progress(dev, combined, existing_len);
        else
            cache_progress(dev, nullptr, 0);
    }

    std::memcpy(combined, g_cached_progress, kProgressPayloadSize);
    std::memcpy(combined + kProgressPayloadSize, buffer, bytes);

    if (!write_vmu_save_payload(dev, combined, kProgressPayloadSize + bytes))
        return 0;

    g_cached_save_exists = true;
    cache_settings(dev, static_cast<const uint8_t *>(buffer), bytes);
    return 1;
}
