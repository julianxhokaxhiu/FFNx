#pragma once

#include "../ff7.h"

void load_psx_window_ui(struct struc_3 *context, struct ff7_game_obj *game_object);
void draw_psx_window_ui(struct ff7_game_obj *game_object);
void reset_psx_window_ui();
bool is_psx_window_ui(const struct graphics_object *object);
void install_psx_window_ui(uint32_t number, uint32_t clock, uint32_t cursor, uint32_t sprite);

void load_psx_japanese_graphics(struc_3 *context, char *template_path, ff7_game_obj *game_object);
void unload_psx_japanese_graphics();
void draw_psx_japanese_graphics(ff7_graphics_object *graphics_object, ff7_game_obj *game_object);
void draw_psx_japanese_field_graphics(ff7_graphics_object *graphics_object, ff7_game_obj *game_object);
void reset_psx_japanese_graphics(ff7_graphics_object *graphics_object);
int psx_japanese_draw_character(int x, int y, int color, uint16_t letter, float z);
ff7_graphics_object *psx_japanese_draw_small_character(int x, int y, byte character, byte color, float z);
int psx_japanese_draw_text(int x, int y, byte *text, byte color, float z);
int psx_japanese_draw_small_text(int x, int y, byte *text, byte color, float z);
int psx_japanese_draw_equipment_label(int x, int y, byte *text, byte color, float z);
int psx_japanese_text_width(byte *text);
int psx_japanese_battle_text_width(byte *text);
int psx_japanese_small_text_width(byte *text);
int16_t psx_japanese_draw_field(int16_t x, int16_t y, int16_t right, byte *text, float z);
void psx_japanese_battle_title(byte *text, int16_t box_index, int x, int y);
