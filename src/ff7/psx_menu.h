#pragma once

#include <stdint.h>

void ff7_init_psx_menu();
bool ff7_psx_equipment_layout_enabled();
bool ff7_psx_naming_layout_enabled();
bool ff7_psx_menu_handles_small_text(uint32_t call);
void ff7_psx_restore_condor_palette(struct ff7_tex_header *header, struct file_context *context);
