#pragma once

#include <stdint.h>

void ff7_init_psx_menu();
bool ff7_psx_is_title_screen();
bool ff7_psx_is_portrait_texture(const char *name);
int ff7_psx_draw_small_menu_text(int x, int y, uint8_t *text, uint8_t color, float depth);
bool ff7_psx_menu_handles_small_text(uint32_t call);
void ff7_psx_restore_chocobo_panels(struct ff7_tex_header *header);
void ff7_psx_restore_chocobo_minimap(struct ff7_tex_header *header);
void ff7_psx_restore_highway_hud(struct ff7_tex_header *header);
void ff7_psx_restore_condor_palette(struct ff7_tex_header *header, struct file_context *context);
