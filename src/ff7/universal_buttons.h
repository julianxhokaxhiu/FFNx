#pragma once

#include "../ff7.h"

void engine_load_menu_graphics_objects_6C1468(int a1);
void universal_buttons_load(struc_3 *graphics_context, char *template_path, ff7_game_obj *game_object);
void universal_buttons_unload();
void universal_buttons_draw(ff7_game_obj *game_object);
void universal_buttons_reset();
void universal_buttons_flush_vanilla_field();
void universal_buttons_flush_menu(ff7_graphics_object *graphics_object, ff7_game_obj *game_object);
int universal_buttons_submit_chocobo_quad(chocobo_ui_quad *quad);
void universal_buttons_flush_chocobo(ff7_game_obj *game_object);

bool universal_buttons_parse_field_prompt(const byte *buffer, int *button, int *byte_count);
int universal_buttons_draw_field_prompt(int button, int x, int y, float z, bool line_start = true);
int universal_buttons_draw_menu_prompt(int button, int x, int y, float z, bool line_start = true);
int universal_buttons_draw_psx_prompt(int button, int x, int y, float z, int size);
int universal_buttons_draw_field_jp_control(int control, int x, int y, float z, bool line_start = true);
int universal_buttons_draw_menu_jp_control(int control, int x, int y, float z, bool line_start = true);
int universal_buttons_field_prompt_width(bool follows_prompt = false, bool precedes_prompt = false, int button = -1, bool line_start = true);
int universal_buttons_jp_control_width(int control, bool line_start = true);
int universal_buttons_draw_config_binding(int x, int y, byte *buffer, byte color, float z);

int universal_buttons_submit_vanilla_prompt(void *caller_frame, int use_alpha, struct graphics_object *graphics_object);