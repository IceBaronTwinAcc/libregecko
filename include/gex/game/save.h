#ifndef GEX_GAME_SAVE_H
#define GEX_GAME_SAVE_H

#include <cstddef>
#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    GEX_SAVE_SLOT_COUNT = 3,
    GEX_SAVE_FLAG_ARRAY_SIZE = 0x90,
    GEX_SAVE_BONUS_STATE_SIZE = 7
};

typedef struct GexSaveSlotSummary {
    int occupied;
    int levels_cleared;
    int current_level_index;
    int extra_lives;
    int max_hit_points;
} GexSaveSlotSummary;

/* Platform storage hooks implemented by Dreamcast VMU or PC/stdio backend. */
int gex_platform_save_available(void);
int gex_platform_save_read(void *buffer, std::size_t max_bytes, std::size_t *out_bytes);
int gex_platform_save_write(const void *buffer, std::size_t bytes);

/* High-level persistent save API. */
void gex_save_init(void);
int gex_save_reload(void);
int gex_save_flush(void);

int gex_save_get_active_slot(void);
void gex_save_set_active_slot(int slot); /* -1 = password / unsaved mode, 0..2 = Deck 1..3 */

int gex_save_get_last_slot(void);
int gex_save_get_slot_summary(int slot, GexSaveSlotSummary *out_summary);
/* Writes the legacy eight-letter password and terminator for an occupied slot. */
int gex_save_export_password(int slot, char *password);

/* Captures current global game state into slot (0..2) and flushes to storage. Returns 1 on success. */
int gex_save_commit_slot(int slot);
/* Commits to the active slot if active_slot >= 0 and cheats were not used. Returns 1 if saved, 0 otherwise. */
int gex_save_commit_active(void);

/* Applies slot (0..2) into global game state (or resets to a fresh game if empty) and sets active_slot = slot. */
int gex_save_load_slot(int slot);

/* Erases slot (0..2) and flushes. Returns 1 on success. */
int gex_save_erase_slot(int slot);

/* Copies src_slot (0..2) to dst_slot (0..2) and flushes. Returns 1 on success. */
int gex_save_copy_slot(int src_slot, int dst_slot);

/* Counts cleared levels in the current global game state. */
int gex_save_count_current_cleared_levels(void);

/* Tracks whether the most recent VHS tape trigger saved to a deck (1) or fell back to password (0). */
void gex_save_set_last_vhs_result(int saved);
int gex_save_get_last_vhs_result(void);

enum { GEX_SAVE_MENU_CANCEL = -1, GEX_SAVE_MENU_PASSWORD = -2 };

#ifdef __cplusplus
}

struct GXObject;
int gex_save_menu_run(GXObject *font);
#endif

#endif
