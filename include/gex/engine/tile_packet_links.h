#pragma once

// Tile-list links are word offsets in the draw arena.
int tile_packet_link(const void *packet);
int *tile_packet_at(int link, unsigned words = 2);
int *reserve_draw_words(unsigned words);
unsigned char *reserve_draw_bytes(unsigned bytes);

extern "C" void tile_draw_packet_chain(int firstLink);
extern "C" void tile_draw_packet_chain_full_step(int firstLink);
