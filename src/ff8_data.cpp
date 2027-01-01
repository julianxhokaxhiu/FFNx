/****************************************************************************/
//    Copyright (C) 2009 Aali132                                            //
//    Copyright (C) 2018 quantumpencil                                      //
//    Copyright (C) 2018 Maxime Bacoux                                      //
//    Copyright (C) 2020 myst6re                                            //
//    Copyright (C) 2020 Chris Rizzitello                                   //
//    Copyright (C) 2020 John Pritchard                                     //
//    Copyright (C) 2020 Marcin Gomulak                                     //
//    Copyright (C) 2026 Julian Xhokaxhiu                                   //
//                                                                          //
//    This file is part of FFNx                                             //
//                                                                          //
//    FFNx is free software: you can redistribute it and/or modify          //
//    it under the terms of the GNU General Public License as published by  //
//    the Free Software Foundation, either version 3 of the License         //
//                                                                          //
//    FFNx is distributed in the hope that it will be useful,               //
//    but WITHOUT ANY WARRANTY; without even the implied warranty of        //
//    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         //
//    GNU General Public License for more details.                          //
/****************************************************************************/

#include <stdio.h>

#include "ff8_data.h"

#include "ff8.h"
#include "globals.h"
#include "patch.h"
#include "ff8/battle/effects.h"

#include "log.h"

void ff8_set_main_loop(uint32_t driver_mode, uint32_t main_loop)
{
    uint32_t i;

    for (i = 0; i < num_modes; i++)
        if (ff8_modes[i].driver_mode == driver_mode)
            ff8_modes[i].main_loop = main_loop;
}

void ff8_find_externals()
{
    common_externals.winmain = get_relative_call(ff8_externals.start, 0xDB);
    common_externals.create_window = get_relative_call(common_externals.winmain, 0x114);
    common_externals.engine_wndproc = (WNDPROC)get_absolute_value(common_externals.create_window, 0x34);

    ff8_externals.main_entry = get_relative_call(common_externals.winmain, 0x4D);

    if (JP_VERSION)
    {
        ff8_externals.main_entry = get_relative_call(ff8_externals.main_entry, 0x0);
    }

    ff8_externals.archive_path_prefix = (char *)get_absolute_value(ff8_externals.main_entry, 0x2E);
    ff8_externals.archive_path_prefix_menu = (char *)get_absolute_value(ff8_externals.main_entry, 0x3A);
    ff8_externals.manage_time_engine_sub_569971 = get_relative_call(common_externals.winmain, 0x23);
    ff8_externals.enable_rdtsc_sub_40AA00 = (int (*)(int))get_relative_call(ff8_externals.manage_time_engine_sub_569971, 0x21);
    common_externals.get_time = (uint64_t (*)(uint64_t *))get_relative_call(common_externals.winmain, 0x20E);
    ff8_externals.archive_path_prefix_battle = (char *)get_absolute_value(ff8_externals.main_entry, 0x46);
    ff8_externals.archive_path_prefix_field = (char *)get_absolute_value(ff8_externals.main_entry, 0x52);
    ff8_externals.archive_path_prefix_world = (char *)get_absolute_value(ff8_externals.main_entry, 0x5E);
    common_externals.diff_time = (uint64_t (*)(uint64_t *, uint64_t *, uint64_t *))get_relative_call(common_externals.winmain, 0x41E);
    ff8_externals.init_config = get_relative_call(ff8_externals.main_entry, 0x73);
    ff8_externals.pubintro_init = get_absolute_value(ff8_externals.main_entry, 0x158);
    ff8_externals.pubintro_cleanup = get_absolute_value(ff8_externals.main_entry, 0x162);
    ff8_externals.pubintro_enter_main = get_absolute_value(ff8_externals.main_entry, 0x16C);

    if (JP_VERSION)
    {
        ff8_externals.init_config = get_relative_call(ff8_externals.init_config, 0x0);
        ff8_externals.pubintro_init = get_relative_call(ff8_externals.pubintro_init, 0x0);
        ff8_externals.pubintro_cleanup = get_relative_call(ff8_externals.pubintro_cleanup, 0x0);
    }

    ff8_externals.pubintro_cleanup_textures = get_relative_call(ff8_externals.pubintro_cleanup, 0x35);
    ff8_externals.pubintro_cleanup_textures_menu = get_relative_call(ff8_externals.pubintro_cleanup_textures, 0x0);
    ff8_externals.sub_467C00 = get_relative_call(ff8_externals.pubintro_init, 0xB5);
    ff8_externals.input_init = get_relative_call(ff8_externals.pubintro_init, 0xBA);
    ff8_externals.ff8input_cfg_read = get_relative_call(ff8_externals.input_init, 0x5);
    ff8_externals.sub_468810 = get_relative_call(ff8_externals.sub_467C00, 0x59);
    ff8_externals.dinput_get_input_device_capabilities_number_of_buttons = get_relative_call(ff8_externals.sub_467C00, 0xA8);
    ff8_externals.sub_468BD0 = get_relative_call(ff8_externals.sub_468810, 0x5B);
    common_externals.dinput_hack1 = ff8_externals.sub_468BD0 + 0x64;

    ff8_externals.pubintro_exit = get_absolute_value(ff8_externals.main_entry, 0x176);
    ff8_externals.pubintro_main_loop = get_absolute_value(ff8_externals.main_entry, 0x180);
    ff8_externals.credits_enter = get_absolute_value(ff8_externals.pubintro_main_loop, 0x5D);
    ff8_externals.credits_main_loop = get_absolute_value(ff8_externals.pubintro_main_loop, 0x6D);
    ff8_externals.go_to_main_menu_main_loop = get_absolute_value(ff8_externals.credits_main_loop, 0xE2);
    ff8_externals.main_menu_enter = get_absolute_value(ff8_externals.go_to_main_menu_main_loop, 0x19);
    ff8_externals.engine_reset_viewport_sub_4972D0 = get_relative_call(ff8_externals.main_menu_enter, 0xD);
    ff8_externals.main_menu_main_loop = get_absolute_value(ff8_externals.go_to_main_menu_main_loop, 0x2B);

    ff8_set_main_loop(MODE_CREDITS, ff8_externals.credits_main_loop);
    ff8_set_main_loop(MODE_MAIN_MENU, ff8_externals.main_menu_main_loop);

    ff8_externals.config_highres_font_multiplier = (uint32_t *)get_absolute_value(ff8_externals.engine_reset_viewport_sub_4972D0, 0x1);
    ff8_externals.config_use_highres_font = (uint8_t *)get_absolute_value(ff8_externals.init_config, 0x184);
    ff8_externals.config_worldmap_fog_disabled = (uint8_t *)get_absolute_value(ff8_externals.main_entry, 0x1C1);
    ff8_externals.config_worldmap_color_anim_disabled = (uint8_t *)get_absolute_value(ff8_externals.main_entry, 0x1C7);
    ff8_externals.config_worldmap_textured_anim_disabled = (uint8_t *)get_absolute_value(ff8_externals.main_entry, 0x1CC);

    ff8_externals.load_credits_image = get_relative_call(ff8_externals.credits_main_loop, 0xBF);

    ff8_externals.sub_52FE80 = get_relative_call(ff8_externals.load_credits_image, 0xA4);
    ff8_externals.input_fill_keystate = (void (*)())get_relative_call(ff8_externals.sub_52FE80, 0xC8);
    ff8_externals.input_get_keyscan = (int (*)(int, int))get_relative_call(ff8_externals.sub_52FE80, 0xD1);
    ff8_externals.credits_loop_state = (DWORD *)get_absolute_value(ff8_externals.load_credits_image, 0x7);
    ff8_externals.credits_counter = (DWORD *)get_absolute_value(ff8_externals.load_credits_image, 0x59);
    ff8_externals.credits_current_image_global_counter_start = (DWORD *)get_absolute_value(ff8_externals.load_credits_image, 0x1CB);
    ff8_externals.credits_current_step_image = (DWORD *)get_absolute_value(ff8_externals.load_credits_image, 0x1BC);
    ff8_externals.sub_470630 = get_absolute_value(ff8_externals.main_menu_main_loop, 0xE4);
    ff8_externals.main_loop = get_absolute_value(ff8_externals.sub_470630, 0x24);

    ff8_externals.reg_get_data_drive = (uint32_t (*)(char *, DWORD))get_relative_call(ff8_externals.init_config, 0x21);
    ff8_externals.get_disk_number = get_relative_call(ff8_externals.main_loop, 0x1A);
    ff8_externals.disk_data_path = (char *)get_absolute_value(ff8_externals.get_disk_number, 0xF);
    ff8_externals.set_game_paths = (void (*)(int, char *, const char *))get_relative_call(ff8_externals.init_config, 0x3E);
    if (JP_VERSION)
    {
        ff8_externals.set_game_paths = (void (*)(int, char *, const char *))get_relative_call(uint32_t(ff8_externals.set_game_paths), 0x0);
    }
    ff8_externals.app_path = (const char *)get_absolute_value(uint32_t(ff8_externals.set_game_paths), 0x9A);
    ff8_externals.data_drive_path = (const char *)get_absolute_value(uint32_t(ff8_externals.set_game_paths), 0x275);
    ff8_externals.reg_get_midiguid = (int (*)(LPBYTE))get_relative_call(ff8_externals.init_config, 0x48);
    ff8_externals.reg_set_midiguid = (BOOL (*)(const BYTE *))(uint32_t(ff8_externals.reg_get_midiguid) + 0xB0);
    ff8_externals.reg_get_graphics = (int (*)())get_relative_call(ff8_externals.init_config, 0x16B);

    ff8_externals.savemap = (savemap_ff8 *)get_absolute_value(ff8_externals.pubintro_enter_main, 0x9);
    ff8_externals.savemap_field = (savemap_ff8_field_h **)get_absolute_value(ff8_externals.main_loop, 0x21);

    if (JP_VERSION)
    {
        ff8_externals.sm_pc_read = (uint32_t (*)(char *, void *))get_relative_call(ff8_externals.main_loop, 0x9C + 3);
        ff8_externals.cdcheck_main_loop = get_absolute_value(ff8_externals.main_loop, 0xBB + 3);
        common_externals._mode = (WORD *)get_absolute_value(ff8_externals.main_loop, 0x115 + 3);
        ff8_externals.field_main_exit = get_absolute_value(ff8_externals.main_loop, 0x13C + 3);
        ff8_externals.field_main_loop = get_absolute_value(ff8_externals.main_loop, 0x144 + 3);
        common_externals.current_field_id = (WORD *)get_absolute_value(ff8_externals.main_loop, 0x21F + 6);
        ff8_externals.worldmap_enter_main = get_absolute_value(ff8_externals.main_loop, 0x2C0 + 4);
        ff8_externals.worldmap_main_loop = get_absolute_value(ff8_externals.main_loop, 0x2D0 + 4);
        ff8_externals.battle_enter = get_absolute_value(ff8_externals.main_loop, 0x330 + 4);
        ff8_externals.battle_main_loop = get_absolute_value(ff8_externals.main_loop, 0x340 + 4);
        // Search battle sound function to find play/stop midi related methods
        ff8_externals.sm_battle_sound = get_relative_call(ff8_externals.main_loop, 0x487 + 5);
        ff8_externals.swirl_enter = get_absolute_value(ff8_externals.main_loop, 0x493 + 5);
        ff8_externals.swirl_main_loop = get_absolute_value(ff8_externals.main_loop, 0x4A3 + 5);
        ff8_externals.sub_470250 = get_relative_call(ff8_externals.main_loop, 0x6E7 - 15);
    }
    else
    {
        ff8_externals.sm_pc_read = (uint32_t (*)(char *, void *))get_relative_call(ff8_externals.main_loop, 0x9C);
        ff8_externals.cdcheck_main_loop = get_absolute_value(ff8_externals.main_loop, 0xBB);
        common_externals._mode = (WORD *)get_absolute_value(ff8_externals.main_loop, 0x115);
        ff8_externals.field_main_exit = get_absolute_value(ff8_externals.main_loop, 0x13C);
        ff8_externals.field_main_loop = get_absolute_value(ff8_externals.main_loop, 0x144);
        common_externals.current_field_id = (WORD *)get_absolute_value(ff8_externals.main_loop, 0x21F);
        ff8_externals.worldmap_enter_main = get_absolute_value(ff8_externals.main_loop, 0x2C0);
        ff8_externals.worldmap_main_loop = get_absolute_value(ff8_externals.main_loop, 0x2D0);
        ff8_externals.battle_enter = get_absolute_value(ff8_externals.main_loop, 0x330);
        ff8_externals.battle_main_loop = get_absolute_value(ff8_externals.main_loop, 0x340);
        // Search battle sound function to find play/stop midi related methods
        ff8_externals.sm_battle_sound = get_relative_call(ff8_externals.main_loop, 0x487);
        ff8_externals.swirl_enter = get_absolute_value(ff8_externals.main_loop, 0x493);
        ff8_externals.swirl_main_loop = get_absolute_value(ff8_externals.main_loop, 0x4A3);
        ff8_externals.sub_470250 = get_relative_call(ff8_externals.main_loop, 0x6E7);
    }

    ff8_externals.psxvram_texture_pages_free = get_relative_call(ff8_externals.field_main_exit, 0x58);
    ff8_externals.sub_4672C0 = get_relative_call(ff8_externals.psxvram_texture_pages_free, 0x5A);
    ff8_externals.psxvram_texture_page_free = get_relative_call(ff8_externals.psxvram_texture_pages_free, 0x21);
    ff8_externals.psxvram_texture_page_tex_header_free = get_relative_call(ff8_externals.psxvram_texture_page_free, 0x98);
    ff8_externals.engine_set_init_time = get_relative_call(ff8_externals.battle_enter, 0x35);
    ff8_externals.sub_460B60 = get_relative_call(ff8_externals.swirl_enter, 0x9);
    if (FF8_US_VERSION)
    {
        ff8_externals.swirl_viewport_x = reinterpret_cast<int32_t *>(get_absolute_value(ff8_externals.swirl_enter, 0x45));
        ff8_externals.swirl_viewport_y = ff8_externals.swirl_viewport_x + 1;
        ff8_externals.swirl_viewport_width = ff8_externals.swirl_viewport_x - 1;
        ff8_externals.swirl_viewport_height = ff8_externals.swirl_viewport_x - 2;
    }

    common_externals.debug_print2 = get_relative_call(uint32_t(ff8_externals.sm_pc_read), 0x16);
    ff8_externals.moriya_filesystem_open = get_relative_call(uint32_t(ff8_externals.sm_pc_read), 0x21);
    ff8_externals.moriya_filesystem_seek = get_relative_call(uint32_t(ff8_externals.sm_pc_read), 0x77);
    ff8_externals._lseek = (int (*)(int, long, int))get_relative_call(uint32_t(ff8_externals.sm_pc_read), 0x8B);
    ff8_externals._io_fd_number = (unsigned int *)get_absolute_value(uint32_t(ff8_externals._lseek), 0x7);
    ff8_externals._io_known_fds = (int *)get_absolute_value(uint32_t(ff8_externals._lseek), 0x1A);
    ff8_externals._lock_fhandle = (void (*)(int))get_relative_call(uint32_t(ff8_externals._lseek), 0x2A);
    ff8_externals._unlock_fhandle = (int (*)(int))get_relative_call(uint32_t(ff8_externals._lseek), 0x40);
    ff8_externals._lseek_lk = (int (*)(int, long, int))get_relative_call(uint32_t(ff8_externals._lseek), 0x38);
    ff8_externals._errno = (int *(*)())get_relative_call(uint32_t(ff8_externals._lseek), 0x4D);
    ff8_externals.__doserrno = (unsigned long *(*)())get_relative_call(uint32_t(ff8_externals._lseek), 0x58);
    ff8_externals.moriya_filesystem_read = get_relative_call(uint32_t(ff8_externals.sm_pc_read), 0xB7);
    ff8_externals._read = (int (*)(int, void *, unsigned int))get_relative_call(uint32_t(ff8_externals.sm_pc_read), 0xC7);
    ff8_externals._read_lk = (unsigned int (*)(int, LPVOID, DWORD))get_relative_call(uint32_t(ff8_externals._read), 0x38);
    ff8_externals.moriya_filesystem_archives_lookup = get_absolute_value(ff8_externals.moriya_filesystem_open, 0x90);
    ff8_externals.open_and_write_to_archive = get_relative_call(ff8_externals.moriya_filesystem_open, 0x3E1);
    ff8_externals.write_to_archive = get_relative_call(ff8_externals.open_and_write_to_archive, 0x30);
    ff8_externals._write = (int (*)(int, void *, unsigned int))get_relative_call(ff8_externals.write_to_archive, 0x44);
    ff8_externals._write_lk = (int (*)(int, LPVOID, DWORD))get_relative_call(uint32_t(ff8_externals._write), 0x38);
    ff8_externals.moriya_filesystem_close = get_relative_call(uint32_t(ff8_externals.sm_pc_read), 0xDD);
    ff8_externals.read_or_uncompress_fs_data = get_relative_call(ff8_externals.moriya_filesystem_read, 0x5C);
    ff8_externals.lzs_uncompress = get_relative_call(ff8_externals.read_or_uncompress_fs_data, 0x1E6);
    ff8_externals.free_file_container = (void (*)(ff8_file_container *))get_relative_call(ff8_externals.moriya_filesystem_close, 0x1F);
    ff8_externals.sub_archive_get_filename = (void (*)(const char *, char *))get_relative_call(ff8_externals.moriya_filesystem_open, 0x126);
    ff8_externals.temp_fs_path_cache = (char *)get_absolute_value(ff8_externals.moriya_filesystem_open, 0x161);
    ff8_externals.archive_open = (ff8_file_container * (*)(char *, char *, char *)) get_relative_call(ff8_externals.moriya_filesystem_open, 0x27D);
    ff8_externals.archive_open_fi = get_relative_call(uint32_t(ff8_externals.archive_open), 0x27);
    ff8_externals.archive_open_fi_2 = get_relative_call(ff8_externals.archive_open_fi, 0xD);
    ff8_externals.open_read_close_file = (uint8_t *(*)(ff8_file_context *, int, int32_t *, const char *))get_relative_call(ff8_externals.archive_open_fi_2, 0x24);

    ff8_externals.cdcheck_sub_52F9E0 = get_relative_call(ff8_externals.cdcheck_main_loop, 0x95);

    ff8_set_main_loop(MODE_CDCHECK, ff8_externals.cdcheck_main_loop);
    ff8_set_main_loop(MODE_SWIRL, ff8_externals.swirl_main_loop);
    ff8_set_main_loop(MODE_BATTLE, ff8_externals.battle_main_loop);
    ff8_set_main_loop(MODE_FIELD, ff8_externals.field_main_loop);
    ff8_set_main_loop(MODE_WORLDMAP, ff8_externals.worldmap_main_loop);

    ff8_externals.sub_47CCB0 = get_relative_call(ff8_externals.battle_main_loop, 0x1B3);
    ff8_externals.sub_534640 = get_relative_call(ff8_externals.sub_47CCB0, 0xF1);
    ff8_externals.sub_4972A0 = get_relative_call(ff8_externals.sub_534640, 0x51);
    ff8_externals.load_fonts = get_relative_call(ff8_externals.sub_4972A0, 0x16);
    ff8_externals.load_icons = get_relative_call(ff8_externals.sub_4972A0, 0x1F);
    ff8_externals.sub_497F20 = get_relative_call(ff8_externals.pubintro_exit, 0x1D);

    ff8_externals.engine_setviewport_sub_45B4C0 = get_relative_call(ff8_externals.field_main_loop, 0x39);
    ff8_externals.engine_setviewport_sub_41E070 = (void *(*)(int, int, int, int, void *))get_relative_call(ff8_externals.engine_setviewport_sub_45B4C0, 0x6B);
    ff8_externals.dword_B7CE28 = (uint32_t *)get_absolute_value(ff8_externals.engine_setviewport_sub_45B4C0, 0x53);
    ff8_externals.flag_d3d_renderer_related_dword_1CCFD94 = (uint32_t *)get_absolute_value(ff8_externals.engine_setviewport_sub_45B4C0, 0x5D);
    ff8_externals.ssigpu_viewport_x_dword_1CA89D8 = (int32_t *)get_absolute_value(ff8_externals.engine_setviewport_sub_45B4C0, 0x1C);
    ff8_externals.ssigpu_viewport_y_dword_1CA89DC = (int32_t *)get_absolute_value(ff8_externals.engine_setviewport_sub_45B4C0, 0x22);
    ff8_externals.ssigpu_viewport_width_dword_B7CBF8 = (int32_t *)get_absolute_value(ff8_externals.engine_setviewport_sub_45B4C0, 0x28);
    ff8_externals.ssigpu_viewport_height_dword_B7CBFC = (int32_t *)get_absolute_value(ff8_externals.engine_setviewport_sub_45B4C0, 0x2E);
    ff8_externals.current_viewport_x_dword_1A7764C = (int32_t *)get_absolute_value(ff8_externals.worldmap_enter_main, 0x15);
    ff8_externals.current_viewport_y_dword_1A77648 = (int32_t *)get_absolute_value(ff8_externals.worldmap_enter_main, 0x1B);
    ff8_externals.current_viewport_width_dword_1A77654 = (int32_t *)get_absolute_value(ff8_externals.worldmap_enter_main, 0x21);
    ff8_externals.current_viewport_height_dword_1A77650 = (int32_t *)get_absolute_value(ff8_externals.worldmap_enter_main, 0x2B);

    ff8_externals.sub_537F30 = get_relative_call(ff8_externals.sub_534640, 0x2E);
    ff8_externals.sub_5391B0 = get_relative_call(ff8_externals.sub_537F30, 0x58);
    ff8_externals.sub_534560 = get_relative_call(ff8_externals.sub_534640, 0x5B);
    ff8_externals.cardgame_funcs = (uint32_t *)get_absolute_value(ff8_externals.sub_534560, 0x5D);
    ff8_externals.sub_537A30 = get_relative_call(ff8_externals.sub_534560, 0x9E);
    ff8_externals.sub_536C30 = ff8_externals.cardgame_funcs[1];
    ff8_externals.cardgame_func_534340 = ff8_externals.cardgame_funcs[2];
    ff8_externals.cargame_func_535C90 = ff8_externals.cardgame_funcs[3];
    ff8_externals.cardgame_func_534BC0 = (int (*)())ff8_externals.cardgame_funcs[4];
    ff8_externals.sub_536CB0 = get_absolute_value(ff8_externals.sub_536C30, 0x14);
    ff8_externals.card_texts_off_B96968 = (uint8_t **)get_absolute_value(ff8_externals.sub_536CB0, 0x59);
    ff8_externals.sub_536C80 = get_absolute_value(ff8_externals.sub_536C30, 0x25);
    ff8_externals.sub_5366D0 = get_absolute_value(ff8_externals.cargame_func_535C90, 0x42);
    ff8_externals.cardgame_tim_texture_intro = (uint8_t *)get_absolute_value(ff8_externals.sub_536C80, 0x3);
    ff8_externals.cardgame_tim_texture_game = (uint8_t *)get_absolute_value(ff8_externals.sub_5366D0, 0x119);
    ff8_externals.cardgame_tim_texture_cards = (uint8_t *)get_absolute_value(ff8_externals.sub_534640, 0x11B);
    ff8_externals.cardgame_tim_texture_icons = (uint8_t *)get_absolute_value(ff8_externals.sub_534640, 0x125);
    ff8_externals.sub_539500 = get_relative_call(ff8_externals.sub_534640, 0x110);
    ff8_externals.cardgame_tim_texture_font = (uint8_t *)get_absolute_value(ff8_externals.sub_539500, 0x1);
    ff8_externals.is_card_game = (uint32_t *)get_absolute_value(ff8_externals.sub_47CCB0, *(uint32_t *)(ff8_externals.sub_47CCB0 + 0xF2) + 0xF7);
    ff8_externals.cardgame_add_card_to_squall_534840 = get_relative_call((uint32_t)ff8_externals.cardgame_func_534BC0, 0x181);
    ff8_externals.cardgame_sub_536DE0 = get_relative_call(ff8_externals.cardgame_func_534340, 0x2);
    ff8_externals.cardgame_sub_537110 = get_absolute_value(ff8_externals.cardgame_sub_536DE0, 0x15);
    ff8_externals.cardgame_update_card_with_location_5347F0 = get_relative_call(ff8_externals.cardgame_sub_537110, 0xFD);
    ff8_externals.cardgame_sub_535D00 = (int (*)(void *))get_absolute_value(ff8_externals.cargame_func_535C90, 0x19);

    ff8_externals.loc_47D490 = ff8_externals.sub_47CCB0 + 0xDA + 0x4 + *((int32_t *)(ff8_externals.sub_47CCB0 + 0xDA));
    ff8_externals.sub_500870 = get_relative_call(ff8_externals.loc_47D490, 0x85);
    ff8_externals.battle_exit_sub_4868C0 = get_relative_call(ff8_externals.loc_47D490, 0x1F);
    ff8_externals.sub_500C00 = get_relative_call(ff8_externals.sub_500870, 0x31);
    ff8_externals.sub_500CC0 = get_absolute_value(ff8_externals.sub_500C00, 0x9A);
    if (FF8_US_VERSION)
    {
        uint32_t battle_link_task = get_relative_call(ff8_externals.sub_500CC0, 0x11A);
        ff8_externals.battle_link_task_failed_call = battle_link_task + 0x49;
    }
    ff8_externals.sub_506C90 = get_relative_call(ff8_externals.sub_500CC0, 0x7F);
    ff8_externals.sub_506CF0 = get_absolute_value(ff8_externals.sub_506C90, 0x2F);
    ff8_externals.sub_5084B0 = get_relative_call(ff8_externals.sub_506CF0, 0x2A);
    ff8_externals.battle_open_file_wrapper = get_relative_call(ff8_externals.sub_5084B0, 0x1B);
    ff8_externals.battle_open_file = get_relative_call(ff8_externals.battle_open_file_wrapper, 0x14);
    ff8_externals.battle_filenames = (char **)get_absolute_value(ff8_externals.battle_open_file, 0x11);

    ff8_externals.sub_47D890 = get_relative_call(ff8_externals.sub_506CF0, 0x59);
    ff8_externals.sub_505DF0 = get_relative_call(ff8_externals.sub_506CF0, 0xAA);
    ff8_externals.sub_4A94D0 = get_relative_call(ff8_externals.sub_47D890, 0x9);
    ff8_externals.sub_4BCBE0 = get_relative_call(ff8_externals.sub_4A94D0, 0x1E0);
    ff8_externals.battle_menu_draw_inline_command_list_sub_4BCCD0 = get_absolute_value(ff8_externals.sub_4BCBE0, 0x82);
    ff8_externals.battle_draw_window_box_sub_4A7510 = get_relative_call(ff8_externals.battle_menu_draw_inline_command_list_sub_4BCCD0, 0x127);
    ff8_externals.battle_ui_context_dword_1D6D490 = (ff8_battle_ui_context **)get_absolute_value(ff8_externals.battle_draw_window_box_sub_4A7510, 0x2);
    ff8_externals.submit_primitive_with_depth = (uint32_t (*)(int *, uint32_t *, int, int, int, int))get_relative_call(ff8_externals.sub_5391B0, 0xC7);
    ff8_externals.battle_compute_window_scale_rect_sub_4A7440 = (void (*)(int, int16_t *, int16_t *))get_relative_call(ff8_externals.battle_draw_window_box_sub_4A7510, 0x20);
    ff8_externals.battle_emit_relative_draw_area_sub_4A73A0 = (uint32_t *(*)(int *, uint32_t *, int16_t *))get_relative_call(ff8_externals.battle_draw_window_box_sub_4A7510, 0x4F);
    ff8_externals.battle_draw_icon_sub_4B77C0 = (uint32_t *(*)(int *, uint32_t *, int, int, int, uint32_t, int))get_relative_call(ff8_externals.battle_draw_window_box_sub_4A7510, 0xB0);
    ff8_externals.battle_draw_window_background_sub_4B6A60 = (uint32_t *(*)(int *, uint32_t *, int16_t *, uint32_t))get_relative_call(ff8_externals.battle_draw_window_box_sub_4A7510, 0xC8);
    ff8_externals.battle_draw_window_border_sub_4B6A80 = (uint32_t *(*)(int *, uint32_t *, int16_t *, uint32_t, uint32_t))get_relative_call(ff8_externals.battle_draw_window_box_sub_4A7510, 0xDE);
    ff8_externals.battle_register_window_overlap_sub_4B1660 = (void (*)(int16_t *))get_relative_call(ff8_externals.battle_draw_window_box_sub_4A7510, 0x107);
    ff8_externals.battle_emit_full_draw_area_sub_4A7630 = (uint32_t *(*)(int *, uint32_t *))get_relative_call(ff8_externals.battle_menu_draw_inline_command_list_sub_4BCCD0, 0x7E);
    ff8_externals.sub_4B1B00 = get_relative_call(ff8_externals.sub_4A94D0, 0x1E5);
    ff8_externals.sub_4B9A40 = get_relative_call(ff8_externals.sub_4A94D0, 0x245);
    ff8_externals.battle_menu_hud_renderer_sub_4B1740 = get_absolute_value(ff8_externals.sub_4B1B00, 0x64);
    ff8_externals.sub_4B0F10 = get_relative_call(ff8_externals.battle_menu_hud_renderer_sub_4B1740, 0x95);
    ff8_externals.sub_4B0C00 = get_relative_call(ff8_externals.sub_4B0F10, 0x8C);
    ff8_externals.parse_and_render_battle_texts_hud_sub_4B0A90 = get_relative_call(ff8_externals.sub_4B0C00, 0xFE);
    ff8_externals.tdw_malloc_sub_4B98F0 = (void (*)(int *, int **, unsigned int *))(ff8_externals.sub_4B9A40 - 0x150); // This sub is never called if not JP version
    ff8_externals.sub_4C8B10 = get_relative_call(ff8_externals.sub_4BCBE0, 0x8E);
    ff8_externals.battle_pause_sub_4CD140 = get_absolute_value(ff8_externals.sub_4C8B10, 0x3);
    ff8_externals.parse_battle_texts1_sub_4A7250 = get_relative_call(ff8_externals.battle_pause_sub_4CD140, JP_VERSION ? 0x19A : 0x1CE);
    ff8_externals.sub_49B080 = get_relative_call(ff8_externals.parse_battle_texts1_sub_4A7250, JP_VERSION ? 0x26 : 0x20);
    ff8_externals.battle_pause_window_sub_4CD350 = get_relative_call(ff8_externals.battle_pause_sub_4CD140, JP_VERSION ? 0x1F1 : 0x225);
    ff8_externals.battle_pause_window_rect = (int16_t *)get_absolute_value(ff8_externals.battle_pause_window_sub_4CD350, 0x2F);
    ff8_externals.is_alternative_pause_menu = (uint32_t *)get_absolute_value(ff8_externals.battle_pause_window_sub_4CD350, 0x6B);
    ff8_externals.pause_menu_option_state = (uint32_t *)get_absolute_value(ff8_externals.battle_pause_window_sub_4CD350, 0x9C);
    ff8_externals.sub_4A7210 = get_relative_call(ff8_externals.battle_pause_window_sub_4CD350, 0xC3);

    ff8_externals.battle_load_textures_sub_500900 = get_relative_call(ff8_externals.sub_47CCB0, 0x98D);
    ff8_externals.loc_5005A0 = ff8_externals.battle_load_textures_sub_500900 + 0x9D + 0x4 + *((int32_t *)(ff8_externals.battle_load_textures_sub_500900 + 0x9D));
    ff8_externals.battle_upload_texture_to_vram = get_relative_call(ff8_externals.loc_5005A0, 0xD1);
    ff8_externals.copy_psx_vram_part = get_relative_call(ff8_externals.battle_upload_texture_to_vram, 0x8D);

    ff8_externals.fonts = (ff8_font **)get_absolute_value(ff8_externals.load_fonts, JP_VERSION ? 0x17 : 0x16);
    ff8_externals.icons = (ff8_font **)get_absolute_value(ff8_externals.load_icons, FF8_US_VERSION ? 0x36 : 0x2F);
    ff8_externals.sub_417E52 = get_relative_call(ff8_externals.load_icons, FF8_US_VERSION ? 0x241 : 0x226);
    ff8_externals.sub_499C20 = get_relative_call(ff8_externals.load_icons, FF8_US_VERSION ? 0x652 : 0x2F6);

    ff8_externals.get_file_container_sub_51B410 = (ff8_file_container * (*)(const char *)) get_relative_call(ff8_externals.sub_497F20, 0x9E);
    ff8_externals.dword_1D2A284 = (void **)get_absolute_value(ff8_externals.sub_497F20, 0x48);
    ff8_externals.dword_1D2A288 = (uint32_t *)get_absolute_value(ff8_externals.sub_497F20, 0x5B);
    ff8_externals.engine_draw_2D_texture_sub_4980C0 = get_relative_call(ff8_externals.cdcheck_main_loop, 0xE6);
    ff8_externals.graphics_setrendererstate_draw_sub_4178D7 = (void (*)(ff8_graphics_object *, ff8_game_obj *))get_relative_call(ff8_externals.engine_draw_2D_texture_sub_4980C0, 0x19);
    ff8_externals.sub_4B3690 = get_relative_call(ff8_externals.engine_draw_2D_texture_sub_4980C0, JP_VERSION ? 0x230 : 0xCD);
    ff8_externals.sub_4B3710 = get_relative_call(ff8_externals.engine_draw_2D_texture_sub_4980C0 + (JP_VERSION ? 0x250 : 0xF0), 0x7);

    common_externals.assert_malloc = (void *(*)(uint32_t, const char *, uint32_t))get_relative_call(ff8_externals.load_fonts, JP_VERSION ? 0x29 : 0x2A);

    ff8_externals.sub_471F70 = get_relative_call(ff8_externals.field_main_loop, 0x148);
    ff8_externals.field_fade_transition_sub_472990 = get_relative_call(ff8_externals.field_main_loop, 0x19E);
    ff8_externals.update_game_time_sub_4701B0 = get_relative_call(ff8_externals.field_main_loop, 0x119);
    ff8_externals.is_paused_sub_49F510 = (int (*)())get_relative_call(ff8_externals.update_game_time_sub_4701B0, 0x0);
    ff8_externals.sub_45CDD0 = get_relative_call(ff8_externals.field_fade_transition_sub_472990, 0x5C);

    if (JP_VERSION)
    {
        ff8_externals.sub_4767B0 = get_relative_call(ff8_externals.sub_471F70, 0x4FE - 2);
        common_externals.update_field_entities = get_relative_call(ff8_externals.sub_4767B0, 0x14E + 1);
        ff8_externals.ctrl_keyboard_actions = (uint32_t (*)())get_relative_call(ff8_externals.sub_4767B0, 0x156 + 1);
        ff8_externals.sub_4789A0 = get_relative_call(ff8_externals.sub_4767B0, 0x40F + 3);
        ff8_externals.field_shake_sub_4765C0 = get_relative_call(ff8_externals.sub_4767B0, 0x446 + 3);
        ff8_externals.field_scroll_sub_475E60 = get_relative_call(ff8_externals.sub_4767B0, 0x45D + 3);
        ff8_externals.field_fade_sub_47B980 = get_relative_call(ff8_externals.sub_4767B0, 0x920 - 13);
        ff8_externals.sub_472B30 = get_relative_call(ff8_externals.sub_4767B0, 0x4C9 + 3);
        ff8_externals.field_draw_shadows_sub_472F20 = get_relative_call(ff8_externals.sub_4767B0, 0x4F0 + 3);
        ff8_externals.sub_530810 = get_relative_call(ff8_externals.sub_472B30, 0x35D + 7);
        ff8_externals.stop_cdrom = (uint32_t (*)())get_relative_call(ff8_externals.sub_4767B0, 0xB46 - 13);
        ff8_externals.stop_cdrom_field_call = ff8_externals.sub_4767B0 + 0xB46 - 0xD;
        ff8_externals.sub_47CA90 = (char (*)())get_relative_call(ff8_externals.sub_4789A0, 0x674);
    }
    else
    {
        ff8_externals.sub_4767B0 = get_relative_call(ff8_externals.sub_471F70, 0x4FE);
        common_externals.update_field_entities = get_relative_call(ff8_externals.sub_4767B0, 0x14E);
        ff8_externals.ctrl_keyboard_actions = (uint32_t (*)())get_relative_call(ff8_externals.sub_4767B0, 0x156);
        ff8_externals.sub_4789A0 = get_relative_call(ff8_externals.sub_4767B0, 0x40F);
        ff8_externals.field_shake_sub_4765C0 = get_relative_call(ff8_externals.sub_4767B0, 0x446);
        ff8_externals.field_scroll_sub_475E60 = get_relative_call(ff8_externals.sub_4767B0, 0x45D);
        ff8_externals.field_fade_sub_47B980 = get_relative_call(ff8_externals.sub_4767B0, 0x920);
        ff8_externals.sub_472B30 = get_relative_call(ff8_externals.sub_4767B0, 0x4C9);
        ff8_externals.field_draw_shadows_sub_472F20 = get_relative_call(ff8_externals.sub_4767B0, 0x4F0);
        ff8_externals.sub_530810 = get_relative_call(ff8_externals.sub_472B30, 0x35D);
        ff8_externals.stop_cdrom = (uint32_t (*)())get_relative_call(ff8_externals.sub_4767B0, 0xB46);
        ff8_externals.stop_cdrom_field_call = ff8_externals.sub_4767B0 + 0xB46;
        ff8_externals.sub_47CA90 = (char (*)())get_relative_call(ff8_externals.sub_4789A0, 0x68B);
    }

    ff8_externals.field_fade = (ff8_field_fade *)get_absolute_value(ff8_externals.field_fade_sub_47B980, 0x7);

    ff8_externals.sub_533CD0 = get_relative_call(ff8_externals.sub_530810, 0x27B);
    ff8_externals.sub_530C30 = get_relative_call(ff8_externals.sub_533CD0, 0x28E);
    ff8_externals.field_push_mch_vertices_rect_sub_533A90 = (void (*)(int, uint16_t *, int, int))get_relative_call(ff8_externals.sub_530C30, 0x46A);
    ff8_externals.dword_1DC6314 = (int *)get_absolute_value(uint32_t(ff8_externals.field_push_mch_vertices_rect_sub_533A90), 0x43);
    ff8_externals.set_current_triangle_sub_45E160 = (void (*)(int, int, int))get_relative_call(uint32_t(ff8_externals.field_push_mch_vertices_rect_sub_533A90), 0x48);
    ff8_externals.calc_model_triangle_condition_sub_45EE10 = (void (*)())get_relative_call(uint32_t(ff8_externals.field_push_mch_vertices_rect_sub_533A90), 0x4D);
    ff8_externals.calc_model_poly_condition_result_dword_1CA8A70 = (int32_t *)get_absolute_value(uint32_t(ff8_externals.calc_model_triangle_condition_sub_45EE10), 0x50);

    ff8_externals.get_key_state = get_relative_call(uint32_t(ff8_externals.ctrl_keyboard_actions), 0x5);
    ff8_externals.keyboard_state = (byte **)get_absolute_value(ff8_externals.get_key_state, 0x27);

    ff8_externals.sub_533C30 = get_relative_call(ff8_externals.sub_530C30, 0x35A);
    ff8_externals.model_vertices_scale_sub_45FE10 = get_relative_call(ff8_externals.sub_533C30, 0x44);
    ff8_externals.camera_zoom_dword_1CA92E4 = (uint16_t *)get_absolute_value(ff8_externals.model_vertices_scale_sub_45FE10, 0xA);
    ff8_externals.word_1CA92DE = (int16_t *)get_absolute_value(ff8_externals.model_vertices_scale_sub_45FE10, 0x18);
    ff8_externals.dword_1CA8A50 = (int *)get_absolute_value(ff8_externals.model_vertices_scale_sub_45FE10, 0x38);
    ff8_externals.dword_1CA92F8 = (int *)get_absolute_value(ff8_externals.model_vertices_scale_sub_45FE10, 0x4A);
    ff8_externals.dword_1CA8A10 = (int16_t *)(get_absolute_value(ff8_externals.model_vertices_scale_sub_45FE10, 0x6F) - 4);
    ff8_externals.dword_1CA9290 = (int *)get_absolute_value(ff8_externals.model_vertices_scale_sub_45FE10, 0xAB);
    ff8_externals.flt_1CA9234 = (float *)get_absolute_value(ff8_externals.model_vertices_scale_sub_45FE10, 0xB5);
    ff8_externals.dword_1CA8A30 = (int *)get_absolute_value(ff8_externals.model_vertices_scale_sub_45FE10, 0x2B5);

    ff8_externals.battle_trigger_field = uint32_t(ff8_externals.sub_47CA90) + 0x15;
    ff8_externals.field_update_seed_level_52B140 = get_relative_call(common_externals.update_field_entities, 0x120);
    ff8_externals.field_update_rinoa_limit_breaks_52B320 = get_relative_call(common_externals.update_field_entities, 0x183);
    ff8_externals.check_game_is_paused = (int32_t (*)(int32_t))get_relative_call(ff8_externals.field_main_loop, 0x16C);
    ff8_externals.is_game_paused = (DWORD *)get_absolute_value((uint32_t)ff8_externals.check_game_is_paused, 0x78);
    ff8_externals.pause_menu = (int (*)(int))get_relative_call(uint32_t(ff8_externals.check_game_is_paused), 0x88);
    ff8_externals.init_pause_menu = get_relative_call(uint32_t(ff8_externals.check_game_is_paused), 0xE2);
    ff8_externals.pause_menu_window_rect = (int16_t *)get_absolute_value(uint32_t(ff8_externals.pause_menu), 0x1EC);
    ff8_externals.draw_text_sub_4A1020 = (ff8_draw_menu_sprite_texture_infos * (*)(int, ff8_draw_menu_sprite_texture_infos *, int, int, const char *, int)) get_relative_call(uint32_t(ff8_externals.pause_menu), 0x94);
    ff8_externals.pause_menu_with_vibration = (int (*)(int))(ff8_externals.init_pause_menu - 0x290);
    ff8_externals.ff8_draw_icon_or_key1 = get_relative_call(uint32_t(ff8_externals.pause_menu_with_vibration), 0x1CF);
    ff8_externals.get_icon_sp1_data = get_relative_call(ff8_externals.ff8_draw_icon_or_key1, 0x2);
    ff8_externals.draw_controller_or_keyboard_icons = get_relative_call(ff8_externals.ff8_draw_icon_or_key1, 0x40);
    ff8_externals.get_command_key = (uint8_t (*)(int, int, int))get_relative_call(ff8_externals.draw_controller_or_keyboard_icons, 0x31);
    ff8_externals.sub_49BB30 = get_relative_call(ff8_externals.ff8_draw_icon_or_key1, 0xF6);
    ff8_externals.vibration_apply = get_relative_call(uint32_t(ff8_externals.pause_menu_with_vibration), 0xB4);
    ff8_externals.vibration_set_is_enabled = get_relative_call(uint32_t(ff8_externals.pause_menu_with_vibration), 0xF3);
    ff8_externals.vibration_get_is_enabled = get_relative_call(uint32_t(ff8_externals.pause_menu_with_vibration), 0xA9);
    ff8_externals.get_keyon = (int (*)(int, int))get_relative_call(uint32_t(ff8_externals.pause_menu_with_vibration), 0xC9);
    ff8_externals.get_vibration_capability = get_relative_call(uint32_t(ff8_externals.pause_menu_with_vibration), 0xE3);
    ff8_externals.vibrate_data_main = (uint8_t **)get_absolute_value(uint32_t(ff8_externals.pause_menu_with_vibration), 0x261);
    ff8_externals.set_vibration = get_relative_call(uint32_t(ff8_externals.pause_menu_with_vibration), 0x26A);
    ff8_externals.gamepad_states = (ff8_gamepad_state *)(get_absolute_value(ff8_externals.get_vibration_capability, 0xE + 3) - 0xB);
    ff8_externals.vibration_objects = (ff8_vibrate_struc *)get_absolute_value(ff8_externals.set_vibration, 0x2 + 1);
    ff8_externals.vibration_clear_intensity = get_relative_call(ff8_externals.sub_471F70, 0x276);
    ff8_externals.open_battle_vibrate_vib = get_relative_call(ff8_externals.pubintro_exit, 0x18);
    ff8_externals.vibrate_data_battle = (uint8_t **)get_absolute_value(ff8_externals.open_battle_vibrate_vib, 0x6);
    ff8_externals.load_file_in_memory_sub_4B96C0 = get_relative_call(ff8_externals.open_battle_vibrate_vib, 0xA);
    ff8_externals.open_file_menu_sub_4B9530 = (int (*)(void *, char *))get_relative_call(ff8_externals.load_file_in_memory_sub_4B96C0, 0x2C);
    ff8_externals.write_tdw_tmp_sub_4B9640 = (size_t (*)(void *, LPCSTR, size_t))(ff8_externals.load_file_in_memory_sub_4B96C0 - 0x80);

    common_externals.get_movie_frame = get_relative_call(common_externals.update_field_entities, 0x26);

    common_externals.execute_opcode_table = (uint32_t *)get_absolute_value(common_externals.update_field_entities, 0x65A);
    ff8_externals.opcode_pshm_w = common_externals.execute_opcode_table[0x0C];
    ff8_externals.opcode_popm_b = (int (*)(void *, int))common_externals.execute_opcode_table[0x0B];
    ff8_externals.opcode_popm_w = (int (*)(void *, int))common_externals.execute_opcode_table[0x0D];
    ff8_externals.opcode_effectplay2 = common_externals.execute_opcode_table[0x21];
    ff8_externals.opcode_mapjump = common_externals.execute_opcode_table[0x29];
    ff8_externals.opcode_mes = common_externals.execute_opcode_table[0x47];
    ff8_externals.opcode_messync = common_externals.execute_opcode_table[0x48];
    ff8_externals.opcode_ask = common_externals.execute_opcode_table[0x4A];
    ff8_externals.opcode_winclose = common_externals.execute_opcode_table[0x4C];
    ff8_externals.opcode_movie = common_externals.execute_opcode_table[0x4F];
    ff8_externals.opcode_moviesync = common_externals.execute_opcode_table[0x50];
    ff8_externals.opcode_spuready = common_externals.execute_opcode_table[0x56];
    ff8_externals.opcode_show = common_externals.execute_opcode_table[0x60];
    ff8_externals.opcode_amesw = common_externals.execute_opcode_table[0x64];
    ff8_externals.opcode_ames = common_externals.execute_opcode_table[0x65];
    ff8_externals.opcode_battle = common_externals.execute_opcode_table[0x69];
    ff8_externals.opcode_keyon = (int (*)(void *))common_externals.execute_opcode_table[0x6E];
    ff8_externals.opcode_aask = common_externals.execute_opcode_table[0x6F];
    ff8_externals.opcode_setvibrate = common_externals.execute_opcode_table[0xA1];
    ff8_externals.opcode_movieready = common_externals.execute_opcode_table[0xA3];
    ff8_externals.opcode_musicload = common_externals.execute_opcode_table[0xB5];
    ff8_externals.opcode_crossmusic = common_externals.execute_opcode_table[0xBA];
    ff8_externals.opcode_dualmusic = common_externals.execute_opcode_table[0xBB];
    ff8_externals.opcode_musicvoltrans = common_externals.execute_opcode_table[0xC1];
    ff8_externals.opcode_musicvolfade = common_externals.execute_opcode_table[0xC2];
    ff8_externals.opcode_mesmode = common_externals.execute_opcode_table[0x106];
    ff8_externals.opcode_ramesw = common_externals.execute_opcode_table[0x116];
    ff8_externals.opcode_menuname = common_externals.execute_opcode_table[0x129];
    ff8_externals.opcode_choicemusic = common_externals.execute_opcode_table[0x135];
    ff8_externals.opcode_drawpoint = common_externals.execute_opcode_table[0x137];
    ff8_externals.opcode_cardgame = (int (*)(int))common_externals.execute_opcode_table[0x13A];
    ff8_externals.opcode_killbar = (int (*)(ff8_field_state_common *))common_externals.execute_opcode_table[0x13D];
    ff8_externals.opcode_musicskip = common_externals.execute_opcode_table[0x144];
    ff8_externals.opcode_musicvolsync = common_externals.execute_opcode_table[0x149];
    ff8_externals.opcode_getmusicoffset = common_externals.execute_opcode_table[0x16F];
    ff8_externals.opcode_tuto = common_externals.execute_opcode_table[0x177];
    ff8_externals.opcode_addgil = (int (*)(void *))common_externals.execute_opcode_table[0x151];
    ff8_externals.opcode_addseedlevel = (int (*)(void *))common_externals.execute_opcode_table[0x153];

    ff8_externals.cardgame_deck_id_1DCD7AD = (uint8_t *)get_absolute_value((uint32_t)ff8_externals.opcode_cardgame, 0xAE);
    ff8_externals.vibrate_data_field = (uint8_t *)get_absolute_value(ff8_externals.opcode_setvibrate, 0x27);
    ff8_externals.current_tutorial_id = (BYTE *)get_absolute_value(ff8_externals.opcode_tuto, 0x2A);
    ff8_externals.field_keys_pressed = (uint32_t *)get_absolute_value(uint32_t(ff8_externals.opcode_keyon), 0x7);

    common_externals.cross_fade_midi = get_relative_call(ff8_externals.opcode_crossmusic, 0x5C);
    ff8_externals.music_load = get_relative_call(ff8_externals.opcode_musicload, 0x8C);

    common_externals.prepare_movie = get_relative_call(ff8_externals.opcode_movieready, 0x99);
    common_externals.release_movie_objects = get_relative_call(common_externals.prepare_movie, 0x19E);
    common_externals.start_movie = get_relative_call(ff8_externals.opcode_movie, 0xC3);
    common_externals.update_movie_sample = get_relative_call(common_externals.start_movie, 0x74);
    ff8_externals.draw_movie_frame = get_relative_call(ff8_externals.opcode_moviesync, 0x1C);
    common_externals.stop_movie = get_relative_call(common_externals.update_movie_sample, 0x3E2);
    ff8_externals.movie_object = (ff8_movie_obj *)get_absolute_value(common_externals.prepare_movie, 0xDB);
    ff8_externals.disc_pak_filenames = (char **)get_absolute_value(common_externals.prepare_movie, 0xB2);
    ff8_externals.disc_pak_offsets = (pak_pointers_entry **)get_absolute_value(common_externals.prepare_movie, 0x20D);

    ff8_externals.opcode_drawpoint_sub_4A0850 = (int (*)(int, int))get_relative_call(ff8_externals.opcode_drawpoint, 0x6B7);
    ff8_externals.drawpoint_messages = get_absolute_value(ff8_externals.opcode_drawpoint, 0xD6);
    ff8_externals.sub_4A0EC0 = get_relative_call(ff8_externals.opcode_drawpoint, 0x110);
    ff8_externals.font_text_size_calculation_sub_4A0D10 = get_relative_call(ff8_externals.sub_4A0EC0, 0xB);
    ff8_externals.word_B86D84 = (uint16_t *)get_absolute_value(ff8_externals.font_text_size_calculation_sub_4A0D10, 0x59);
    ff8_externals.sub_4A2DF0 = get_relative_call(ff8_externals.font_text_size_calculation_sub_4A0D10, 0x6F);
    ff8_externals.sub_4B73F0 = get_relative_call(ff8_externals.font_text_size_calculation_sub_4A0D10, 0x9B);
    ff8_externals.enable_gf_sub_47E480 = get_relative_call(common_externals.execute_opcode_table[0x129], 0x6E);

    ff8_externals.dword_1DCB340 = (void **)get_absolute_value(ff8_externals.opcode_show, 0x2D);

    common_externals.debug_print = get_relative_call(common_externals.update_movie_sample, 0x141);

    ff8_externals._load_texture = get_relative_call(ff8_externals.load_fonts, JP_VERSION ? 0x31B : 0x197);
    ff8_externals.free_graphics_object = (void (*)(ff8_graphics_object *))get_relative_call(ff8_externals._load_texture, 0x59A);
    ff8_externals.sub_4076B6 = get_relative_call(ff8_externals._load_texture, 0x16D);
    ff8_externals.sub_41AC34 = get_relative_call(ff8_externals.sub_4076B6, 0x46);
    ff8_externals.load_texture_data = get_relative_call(ff8_externals.sub_41AC34, 0x168);
    common_externals.load_tex_file = get_relative_call(ff8_externals.load_texture_data, 0x103);
    common_externals.create_tex_header = (tex_header * (*)()) get_relative_call(common_externals.load_tex_file, 0xD);
    common_externals.assert_calloc = (void *(*)(uint32_t, uint32_t, const char *, uint32_t))get_relative_call((uint32_t)common_externals.create_tex_header, 0x15);
    common_externals.open_file = get_relative_call(common_externals.load_tex_file, 0x27);
    common_externals.read_file = get_relative_call(common_externals.load_tex_file, 0x49);
    common_externals.alloc_read_file = (void *(*)(uint32_t, uint32_t, struct file *))get_relative_call(common_externals.load_tex_file, 0xB3);
    common_externals.close_file = get_relative_call(common_externals.load_tex_file, 0x15B);
    ff8_externals._close = (int (*)(int))get_relative_call(common_externals.close_file, 0x86);
    ff8_externals._close_lk = (int (*)(int))get_relative_call(uint32_t(ff8_externals._close), 0x30);
    common_externals.destroy_tex = (void (*)(tex_header *))get_relative_call(common_externals.load_tex_file, 0x16D);
    common_externals.destroy_tex_header = get_relative_call((uint32_t)common_externals.destroy_tex, 0x78);
    common_externals.assert_free = (void *(*)(void *, const char *, uint32_t))get_relative_call(common_externals.destroy_tex_header, 0x21);
    common_externals.get_game_object = (game_obj * (*)()) get_relative_call((uint32_t)common_externals.destroy_tex, 0x6);

    ff8_externals.fs_archive_search_filename = (int (*)(const char *, ff8_file_fi_infos *, const ff8_file_container *))get_relative_call(common_externals.open_file, 0x28D);
    ff8_externals.ff8_fs_archive_search_filename2 = (int (*)(const char *, ff8_file_fi_infos *, const ff8_file_container *))get_relative_call(uint32_t(ff8_externals.fs_archive_search_filename), 0x10);
    ff8_externals.fs_archive_get_fl_filepath = (char *(*)(int, const ff8_file_fl *))get_relative_call(uint32_t(ff8_externals.ff8_fs_archive_search_filename2), 0x40);
    ff8_externals._open = get_relative_call(common_externals.open_file, 0x2CE);
    ff8_externals._sopen = (int (*)(const char *, int, int, ...))get_relative_call(ff8_externals._open, 0xE);
    ff8_externals.fopen = get_relative_call(ff8_externals.ff8input_cfg_read, 0x33);
    ff8_externals._fsopen = (FILE * (*)(const char *, const char *, int)) get_relative_call(ff8_externals.fopen, 0xA);
    ff8_externals.strcpy_with_malloc = (char *(*)(const char *))get_relative_call(common_externals.open_file, 0x2F2);

    ff8_externals.dd_d3d_start = get_relative_call(ff8_externals.pubintro_init, 0x75);
    ff8_externals.create_d3d_gfx_driver = get_relative_call(ff8_externals.dd_d3d_start, 0x88);
    ff8_externals.d3d_init = get_absolute_value(ff8_externals.create_d3d_gfx_driver, 0x1B);
    ff8_externals.sub_40BFEB = get_absolute_value(ff8_externals.d3d_init, 0x1370);
    common_externals.create_texture_format = (struct texture_format * (*)()) get_relative_call(ff8_externals.sub_40BFEB, 0x2B);

    ff8_externals.tim2tex = get_relative_call(ff8_externals.sub_41AC34, 0xFC);
    ff8_externals.sub_41BC76 = get_relative_call(ff8_externals.tim2tex, 0x72);
    common_externals.make_pixelformat = (void (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, struct texture_format *))get_relative_call(ff8_externals.sub_41BC76, 0x102);

    common_externals.add_texture_format = (void (*)(struct texture_format *, game_obj *))get_relative_call(ff8_externals.sub_40BFEB, 0xBF);

    ff8_externals.d3d_load_texture = get_absolute_value(ff8_externals.create_d3d_gfx_driver, 0x9D);
    common_externals.create_texture_set = (texture_set * (*)()) get_relative_call(ff8_externals.d3d_load_texture, 0x6B);

    common_externals.create_palette_for_tex = (palette * (*)(uint32_t, tex_header *, texture_set *)) get_relative_call(ff8_externals.d3d_load_texture, 0x316);

    ff8_externals.movie_hack1 = common_externals.update_movie_sample + 0xA5;
    ff8_externals.movie_hack2 = common_externals.update_movie_sample + 0x1DF;

    ff8_externals.sub_559910 = get_relative_call(ff8_externals.swirl_main_loop, 0x1A);

    ff8_externals.swirl_wipe_init = get_relative_call(ff8_externals.swirl_enter, 0x127);
    ff8_externals.swirl_wipe_draw = get_relative_call(ff8_externals.sub_559910, 0xC6);
    const uint32_t swirl_zoom = get_relative_call(ff8_externals.sub_559910, 0x98);
    ff8_externals.swirl_allocate_quads = get_relative_call(swirl_zoom, 0xA6);

    const uint32_t swirl_transition = get_relative_call(ff8_externals.swirl_main_loop, 0x28);
    ff8_externals.swirl_zoom_transition = get_relative_call(swirl_transition, 0xC1);
    ff8_externals.nvidia_half_pixel_fix_double = get_absolute_value(ff8_externals.swirl_zoom_transition, 0x3E);
    ff8_externals.nvidia_half_pixel_fix_float = get_absolute_value(ff8_externals.swirl_zoom_transition, 0xAC);

    ff8_externals.swirl_sub_56D1D0 = get_relative_call(ff8_externals.battle_main_loop, 0x285);
    ff8_externals.swirl_sub_56D390 = get_relative_call(ff8_externals.swirl_sub_56D1D0, 0x2A);
    ff8_externals.swirl_texture1 = (ff8_graphics_object **)get_absolute_value(ff8_externals.swirl_sub_56D1D0, 0x1);

    ff8_externals.sub_45D610 = get_relative_call(ff8_externals.sub_52FE80, 0x90);
    ff8_externals.sub_45D080 = get_relative_call(ff8_externals.sub_45D610, 0x5);
    ff8_externals.sub_464BD0 = get_relative_call(ff8_externals.sub_45D080, 0x208);
    ff8_externals.sub_4653B0 = get_relative_call(ff8_externals.sub_464BD0, 0x79);
    ff8_externals.sub_465720 = get_relative_call(ff8_externals.sub_464BD0, 0xAF);

    ff8_externals.ssigpu_callbacks_1 = (uint32_t *)get_absolute_value(ff8_externals.sub_45D080, 0x21E);
    ff8_externals.ssigpu_callbacks_2 = (uint32_t *)get_absolute_value(ff8_externals.sub_45D080, 0x122);
    ff8_externals.ssigpu_callbacks_3 = (uint32_t *)get_absolute_value(ff8_externals.sub_45D080, 0x239);
    ff8_externals.ssigpu_packet_in_pixels_dword_1CA89FC = (uint32_t *)get_absolute_value(ff8_externals.sub_45D080, 0xC3);
    ff8_externals.ssigpu_set_texture_window_sub_45BC60 = (void (*)(ssigpu_texture_window_packet *))get_relative_call(ff8_externals.ssigpu_callbacks_1[0xE2], 0x5);
    ff8_externals.sub_461E00 = ff8_externals.ssigpu_callbacks_1[52];
    ff8_externals.sub_461220 = get_relative_call(ff8_externals.sub_461E00, 0x50);
    ff8_externals.sub_4617F0 = ff8_externals.ssigpu_callbacks_1[0x24];
    ff8_externals.sub_461A90 = ff8_externals.ssigpu_callbacks_1[0x2C];
    ff8_externals.sub_461460 = get_relative_call(ff8_externals.sub_461A90, 0x5F);
    ff8_externals.ssigpu_nodes = get_absolute_value(uint32_t(ff8_externals.submit_primitive_with_depth), 0x9);
    ff8_externals.ssigpu_next_node = get_absolute_value(uint32_t(ff8_externals.submit_primitive_with_depth), 0x1);
    ff8_externals.ssigpu_current_node = get_absolute_value(ff8_externals.sub_461220, 0x5);
    ff8_externals.ssigpu_bucket_depth_weight = reinterpret_cast<float *>(get_absolute_value(ff8_externals.sub_460B60, 0x32));
    ff8_externals.ssigpu_packet_scale = reinterpret_cast<float *>(get_absolute_value(ff8_externals.sub_4617F0, 0x180));
    ff8_externals.dword_1CA8848 = get_absolute_value(ff8_externals.sub_461E00, 0x56);
    ff8_externals.sub_462AD0 = get_relative_call(ff8_externals.ssigpu_callbacks_1[116], 0x13);
    ff8_externals.sub_462DF0 = get_relative_call(ff8_externals.sub_462AD0, 0x62);
    ff8_externals.ssigpu_tx_select_2_sub_465CE0 = get_relative_call(ff8_externals.sub_462DF0, 0x33);
    ff8_externals.sub_464F70 = (int (*)(struc_50 *, texture_page *, int, int, int, int, int, int, int, uint8_t *))get_relative_call(ff8_externals.ssigpu_tx_select_2_sub_465CE0, 0x281);
    ff8_externals.find_texture_format_sub_419410 = get_relative_call(uint32_t(ff8_externals.sub_464F70), 0x17B);
    ff8_externals.match_texture_format_sub_4199BB = get_absolute_value(ff8_externals.find_texture_format_sub_419410, 0x204);
    ff8_externals.read_vram_1 = (void (*)(uint8_t *, int, uint8_t *, int, signed int, int, int))get_relative_call(uint32_t(ff8_externals.sub_464F70), 0x2C5);
    ff8_externals.sub_464DB0 = get_relative_call(ff8_externals.ssigpu_tx_select_2_sub_465CE0, 0x2CF);
    ff8_externals.write_palette_texture_set_sub_466190 = get_relative_call(ff8_externals.ssigpu_tx_select_2_sub_465CE0, 0x315);
    ff8_externals.read_vram_palette_sub_467370 = get_relative_call(ff8_externals.write_palette_texture_set_sub_466190, 0x2C);
    ff8_externals.write_palette_to_driver_sub_467310 = get_relative_call(ff8_externals.write_palette_texture_set_sub_466190, 0x7E);
    ff8_externals.read_vram_2_paletted = (void (*)(uint8_t *, int, uint8_t *, int, signed int, int, int, uint16_t *))get_relative_call(ff8_externals.sub_464DB0, 0xEC);
    ff8_externals.sub_4649A0 = get_relative_call(ff8_externals.ssigpu_callbacks_2[100], 0x33);
    ff8_externals.read_vram_3_paletted = (void (*)(uint8_t *, uint8_t *, signed int, int, int, uint16_t *))get_relative_call(ff8_externals.sub_4649A0, 0x13F);

    ff8_externals.sprite_viewport = (sprite_viewport *)get_absolute_value(ff8_externals.sub_4972A0, 0xB);
    ff8_externals.menu_viewport = (sprite_viewport *)get_absolute_value(ff8_externals.engine_reset_viewport_sub_4972D0, 0xB);

    ff8_externals.sub_497380 = get_relative_call(ff8_externals.main_menu_main_loop, 0xAA);
    ff8_externals.sub_4B3410 = get_relative_call(ff8_externals.sub_497380, 0xAC);
    ff8_externals.sub_4B3310 = get_relative_call(ff8_externals.sub_497380, 0xD3);
    ff8_externals.sub_4B3140 = get_relative_call(ff8_externals.sub_4B3310, 0xC8);
    ff8_externals.sub_4BDB30 = get_relative_call(ff8_externals.sub_4B3140, 0x4);
    ff8_externals.menu_callbacks = (ff8_menu_callback *)get_absolute_value(ff8_externals.sub_4BDB30, 0x11);
    ff8_externals.menu_use_items_sub_4F81F0 = (char (*)(int))get_absolute_value(uint32_t(ff8_externals.menu_callbacks[2].func), 0x8);
    ff8_externals.menu_cards_render = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[7].func), 0x5);
    ff8_externals.sub_534AD0 = get_relative_call(ff8_externals.menu_cards_render, 0x76);
    ff8_externals.card_locations_off_B96500 = (uint8_t **)get_absolute_value(ff8_externals.sub_534AD0, 0x6C);
    ff8_externals.card_texts_off_B96504 = (uint8_t **)get_absolute_value(ff8_externals.sub_534AD0, 0xB1);
    ff8_externals.sub_4EFC00 = get_relative_call(ff8_externals.menu_cards_render, 0x2B6);
    ff8_externals.sub_4EFCD0 = get_absolute_value(ff8_externals.sub_4EFC00, 0xB0);
    ff8_externals.menu_config_render = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[8].func), 0x3);
    ff8_externals.menu_config_render_submenu = get_relative_call(ff8_externals.menu_config_render, 0x101);
    ff8_externals.menu_config_controller = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[8].func), 0x8);
    ff8_externals.menu_play_sound_sub_4B92A0 = (void (*)(int))get_relative_call(ff8_externals.menu_config_controller, 0x16B);
    ff8_externals.menu_config_input_desc = (ff8_menu_config_input *)get_absolute_value(uint32_t(ff8_externals.menu_callbacks[8].func), 0x39);
    ff8_externals.menu_config_input_desc_keymap = (ff8_menu_config_input_keymap *)get_absolute_value(uint32_t(ff8_externals.menu_callbacks[8].func), 0x110);
    ff8_externals.menu_config_input_count = (uint16_t *)get_absolute_value(uint32_t(ff8_externals.menu_callbacks[8].func), 0x18);
    ff8_externals.menu_config_render_list_sub_4EEB70 = get_relative_call(ff8_externals.menu_config_render, 0x125);
    ff8_externals.get_text_width_sub_4A0F80 = (int (*)(const char *))get_relative_call(ff8_externals.menu_config_render, 0x7F);
    ff8_externals.menu_shop_sub_4EBE40 = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[11].func), 0x39);
    ff8_externals.menu_shop_render_sub_4ED1B0 = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[11].func), 0x34);
    ff8_externals.menu_shop_draw_owned_sub_4ED5B0 = get_relative_call(ff8_externals.menu_shop_render_sub_4ED1B0, JP_VERSION ? 0x295 : 0x241);
    ff8_externals.menu_shop_draw_items_sub_4ED6B0 = get_relative_call(ff8_externals.menu_shop_render_sub_4ED1B0, JP_VERSION ? 0x2BF : 0x26B);
    ff8_externals.menu_junkshop_sub_4EA890 = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[12].func), 0x10);
    ff8_externals.menu_name_selection_render_sub_4E7170 = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[15].func), 0x3);
    ff8_externals.menu_name_selection_controller_sub_4E6990 = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[15].func), 0x8);
    ff8_externals.sub_4BD690 = get_relative_call(ff8_externals.menu_name_selection_controller_sub_4E6990, 0xF);
    ff8_externals.sub_495EF0 = get_relative_call(ff8_externals.menu_name_selection_controller_sub_4E6990, JP_VERSION ? 0x45C : 0x601);
    ff8_externals.sub_4BE610 = get_relative_call(ff8_externals.menu_name_selection_controller_sub_4E6990, JP_VERSION ? 0x487 : 0x6BA);
    ff8_externals.sub_4BDAC0 = get_relative_call(ff8_externals.menu_name_selection_controller_sub_4E6990, JP_VERSION ? 0x48F : 0x6C2);
    ff8_externals.sub_4E7470 = get_relative_call(ff8_externals.menu_name_selection_render_sub_4E7170, 0x286);
    ff8_externals.sub_4BDD60 = get_relative_call(ff8_externals.sub_4E7470, JP_VERSION ? 0xF1 : 0xD4);
    ff8_externals.main_menu_render_sub_4E5550 = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[16].func), 0x3);
    ff8_externals.main_menu_controller = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[16].func), 0x8);
    ff8_externals.sub_4C2FF0 = get_relative_call(uint32_t(ff8_externals.menu_callbacks[16].func), 0x2B);
    ff8_externals.menu_23_render_sub_4D58A0 = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[23].func), 0x3);
    ff8_externals.font_parse_and_render_menu_2_sub_4A1200 = get_relative_call(ff8_externals.menu_23_render_sub_4D58A0, 0x46);
    ff8_externals.sub_403E00 = get_relative_call(ff8_externals.font_parse_and_render_menu_2_sub_4A1200, 0x11);
    ff8_externals.menu_23_controller_sub_4D4D30 = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[23].func), 0x8);
    ff8_externals.menu_chocobo_world_controller = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[27].func), 0xB);
    ff8_externals.create_save_file_sub_4C6E50 = get_relative_call(ff8_externals.main_menu_controller, JP_VERSION ? 0x1004 : 0xF8D);
    ff8_externals.create_save_chocobo_world_file_sub_4C6620 = get_relative_call(ff8_externals.menu_chocobo_world_controller, 0x9F6);
    ff8_externals.add_item_to_player_sub_47ED00 = (int (*)(int, char))get_relative_call(ff8_externals.menu_chocobo_world_controller, JP_VERSION ? 0x17FE : 0x1814);
    ff8_externals.menu_chocobo_sub_4FF8F0 = (void (*)())get_relative_call(ff8_externals.menu_chocobo_world_controller, JP_VERSION ? 0x13BA : 0x13D0);
    ff8_externals.update_seed_exp_4C30E0 = (void (*)(int))get_relative_call(ff8_externals.menu_23_controller_sub_4D4D30, JP_VERSION ? 0x929 : 0x928);
    ff8_externals.menu_shop_update_gil_and_items_4EB9F0 = (void (*)(int))get_relative_call(ff8_externals.menu_shop_sub_4EBE40, 0x4E4);
    ff8_externals.sub_4ABC40 = (int (*)(int, int))get_relative_call(ff8_externals.menu_junkshop_sub_4EA890, JP_VERSION ? 0x5F0 : 0x5C1);
    ff8_externals.sub_4EA770 = (int (*)(int, uint32_t))get_relative_call(ff8_externals.menu_junkshop_sub_4EA890, JP_VERSION ? 0x63A : 0x60B);
    ff8_externals.get_text_data = get_relative_call(ff8_externals.main_menu_render_sub_4E5550, 0x203);
    ff8_externals.menu_draw_text_sub_4BDE30 = get_relative_call(ff8_externals.main_menu_render_sub_4E5550, 0x213);
    ff8_externals.word_1D77148 = get_absolute_value(ff8_externals.menu_draw_text_sub_4BDE30, 0x1A);
    ff8_externals.word_1D76AC6 = get_absolute_value(ff8_externals.menu_draw_text_sub_4BDE30, 0x29);
    ff8_externals.render_save_entry_sub_4E6020 = get_relative_call(ff8_externals.main_menu_render_sub_4E5550, 0x528);
    ff8_externals.draw_icons_sub_49F850 = get_relative_call(ff8_externals.render_save_entry_sub_4E6020, JP_VERSION ? 0xC2 : 0xC3);
    ff8_externals.dword_1D2B100 = (uint32_t *)get_absolute_value(ff8_externals.draw_icons_sub_49F850, 0x7);
    ff8_externals.sub_4BE100 = get_relative_call(ff8_externals.sub_4B3410, 0x37);
    ff8_externals.sub_4BE4D0 = get_relative_call(ff8_externals.sub_4B3410, 0x68);
    ff8_externals.sub_4BECC0 = get_relative_call(ff8_externals.sub_4BE4D0, 0x39);
    ff8_externals.get_character_width = (uint32_t (*)(uint32_t))get_relative_call(ff8_externals.menu_draw_text_sub_4BDE30, JP_VERSION ? 0x1E1 : 0x1D0);
    ff8_externals.sub_49C910 = get_relative_call(ff8_externals.menu_draw_text_sub_4BDE30, JP_VERSION ? 0x1CF : 0x1BE);
    ff8_externals.sub_49D6F0 = get_relative_call(ff8_externals.sub_49C910, JP_VERSION ? 0x47 : 0xB);
    ff8_externals.menu_4_render_sub_4D3A60 = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[4].func), 0xC);
    ff8_externals.menu_4_controller_sub_4D2A00 = get_absolute_value(uint32_t(ff8_externals.menu_callbacks[4].func), 0x11);
    ff8_externals.sub_4D41B0 = get_relative_call(ff8_externals.menu_4_render_sub_4D3A60, 0x2D4);
    ff8_externals.sub_4D3E40 = get_relative_call(ff8_externals.menu_4_render_sub_4D3A60, 0x355);
    ff8_externals.sub_4BD6E0 = get_relative_call(ff8_externals.menu_4_controller_sub_4D2A00, 0x101);
    ff8_externals.sub_4BF490 = get_relative_call(ff8_externals.sub_4D41B0, 0xB4);
    ff8_externals.sub_4A3530 = get_relative_call(ff8_externals.sub_4BF490, 0x43);
    ff8_externals.sub_4A3400 = get_relative_call(ff8_externals.sub_4A3530, 0x32);
    ff8_externals.sub_4B87A0 = get_relative_call(ff8_externals.sub_4A3400, 0x21);
    ff8_externals.sub_49C5F0 = get_relative_call(ff8_externals.sub_4A3400, JP_VERSION ? 0xC0 : 0xB5);
    ff8_externals.sub_49AB80 = get_relative_call(ff8_externals.sub_537A30, 0x51);
    ff8_externals.sub_56EC80 = get_relative_call(ff8_externals.sub_537A30, 0x5F);
    ff8_externals.sub_56F5E0 = get_absolute_value(ff8_externals.sub_56EC80, 0x25D);
    ff8_externals.dword_209D070 = get_absolute_value(ff8_externals.sub_56F5E0, 0x14);
    ff8_externals.byte_209CFD8 = get_absolute_value(ff8_externals.sub_56F5E0, 0x2D);
    ff8_externals.dword_209D048 = get_absolute_value(ff8_externals.sub_56F5E0, JP_VERSION ? 0x42 : 0x45);
    ff8_externals.dword_209D058 = get_absolute_value(ff8_externals.sub_56F5E0, JP_VERSION ? 0x5D : 0x5A);
    ff8_externals.sub_534950 = get_relative_call(ff8_externals.sub_56F5E0, JP_VERSION ? 0x34 : 0x36);
    ff8_externals.ff8input_cfg_reset = get_relative_call(ff8_externals.menu_config_controller, 0x185);
    ff8_externals.menu_data_1D76A9C = (uint32_t *)get_absolute_value(ff8_externals.menu_shop_sub_4EBE40, 0xE);
    ff8_externals.menu_shop_staged_items_1D8D058 = std::span((uint8_t *)get_absolute_value(ff8_externals.menu_shop_sub_4EBE40, 0x1C3), 200);
    ff8_externals.sub_4DA230 = get_relative_call(uint32_t(ff8_externals.menu_callbacks[17].func), 0x13);
    ff8_externals.menu_junction_render = get_absolute_value(ff8_externals.sub_4DA230, 0x6);
    ff8_externals.menu_junction_controller = get_absolute_value(ff8_externals.sub_4DA230, 0xB);
    ff8_externals.sub_4C0020 = get_relative_call(ff8_externals.menu_junction_render, 0xB2);
    ff8_externals.sub_4E1A90 = get_relative_call(ff8_externals.menu_junction_render, JP_VERSION ? 0xA00 : 0x9FC);
    ff8_externals.sub_4E2B50 = get_relative_call(ff8_externals.menu_junction_render, JP_VERSION ? 0xA59 : 0xA55);
    ff8_externals.sub_4C08D0 = get_relative_call(ff8_externals.sub_4E2B50, 0x8D);
    ff8_externals.sub_4BF520 = get_relative_call(ff8_externals.sub_4C08D0, 0x3C);
    ff8_externals.menu_calc_font_size_sub_4BFFC0 = get_relative_call(ff8_externals.menu_junction_controller, 0x3DA);

    ff8_externals.open_lzs_image = get_relative_call(ff8_externals.load_credits_image, 0x27);
    ff8_externals.credits_open_file = (uint32_t (*)(char *, char *))get_relative_call(ff8_externals.open_lzs_image, 0x72);
    ff8_externals.upload_psx_vram = get_relative_call(ff8_externals.open_lzs_image, 0xB9);
    ff8_externals.psxvram_buffer = (uint8_t *)get_absolute_value(ff8_externals.upload_psx_vram, 0x34);
    ff8_externals.sub_464850 = (void (*)(uint32_t, uint32_t, uint32_t, uint32_t))get_relative_call(ff8_externals.upload_psx_vram, 0x8A);

    ff8_externals.psx_texture_pages = (struc_51 *)get_absolute_value(ff8_externals.sub_464BD0, 0x10);

    ff8_externals.read_field_data = get_relative_call(ff8_externals.sub_471F70, 0x23A);
    ff8_externals.upload_mim_file = get_relative_call(ff8_externals.read_field_data, JP_VERSION ? 0x723 : 0x729);
    ff8_externals.upload_pmp_file = get_relative_call(ff8_externals.read_field_data, JP_VERSION ? 0x80C : 0x812);
    ff8_externals.field_filename_concat_extension = get_relative_call(ff8_externals.read_field_data, 0x84);
    ff8_externals.field_filename = (char *)get_absolute_value(ff8_externals.read_field_data, 0xF0);

    ff8_externals.field_scripts_init = (int (*)(int, int, int, int))(get_relative_call(ff8_externals.read_field_data, JP_VERSION ? 0xEDC : 0xE49));
    ff8_externals.field_state_background_count = (uint8_t *)get_absolute_value(uint32_t(ff8_externals.field_scripts_init), 0x2CD + 0x1);
    ff8_externals.field_state_backgrounds = (ff8_field_state_background **)get_absolute_value(uint32_t(ff8_externals.field_scripts_init), 0x50B + 0x2);
    ff8_externals.field_state_other_count = (uint8_t *)get_absolute_value(uint32_t(ff8_externals.field_scripts_init), 0x2C3 + 0x1);
    ff8_externals.field_state_others = (ff8_field_state_other **)get_absolute_value(uint32_t(ff8_externals.field_scripts_init), 0x62C + 0x2);
    ff8_externals.load_field_models = get_relative_call(ff8_externals.read_field_data, JP_VERSION ? 0xFA2 : 0xF0F);
    ff8_externals.chara_one_read_file = get_relative_call(ff8_externals.load_field_models, 0x15F);
    ff8_externals.chara_one_seek_file = get_relative_call(ff8_externals.load_field_models, 0x582);
    ff8_externals.chara_one_set_data_start = get_relative_call(ff8_externals.load_field_models, 0xAFF);
    ff8_externals.chara_one_data_start = (uint8_t **)get_absolute_value(ff8_externals.chara_one_set_data_start, 0x5);
    ff8_externals.chara_one_upload_texture = get_relative_call(ff8_externals.load_field_models, 0xB72);

    ff8_externals.worldmap_sub_53F310 = get_relative_call(ff8_externals.worldmap_enter_main, 0xA7);

    ff8_externals.engine_eval_process_input = get_relative_call(ff8_externals.pubintro_main_loop, 0x4);
    ff8_externals.engine_eval_keyboard_gamepad_input = (void (*)())get_relative_call(ff8_externals.engine_eval_process_input, 0x16);
    ff8_externals.has_keyboard_gamepad_input = (void (*)())get_relative_call(ff8_externals.engine_eval_process_input, 0x1B);
    ff8_externals.mouse_state = (DIMOUSESTATE **)get_absolute_value((uint32_t)ff8_externals.engine_eval_keyboard_gamepad_input, 0xD);
    ff8_externals.input_device_gamepad = (byte *)get_absolute_value(ff8_externals.draw_controller_or_keyboard_icons, 0x1);
    ff8_externals.engine_eval_is_button_pressed = get_relative_call((uint32_t)ff8_externals.engine_eval_keyboard_gamepad_input, 0x4A6);
    ff8_externals.engine_input_confirmed_buttons = (uint32_t *)get_absolute_value(ff8_externals.engine_eval_is_button_pressed, 0x62);
    ff8_externals.engine_input_valid_buttons = (uint32_t *)get_absolute_value(ff8_externals.engine_eval_is_button_pressed, 0x3C);
    ff8_externals.engine_mapped_buttons = (DWORD *)get_absolute_value((uint32_t)ff8_externals.engine_eval_keyboard_gamepad_input, 0xB9);

    common_externals.get_keyboard_state = get_relative_call((uint32_t)ff8_externals.engine_eval_keyboard_gamepad_input, 0x11);
    ff8_externals.dinput_init_gamepad = get_relative_call(ff8_externals.sub_468810, 0xB4);
    ff8_externals.dinput_update_gamepad_status = get_relative_call((uint32_t)ff8_externals.engine_eval_keyboard_gamepad_input, 0x1B);
    ff8_externals.dinput_gamepad_device = (LPDIRECTINPUTDEVICE8A)get_absolute_value(ff8_externals.dinput_update_gamepad_status, 0x16);
    ff8_externals.dinput_gamepad_state = (LPDIJOYSTATE2)get_absolute_value(ff8_externals.dinput_update_gamepad_status, 0x1B);

    common_externals.dinput_acquire_keyboard = (int (*)())get_relative_call(common_externals.get_keyboard_state, 0x34);
    common_externals.keyboard_device = (IDirectInputDeviceA **)get_absolute_value(common_externals.get_keyboard_state, 0x01);
    common_externals.keyboard_connected = (uint32_t *)get_absolute_value(common_externals.get_keyboard_state, 0x2C);

    common_externals.sfx_init = get_relative_call(ff8_externals.pubintro_init, 0xD8);         // sub_469640
    common_externals.directsound_create = get_relative_call(common_externals.sfx_init, 0x5D); // sub_46DBF0
    common_externals.directsound = (LPLPDIRECTSOUND)get_absolute_value(common_externals.directsound_create, 0x26);
    common_externals.directsound_release = get_relative_call(common_externals.sfx_init, 0xD5);

    common_externals.midi_init = get_relative_call(ff8_externals.pubintro_init, 0x130);
    ff8_externals.music_path = (char *)get_absolute_value(ff8_externals.pubintro_init, 0x136);
    common_externals.midi_cleanup = get_relative_call(ff8_externals.pubintro_cleanup, 0x44);
    common_externals.sfx_cleanup = get_relative_call(ff8_externals.pubintro_cleanup, 0x49);
    common_externals.wav_cleanup = get_relative_call(common_externals.sfx_cleanup, 0x0);
    ff8_externals.volume_update = get_relative_call(ff8_externals.field_main_loop, 0x28C);
    ff8_externals.volume_music_update = get_relative_call(ff8_externals.volume_update, 0x6);

    ff8_externals.outputdebugstringa = get_absolute_value(ff8_externals.sm_battle_sound, 0x1B);
    ff8_externals.sdmusicplay = get_relative_call(ff8_externals.sm_battle_sound, 0x164);
    ff8_externals.sd_music_play = (uint32_t (*)(uint32_t, char *, uint32_t))get_relative_call(ff8_externals.sdmusicplay, 0x17);
    ff8_externals.current_music_ids = (uint32_t *)get_absolute_value(uint32_t(ff8_externals.sd_music_play), 0x1AA);
    ff8_externals.play_wav = get_relative_call(uint32_t(ff8_externals.sd_music_play), 0x1DC);
    common_externals.play_wav = get_relative_call(ff8_externals.play_wav, 0x73);

    common_externals.play_midi = get_relative_call(uint32_t(ff8_externals.sd_music_play), 0x20C);

    ff8_externals.dmusic_segment_connect_to_dls = get_relative_call(common_externals.play_midi, 0x247);
    ff8_externals.load_midi_segment = get_relative_call(common_externals.midi_init, 0xC8);
    ff8_externals.choice_music = get_relative_call(ff8_externals.opcode_choicemusic, 0x5D);
    ff8_externals.sd_music_play_at = get_relative_call(ff8_externals.opcode_musicskip, 0x46);
    ff8_externals.load_and_play_midi_segment = get_relative_call(ff8_externals.choice_music, 0x99);
    const uint32_t native_get_music_time = get_relative_call(ff8_externals.load_and_play_midi_segment, 0x52);
    ff8_externals.dmusic_performance = reinterpret_cast<DMusic **>(get_absolute_value(native_get_music_time, 0x1));
    ff8_externals.load_midi_segment_from_id = get_relative_call(ff8_externals.choice_music, 0xD0);
    ff8_externals.stop_midi_segments = get_relative_call(ff8_externals.load_and_play_midi_segment, 0xB);
    ff8_externals.play_midi_segments = get_relative_call(ff8_externals.choice_music, 0x172);

    common_externals.get_midi_name = (char *(*)(uint32_t))get_relative_call(common_externals.play_midi, 0x21C);

    ff8_externals.sub_46B800 = get_relative_call(ff8_externals.sm_battle_sound, 0x52);
    ff8_externals.stop_music = get_relative_call(ff8_externals.sub_46B800, 0xB);
    common_externals.set_midi_volume_trans = get_relative_call(ff8_externals.opcode_musicvoltrans, 0x49); // Formally music_volume_trans
    common_externals.set_midi_volume_fade = get_relative_call(ff8_externals.opcode_musicvolfade, 0x59);   // Formally music_volume_fade
    ff8_externals.dmusicperf_set_volume_sub_46C6F0 = (BOOL (*)(uint32_t, int32_t))get_relative_call(ff8_externals.stop_music, 0x22);
    common_externals.set_midi_volume = get_relative_call(ff8_externals.sm_battle_sound, 0x173); // Formally set_music_volume
    common_externals.master_midi_volume = (DWORD *)get_absolute_value(uint32_t(ff8_externals.dmusicperf_set_volume_sub_46C6F0), 0x24);
    ff8_externals.dmusicperf_set_master_volume_sub_46F530 = (BOOL (*)(int32_t))get_relative_call(uint32_t(ff8_externals.dmusicperf_set_volume_sub_46C6F0), 0x48);
    common_externals.stop_wav = get_relative_call(ff8_externals.stop_music, 0x14);
    common_externals.stop_midi = get_relative_call(ff8_externals.stop_music, 0x2A);

    ff8_externals.sub_46C050 = get_relative_call(ff8_externals.sm_battle_sound, 0x5C);
    common_externals.remember_midi_playing_time = get_relative_call(ff8_externals.sub_46C050, 0x00);

    common_externals.midi_status = get_relative_call(ff8_externals.sm_battle_sound, 0x14);

    ff8_externals.load_cdrom = (uint32_t (*)())get_relative_call(ff8_externals.opcode_spuready, 0x4B);
    ff8_externals.load_cdrom_call = ff8_externals.opcode_spuready + 0x4B;
    ff8_externals.play_cdrom = (uint32_t (*)(uint32_t, uint32_t, uint32_t))get_relative_call(ff8_externals.opcode_spuready, 0x60);
    ff8_externals.play_cdrom_call = ff8_externals.opcode_spuready + 0x60;
    ff8_externals.stop_cdrom_cleanup_call = ff8_externals.pubintro_init + 0x183;

    // Pause/Resume functions
    ff8_externals.sub_501B60 = get_relative_call(ff8_externals.battle_load_textures_sub_500900, -0x2A2);
    ff8_externals.pause_music_and_sfx = get_relative_call(ff8_externals.sub_501B60, 0x54);
    common_externals.pause_wav = get_relative_call(ff8_externals.pause_music_and_sfx, 0xF);
    common_externals.pause_midi = get_relative_call(ff8_externals.pause_music_and_sfx, 0x17);
    ff8_externals.restart_music_and_sfx = get_relative_call(ff8_externals.sub_501B60, 0xB3);
    common_externals.restart_wav = get_relative_call(ff8_externals.restart_music_and_sfx, 0xF);
    common_externals.restart_midi = get_relative_call(ff8_externals.restart_music_and_sfx, 0x17);

    // SFX
    ff8_externals.sfx_play_to_current_playing_channel = get_relative_call(ff8_externals.opcode_effectplay2, 0x5F);
    common_externals.play_sfx_on_channel = get_relative_call(ff8_externals.sfx_play_to_current_playing_channel, 0x35);
    common_externals.sfx_load = get_relative_call(common_externals.play_sfx_on_channel, 0x89);
    ff8_externals.sfx_unload_all = get_relative_call(common_externals.sfx_cleanup, 0x5);
    common_externals.sfx_unload = get_relative_call(ff8_externals.sfx_unload_all, 0x4);
    ff8_externals.sfx_pause_all = get_relative_call(ff8_externals.pause_music_and_sfx, 0x1C);
    common_externals.sfx_pause = get_relative_call(ff8_externals.sfx_pause_all, 0x1B);
    ff8_externals.sfx_resume_all = get_relative_call(ff8_externals.restart_music_and_sfx, 0x1C);
    common_externals.sfx_resume = get_relative_call(ff8_externals.sfx_resume_all, 0x1B);
    ff8_externals.sfx_stop_all2 = get_relative_call(ff8_externals.sm_battle_sound, 0x18C);
    ff8_externals.sfx_stop_all = get_relative_call(ff8_externals.sfx_stop_all2, 0x0);
    common_externals.sfx_stop = get_relative_call(ff8_externals.sfx_stop_all, 0x1B);
    ff8_externals.sfx_set_volume = get_relative_call(common_externals.play_sfx_on_channel, 0xA1);
    ff8_externals.sfx_get_master_volume = (int (*)())(ff8_externals.sfx_set_volume - 0x10);
    ff8_externals.sfx_set_master_volume = (void (*)(uint32_t))(uint32_t(ff8_externals.sfx_get_master_volume) - 0xE0);
    common_externals.master_sfx_volume = (uint32_t *)get_absolute_value(uint32_t(ff8_externals.sfx_get_master_volume), 0x1);
    ff8_externals.sfx_current_channel_is_playing = get_relative_call(ff8_externals.sfx_play_to_current_playing_channel, 0xB);
    ff8_externals.sfx_is_playing = get_relative_call(ff8_externals.sfx_current_channel_is_playing - 0x88, 0x0);
    ff8_externals.sfx_set_panning = get_relative_call(common_externals.play_sfx_on_channel, 0x115);
    ff8_externals.sfx_audio_fmt = (ff8_audio_fmt **)get_absolute_value(common_externals.sfx_init, 0x21B);
    ff8_externals.sfx_initialize_audio_data = get_relative_call(common_externals.sfx_init, 0x225);
    ff8_externals._filelength = (__int32 (*)(int))get_relative_call(ff8_externals.sfx_initialize_audio_data, 0x122);
    ff8_externals.sfx_sound_count = (uint16_t *)get_absolute_value(common_externals.sfx_init, 0x22C);

    // Search DirectSoundBuffer initialization
    ff8_externals.directsound_create_secondary_buffer = get_relative_call(common_externals.sfx_load, 0x22A);
    common_externals.directsound_buffer_flags_1 = ff8_externals.directsound_create_secondary_buffer + 0x34 - 2;

    ff8_externals.sub_5304B0 = (int (*)())get_relative_call(common_externals.update_movie_sample, 0x3D9);

    ff8_externals.enable_framelimiter = (uint32_t *)get_absolute_value(common_externals.stop_movie, 0x49);

    ff8_externals.byte_1CE4907 = (unsigned char *)get_absolute_value(common_externals.update_movie_sample, 0x363);
    ff8_externals.byte_1CE4901 = (unsigned char *)get_absolute_value(common_externals.update_movie_sample, 0x37D);
    ff8_externals.byte_1CE490D = (unsigned char *)get_absolute_value(common_externals.update_movie_sample, 0x3BE);

    ff8_externals.sub_45B310 = get_relative_call(ff8_externals.pubintro_init, 0x91);
    ff8_externals.sub_45B460 = get_relative_call(ff8_externals.sub_45B310, 0x0);
    ff8_externals.ssigpu_init = get_relative_call(ff8_externals.sub_45B460, 0x26);
    ff8_externals.sub_blending_capability = (uint32_t *)get_absolute_value(ff8_externals.sub_45B460, 0x19);
    ff8_externals.loc_460BB0 = get_relative_call(ff8_externals.sub_45B460, 0x47);
    ff8_externals.d3dcaps = (uint32_t *)get_absolute_value(ff8_externals.ssigpu_init, 0x6C);
    ff8_externals.psx_floats1 = (float *)get_absolute_value(ff8_externals.loc_460BB0, 0x3);
    ff8_externals.create_graphics_object_info_structure = (void (*)(int, ff8_create_graphic_object *))get_relative_call(ff8_externals.ssigpu_init, 0x16A);

    if (FF8_US_VERSION)
    {
        ff8_externals.create_save_image_sub_4E2EF0 = (int (*)(int, uint8_t *))get_relative_call(ff8_externals.main_menu_controller, 0xB20);
        ff8_externals.menu_save_data_off_B86D30 = (uint8_t **)get_absolute_value(uint32_t(ff8_externals.create_save_image_sub_4E2EF0), 0x1);
        ff8_externals.new_game_sub_56DA10 = (int (*)())get_relative_call(ff8_externals.main_menu_controller, 0x1371);
        ff8_externals.load_save_sub_49A7B0 = (void (*)(const void *, void *, uint32_t))get_relative_call(ff8_externals.main_menu_controller, 0x1E8E);
        ff8_externals.worldmap_wmset_path = (char **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x51);
        ff8_externals.worldmap_sub_53F310_call_24D = ff8_externals.worldmap_sub_53F310 + 0x24D;
        ff8_externals.worldmap_wmset_set_pointers_sub_542DA0 = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x24D);
        ff8_externals.worldmap_section17_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_wmset_set_pointers_sub_542DA0, 0x1ED);
        ff8_externals.worldmap_section18_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_wmset_set_pointers_sub_542DA0, 0x20A);
        ff8_externals.worldmap_section38_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x296);
        ff8_externals.worldmap_section39_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x321);
        ff8_externals.worldmap_section40_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x349);
        ff8_externals.worldmap_section41_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x3B0);
        ff8_externals.worldmap_section42_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x3BB);
        ff8_externals.worldmap_prepare_tim_for_upload = (uint32_t (*)(uint8_t *, ff8_tim *))get_relative_call(ff8_externals.worldmap_sub_53F310, 0x2A9);
        ff8_externals.worldmap_sub_548020 = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x3C5);
        ff8_externals.worldmap_sub_53F310_call_2A9 = ff8_externals.worldmap_sub_53F310 + 0x2A9;
        ff8_externals.worldmap_sub_53F310_call_30D = ff8_externals.worldmap_sub_53F310 + 0x30D;
        ff8_externals.worldmap_sub_53F310_call_330 = ff8_externals.worldmap_sub_53F310 + 0x330;
        ff8_externals.worldmap_sub_53F310_call_366 = ff8_externals.worldmap_sub_53F310 + 0x366;
        ff8_externals.worldmap_sub_53F310_call_3B5 = ff8_externals.worldmap_sub_53F310 + 0x3B5;
        ff8_externals.worldmap_sub_554AA0 = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x3B5);
        ff8_externals.worldmap_sub_554AA0_call_C2 = ff8_externals.worldmap_sub_554AA0 + 0xC2;
        ff8_externals.sm_pc_read_range_sub_52D670 = (int (*)(const char *, int, int, void *))get_relative_call(ff8_externals.worldmap_sub_53F310, 0x48E);
        ff8_externals.worldmap_sub_53F310_loc_53F7EE = ff8_externals.worldmap_sub_53F310 + 0x4DE;
        ff8_externals.worldmap_sub_541970_upload_tim = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x330);
        ff8_externals.worldmap_sub_545E20 = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x60C);
        ff8_externals.worldmap_chara_one = get_relative_call(ff8_externals.worldmap_sub_545E20, 0x68);
        ff8_externals.worldmap_sub_5531F0 = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x614);
        ff8_externals.worldmap_alter_uv_sub_553B40 = get_relative_call(ff8_externals.worldmap_sub_5531F0, 0x25C);
        ff8_externals.open_file_world = (int32_t (*)(const char *, int32_t, uint32_t, void *))get_relative_call(ff8_externals.worldmap_sub_5531F0, 0x395);
        ff8_externals.open_file_world_sub_52D670_texl_call1 = ff8_externals.worldmap_sub_5531F0 + 0x395;
        ff8_externals.open_file_world_sub_52D670_texl_call2 = ff8_externals.worldmap_sub_5531F0 + 0x69A;
        ff8_externals.upload_psxvram_texl_pal_call1 = ff8_externals.worldmap_sub_5531F0 + 0x2F2;
        ff8_externals.upload_psxvram_texl_pal_call2 = ff8_externals.worldmap_sub_5531F0 + 0x3F4;

        ff8_externals.show_vram_window = (void (*)())get_relative_call(ff8_externals.worldmap_main_loop, 0xA0);
        ff8_externals.refresh_vram_window = (void (*)())get_relative_call(ff8_externals.worldmap_main_loop, 0xA5);
        ff8_externals.worldmap_with_fog_sub_53FAC0 = get_relative_call(ff8_externals.worldmap_main_loop, 0x134);
        ff8_externals.worldmap_input_update_sub_559240 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x1E);
        ff8_externals.sub_554940 = get_relative_call(ff8_externals.worldmap_input_update_sub_559240, 0x23D);
        ff8_externals.sub_554940_call_130 = ff8_externals.sub_554940 + 0x130;
        ff8_externals.sub_541AE0 = get_relative_call(ff8_externals.sub_554940, 0x130);
        ff8_externals.sub_554BC0 = get_relative_call(ff8_externals.worldmap_input_update_sub_559240, 0x25B);
        ff8_externals.sub_557140 = get_relative_call(ff8_externals.worldmap_input_update_sub_559240, 0x263);
        ff8_externals.sub_54B460 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x5D7);

        ff8_externals.sub_549E80 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x1D5);
        ff8_externals.sub_550070 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x278);
        ff8_externals.vibrate_data_world = (uint8_t *)get_absolute_value(ff8_externals.sub_550070, 0xA82);
        ff8_externals.sub_53BB90 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x2D4);
        ff8_externals.worldmap_cull_blocks_sub_53D3C0 = get_relative_call(ff8_externals.sub_53BB90, 0x942);
        ff8_externals.sub_53E2A0 = get_relative_call(ff8_externals.sub_53BB90, 0x327);
        ff8_externals.sub_53E6B0 = get_relative_call(ff8_externals.sub_53E2A0, 0x36B);
        ff8_externals.sub_4023D0 = get_relative_call(ff8_externals.sub_53BB90, 0xAB1);
        ff8_externals.worldmap_fog_filter_polygons_in_block_1 = get_relative_call(ff8_externals.sub_53BB90, 0x42D);
        ff8_externals.worldmap_has_polygon_condition_2045C90 = get_absolute_value(ff8_externals.worldmap_fog_filter_polygons_in_block_1, 0x29);
        ff8_externals.worldmap_polygon_condition_2045C8C = get_absolute_value(ff8_externals.worldmap_fog_filter_polygons_in_block_1, 0x59);
        ff8_externals.worldmap_sub_45DF20 = get_relative_call(ff8_externals.worldmap_fog_filter_polygons_in_block_1, 0x1FC);
        ff8_externals.sub_45E3A0 = get_relative_call(ff8_externals.worldmap_fog_filter_polygons_in_block_1, 0x4A4);
        ff8_externals.worldmap_fog_filter_polygons_in_block_2 = get_relative_call(ff8_externals.sub_53BB90, 0x442);
        ff8_externals.worldmap_fog_filter_polygons_fallback = get_relative_call(ff8_externals.sub_53BB90, 0x466);
        ff8_externals.sub_53C750 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x2DB);
        ff8_externals.worldmap_no_fog_filter_polygons_in_block = get_relative_call(ff8_externals.sub_53C750, 0x439);
        ff8_externals.sub_54E9B0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x369);
        ff8_externals.sub_54FDA0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x375);
        ff8_externals.sub_54D7E0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x3C2);
        ff8_externals.world_dialog_assign_text_sub_543790 = (int (*)(int, int, char *))get_relative_call(ff8_externals.sub_54D7E0, 0x72);
        ff8_externals.world_dialog_question_assign_text_sub_5438D0 = (int (*)(int, int, char *, int, int, int, uint8_t))get_relative_call(ff8_externals.sub_54D7E0, 0x119);
        ff8_externals.sub_544630 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x3D2);
        ff8_externals.sub_545EA0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x4BF);
        ff8_externals.sub_5484B0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x5C9);
        ff8_externals.sub_54A230 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x5CF);
        ff8_externals.sub_543CB0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0xA55);
        ff8_externals.worldmap_update_steps_sub_6519D0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x8DB);
        ff8_externals.set_drawpoint_state_521D90 = (void (*)(uint8_t, char))get_relative_call(ff8_externals.sub_54E9B0, 0x845);
        ff8_externals.set_render_to_vram_current_screen_flag_before_battle = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0xB3C);

        ff8_externals.sub_545F10 = get_relative_call(ff8_externals.sub_545EA0, 0x20);

        ff8_externals.sub_546100 = get_relative_call(ff8_externals.sub_545F10, 0x58);

        ff8_externals.battle_trigger_worldmap = ff8_externals.worldmap_with_fog_sub_53FAC0 + 0x4E6;
    }
    else
    {
        ff8_externals.worldmap_wmset_path = (char **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x4E);
        ff8_externals.worldmap_sub_53F310_call_24D = ff8_externals.worldmap_sub_53F310 + 0x249;
        ff8_externals.worldmap_wmset_set_pointers_sub_542DA0 = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x249);
        ff8_externals.worldmap_section17_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_wmset_set_pointers_sub_542DA0, 0x21C);
        ff8_externals.worldmap_section18_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_wmset_set_pointers_sub_542DA0, 0x23C);
        ff8_externals.worldmap_section38_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x292);
        ff8_externals.worldmap_section39_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x33D);
        ff8_externals.worldmap_section40_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x365);
        ff8_externals.worldmap_section41_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x3D1);
        ff8_externals.worldmap_section42_position = (uint32_t **)get_absolute_value(ff8_externals.worldmap_sub_53F310, 0x3DC);
        ff8_externals.worldmap_prepare_tim_for_upload = (uint32_t (*)(uint8_t *, ff8_tim *))get_relative_call(ff8_externals.worldmap_sub_53F310, 0x2AC);
        ff8_externals.worldmap_sub_548020 = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x3E6);
        ff8_externals.worldmap_sub_53F310_call_2A9 = ff8_externals.worldmap_sub_53F310 + 0x2AC;
        ff8_externals.worldmap_sub_53F310_call_30D = ff8_externals.worldmap_sub_53F310 + 0x325;
        ff8_externals.worldmap_sub_53F310_call_330 = ff8_externals.worldmap_sub_53F310 + 0x34C;
        ff8_externals.worldmap_sub_53F310_call_366 = ff8_externals.worldmap_sub_53F310 + 0x382;
        ff8_externals.worldmap_sub_53F310_call_3B5 = ff8_externals.worldmap_sub_53F310 + 0x3D6;
        ff8_externals.worldmap_sub_554AA0 = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x3D6);
        ff8_externals.worldmap_sub_554AA0_call_C2 = ff8_externals.worldmap_sub_554AA0 + 0xCC;
        ff8_externals.worldmap_sub_53F310_loc_53F7EE = ff8_externals.worldmap_sub_53F310 + 0x507;
        ff8_externals.worldmap_sub_541970_upload_tim = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x34C);
        ff8_externals.worldmap_sub_545E20 = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x635);
        ff8_externals.worldmap_chara_one = get_relative_call(ff8_externals.worldmap_sub_545E20, 0x6B);
        ff8_externals.worldmap_sub_5531F0 = get_relative_call(ff8_externals.worldmap_sub_53F310, 0x63D);
        ff8_externals.worldmap_alter_uv_sub_553B40 = get_relative_call(ff8_externals.worldmap_sub_5531F0, 0x253);
        ff8_externals.open_file_world = (int32_t (*)(const char *, int32_t, uint32_t, void *))get_relative_call(ff8_externals.worldmap_sub_5531F0, 0x38F);
        ff8_externals.open_file_world_sub_52D670_texl_call1 = ff8_externals.worldmap_sub_5531F0 + 0x38F;
        ff8_externals.open_file_world_sub_52D670_texl_call2 = ff8_externals.worldmap_sub_5531F0 + 0x68E;
        ff8_externals.upload_psxvram_texl_pal_call1 = ff8_externals.worldmap_sub_5531F0 + 0x2EC;
        ff8_externals.upload_psxvram_texl_pal_call2 = ff8_externals.worldmap_sub_5531F0 + 0x3F0;

        ff8_externals.show_vram_window = (void (*)())get_relative_call(ff8_externals.worldmap_main_loop, 0xA3);
        ff8_externals.refresh_vram_window = (void (*)())get_relative_call(ff8_externals.worldmap_main_loop, 0xA8);
        ff8_externals.worldmap_with_fog_sub_53FAC0 = get_relative_call(ff8_externals.worldmap_main_loop, 0x137);
        ff8_externals.worldmap_input_update_sub_559240 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x1C);
        ff8_externals.sub_554940 = get_relative_call(ff8_externals.worldmap_input_update_sub_559240, 0x23A);
        ff8_externals.sub_554940_call_130 = ff8_externals.sub_554940 + 0x13C;
        ff8_externals.sub_541AE0 = get_relative_call(ff8_externals.sub_554940, 0x13C);
        ff8_externals.sub_554BC0 = get_relative_call(ff8_externals.worldmap_input_update_sub_559240, 0x258);
        ff8_externals.sub_557140 = get_relative_call(ff8_externals.worldmap_input_update_sub_559240, 0x260);
        ff8_externals.sub_54B460 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x5D9);

        ff8_externals.sub_549E80 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x1D6);
        ff8_externals.sub_550070 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x279);
        ff8_externals.vibrate_data_world = (uint8_t *)get_absolute_value(ff8_externals.sub_550070, 0xAFA);
        ff8_externals.sub_53BB90 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x2D5);
        ff8_externals.sub_53E2A0 = get_relative_call(ff8_externals.sub_53BB90, 0x336);
        ff8_externals.sub_53E6B0 = get_relative_call(ff8_externals.sub_53E2A0, 0x39A);
        ff8_externals.sub_4023D0 = get_relative_call(ff8_externals.sub_53BB90, 0xAE5);
        ff8_externals.worldmap_fog_filter_polygons_in_block_1 = get_relative_call(ff8_externals.sub_53BB90, 0x43B);
        ff8_externals.worldmap_has_polygon_condition_2045C90 = get_absolute_value(ff8_externals.worldmap_fog_filter_polygons_in_block_1, 0x51);
        ff8_externals.worldmap_polygon_condition_2045C8C = get_absolute_value(ff8_externals.worldmap_fog_filter_polygons_in_block_1, 0x5D);
        ff8_externals.worldmap_sub_45DF20 = get_relative_call(ff8_externals.worldmap_fog_filter_polygons_in_block_1, 0x202);
        ff8_externals.sub_45E3A0 = get_relative_call(ff8_externals.worldmap_fog_filter_polygons_in_block_1, 0x4B8);
        ff8_externals.worldmap_fog_filter_polygons_in_block_2 = get_relative_call(ff8_externals.sub_53BB90, 0x450);
        ff8_externals.worldmap_fog_filter_polygons_fallback = get_relative_call(ff8_externals.sub_53BB90, 0x475);
        if (JP_VERSION)
        {
            ff8_externals.sub_4023D0 = get_relative_call(ff8_externals.sub_4023D0, 0x0);
        }
        ff8_externals.sub_53C750 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x2DC);
        ff8_externals.worldmap_no_fog_filter_polygons_in_block = get_relative_call(ff8_externals.sub_53C750, 0x447);
        ff8_externals.sub_54E9B0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x36A);
        ff8_externals.sub_54FDA0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x376);
        ff8_externals.sub_54D7E0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x3C4);
        ff8_externals.world_dialog_assign_text_sub_543790 = (int (*)(int, int, char *))get_relative_call(ff8_externals.sub_54D7E0, 0x6F);
        ff8_externals.world_dialog_question_assign_text_sub_5438D0 = (int (*)(int, int, char *, int, int, int, uint8_t))get_relative_call(ff8_externals.sub_54D7E0, 0x116);
        ff8_externals.sub_544630 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x3D5);
        ff8_externals.sub_545EA0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x4C1);
        ff8_externals.sub_5484B0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x5CB);
        ff8_externals.sub_54A230 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, 0x5D1);
        ff8_externals.sub_543CB0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, JP_VERSION ? 0xA3C : 0xA47);
        ff8_externals.worldmap_update_steps_sub_6519D0 = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, JP_VERSION ? 0x8C4 : 0x8CD);
        ff8_externals.set_drawpoint_state_521D90 = (void (*)(uint8_t, char))get_relative_call(ff8_externals.sub_54E9B0, FF8_SP_VERSION ? 0x89A : 0x85F);
        ff8_externals.set_render_to_vram_current_screen_flag_before_battle = get_relative_call(ff8_externals.worldmap_with_fog_sub_53FAC0, JP_VERSION ? 0xB24 : 0xB2F);

        ff8_externals.sub_545F10 = get_relative_call(ff8_externals.sub_545EA0, 0x1C);

        ff8_externals.sub_546100 = get_relative_call(ff8_externals.sub_545F10, 0x54);

        ff8_externals.sub_54A0D0 = 0x54A0D0;

        ff8_externals.battle_trigger_worldmap = ff8_externals.worldmap_with_fog_sub_53FAC0 + 0x4EA;
    }

    ff8_externals.wm_chara_one_push_polygons_sub_6528D0 = get_relative_call(ff8_externals.worldmap_chara_one, 0x675);
    ff8_externals.dword_24FEE48 = get_absolute_value(ff8_externals.wm_chara_one_push_polygons_sub_6528D0, 0x2A);

    ff8_externals.worldmap_update_seed_level_651C10 = get_relative_call(ff8_externals.worldmap_update_steps_sub_6519D0, 0x152);
    ff8_externals.worldmap_windows_idx_map = (char *)get_absolute_value((uint32_t)ff8_externals.world_dialog_assign_text_sub_543790, 0x3B);

    ff8_externals.sub_548080 = get_relative_call(ff8_externals.worldmap_sub_53F310_loc_53F7EE, 0x9B);
    ff8_externals.sub_541C80 = (int (*)(WORD *))get_relative_call(ff8_externals.battle_trigger_worldmap, 0);

    ff8_externals.sub_558D70 = get_relative_call(ff8_externals.sub_54B460, 0x3F3);

    common_externals.current_field_name = (char *)get_absolute_value(ff8_externals.opcode_effectplay2, 0x75);
    common_externals.previous_field_id = (WORD *)get_absolute_value(ff8_externals.sub_470250, 0x13);
    common_externals.update_entities_call = common_externals.update_field_entities + 0x657;

    ff8_externals.field_get_dialog_string = get_relative_call(ff8_externals.opcode_mes, 0x5D);
    ff8_externals.set_window_object = get_relative_call(ff8_externals.opcode_mes, 0x66);
    ff8_externals.windows = (ff8_win_obj *)get_absolute_value(ff8_externals.set_window_object, 0x11);

    ff8_externals.sub_470440 = get_absolute_value(ff8_externals.credits_main_loop, 0xD2);
    ff8_externals.sub_472A50 = get_relative_call(ff8_externals.sub_470440, 0x22);
    ff8_externals.sub_47D2A0 = get_relative_call(ff8_externals.sub_472A50, 0x0);
    ff8_externals.tdw_set_sub_49F600 = get_relative_call(ff8_externals.sub_47D2A0, 0x108);
    ff8_externals.syfont_set_kernel_bin_pointers_sub_49F640 = get_relative_call(ff8_externals.tdw_set_sub_49F600, JP_VERSION ? 0x27 : 0x29);
    ff8_externals.kernel_bin_get_section_sub_47EC70 = get_relative_call(ff8_externals.syfont_set_kernel_bin_pointers_sub_49F640, JP_VERSION ? 0xD : 0xC);
    ff8_externals.kernel_bin_sysfont = (struc_kernel_sysfont *)(get_absolute_value(ff8_externals.syfont_set_kernel_bin_pointers_sub_49F640, JP_VERSION ? 0x5 : 0x4) - 0x4);
    ff8_externals.sub_49ACD0 = get_relative_call(ff8_externals.sub_470440, JP_VERSION ? 0x9C : 0x98);
    ff8_externals.sub_4974B0 = get_relative_call(ff8_externals.sub_470440, JP_VERSION ? 0xA4 : 0xA0);
    ff8_externals.convert_ascii_to_ff8enc_sub_4A2F20 = get_relative_call(ff8_externals.sub_4974B0, 0xE);
    ff8_externals.sub_4A0880 = get_relative_call(ff8_externals.sub_49ACD0, 0x58);
    ff8_externals.sub_4A09A0 = get_absolute_value(ff8_externals.sub_4A0880, 0x25);
    ff8_externals.sub_49FC10 = get_relative_call(ff8_externals.sub_4A09A0, 0xCF);
    ff8_externals.ff8_draw_icon_or_key2 = get_relative_call(ff8_externals.sub_49FC10, 0xF4);
    ff8_externals.render_text_field_sub_4A1570 = get_relative_call(ff8_externals.sub_49FC10, 0x104);
    ff8_externals.sub_49B0B0 = get_relative_call(ff8_externals.render_text_field_sub_4A1570, 0x7);
    ff8_externals.dword_1D76608 = get_absolute_value(ff8_externals.render_text_field_sub_4A1570, 0xD);
    ff8_externals.sub_49AB40 = get_relative_call(ff8_externals.render_text_field_sub_4A1570, 0x3C);
    ff8_externals.dword_1D7660C = get_absolute_value(ff8_externals.render_text_field_sub_4A1570, JP_VERSION ? 0xA2 : 0xA6);
    ff8_externals.sub_4B8AC0 = get_relative_call(ff8_externals.render_text_field_sub_4A1570, JP_VERSION ? 0xB7 : 0xBB);
    ff8_externals.sub_4B8B30 = get_relative_call(ff8_externals.render_text_field_sub_4A1570, 0x11C);
    ff8_externals.dword_1D2B514 = get_absolute_value(ff8_externals.render_text_field_sub_4A1570, JP_VERSION ? 0x1D8 : 0x1CC);
    ff8_externals.sub_4B75B0 = get_relative_call(ff8_externals.render_text_field_sub_4A1570, JP_VERSION ? 0x361 : 0x34C);
    ff8_externals.sub_49AB60 = get_relative_call(ff8_externals.render_text_field_sub_4A1570, JP_VERSION ? 0x3F3 : 0x3E1);
    ff8_externals.sub_49B0D0 = get_relative_call(ff8_externals.render_text_field_sub_4A1570, JP_VERSION ? 0x40A : 0x3F8);
    ff8_externals.dword_1D2B808 = (uint32_t *)get_absolute_value(ff8_externals.ff8_draw_icon_or_key2, 0x41);
    ff8_externals.ff8_draw_icon_or_key3 = ff8_externals.ff8_draw_icon_or_key2 + 0x110;
    ff8_externals.ff8_draw_icon_or_key4 = ff8_externals.ff8_draw_icon_or_key3 + 0xF0;
    ff8_externals.ff8_draw_icon_or_key5 = ff8_externals.ff8_draw_icon_or_key4 + 0x120;
    ff8_externals.ff8_draw_icon_or_key6 = ff8_externals.ff8_draw_icon_or_key5 + 0x110;
    ff8_externals.battle_boost_cross_icon_display_1D76604 = (uint8_t *)get_absolute_value(ff8_externals.ff8_draw_icon_or_key5, 0xD5);
    ff8_externals.sub_49BAB0 = get_relative_call(ff8_externals.ff8_draw_icon_or_key6, 0xC9);
    ff8_externals.sub_49B300 = get_relative_call(ff8_externals.sub_49BAB0, 0x23);
    ff8_externals.sub_4A0C00 = get_absolute_value(ff8_externals.sub_4A0880, 0x33);
    ff8_externals.show_dialog = (char (*)(int32_t, uint32_t, int16_t))get_relative_call(ff8_externals.sub_4A0C00, 0x5F);

    ff8_externals.sub_485460 = get_relative_call(ff8_externals.sub_47CCB0, 0xB13);
    ff8_externals.sub_485610 = get_relative_call(ff8_externals.sub_485460, 0xDC);
    ff8_externals.battle_pick_random_action_sub_483940 = get_relative_call(ff8_externals.sub_485610, 0x2E7);
    ff8_externals.sub_48D1A0 = get_absolute_value(ff8_externals.sub_485610, 0x78A);
    ff8_externals.sub_4AD7D0 = get_relative_call(ff8_externals.sub_48D1A0, 0x44);
    ff8_externals.sub_4AD8D0 = get_absolute_value(ff8_externals.sub_4AD7D0, 0xC8);
    ff8_externals.sub_4AB4F0 = get_relative_call(ff8_externals.sub_4AD8D0, 0x159);
    ff8_externals.sub_4AB190 = get_relative_call(ff8_externals.sub_4AB4F0, 0x20);

    ff8_externals.battle_check_won_sub_486500 = get_relative_call(ff8_externals.sub_47CCB0, 0xA82);
    ff8_externals.battle_sub_494D40 = (void (*)())get_relative_call(ff8_externals.battle_check_won_sub_486500, 0x66);
    ff8_externals.battle_result_state_1CFF6E7 = (byte *)get_absolute_value(ff8_externals.battle_check_won_sub_486500, 0x1);

    ff8_externals.battle_sub_4877F0 = get_relative_call(ff8_externals.sub_485610, 0x6F);
    ff8_externals.battle_sub_48D200 = get_relative_call(ff8_externals.sub_485610, 0x323);
    ff8_externals.battle_ai_opcode_sub_487DF0 = get_relative_call(ff8_externals.battle_sub_4877F0, 0x82);
    ff8_externals.update_tutorial_info_4AD170 = (void (*)(int))get_relative_call(ff8_externals.battle_ai_opcode_sub_487DF0, FF8_US_VERSION ? 0x216C : (JP_VERSION ? 0x2148 : (FF8_SP_VERSION ? 0x21A0 : (FF8_DE_VERSION ? 0x2171 : (FF8_IT_VERSION ? 0x218C : 0x2176)))));
    ff8_externals.battle_get_draw_magic_amount_48FD20 = (int (*)(int, int, int))get_relative_call(ff8_externals.battle_sub_48D200, FF8_US_VERSION ? 0x354 : (JP_VERSION ? 0x36F : 0x355));
    ff8_externals.sub_48B7E0 = get_relative_call(ff8_externals.sub_47CCB0, 0x8F0);
    ff8_externals.compute_char_stats_sub_495960 = get_relative_call(ff8_externals.sub_48B7E0, 0xA3);
    ff8_externals.reset_parse_chara_sub_495530 = get_relative_call(ff8_externals.sub_48B7E0, 0x94);
    ff8_externals.sub_4954B0 = (void (*)(int))get_relative_call(ff8_externals.compute_char_stats_sub_495960, 0x68);
    ff8_externals.compute_char_max_hp_496310 = (int (*)(int, int))get_relative_call(ff8_externals.compute_char_stats_sub_495960, 0x94);
    ff8_externals.get_char_level_4961D0 = (int (*)(int, int))get_relative_call(ff8_externals.compute_char_stats_sub_495960, 0x82);
    ff8_externals.char_comp_stats_1CFF000 = std::span((ff8_char_computed_stats *)get_absolute_value(ff8_externals.compute_char_stats_sub_495960, 0x2A), 3);

    ff8_externals.sub_4A84E0 = get_relative_call(ff8_externals.battle_main_loop, 0x142);
    ff8_externals.sub_4AD400 = get_relative_call(ff8_externals.sub_4A84E0, 0x2DB);
    ff8_externals.sub_4BB840 = get_relative_call(ff8_externals.sub_4AD400, 0xCB);
    ff8_externals.battle_current_active_character_id = (BYTE *)get_absolute_value(ff8_externals.sub_4BB840, 0x13);
    ff8_externals.battle_new_active_character_id = (BYTE *)get_absolute_value(ff8_externals.sub_4BB840, 0x37);

    ff8_externals.global_battle_encounter_id_1CFF6E0 = (WORD *)(get_absolute_value(ff8_externals.opcode_battle, 0x50) - 2);
    ff8_externals.battle_encounter_id = (WORD *)get_absolute_value(ff8_externals.opcode_battle, 0x66);

    ff8_externals.sub_4AB450 = get_relative_call(ff8_externals.sub_47CCB0, 0xA5F);
    ff8_externals.battle_get_monster_name_sub_495100 = get_relative_call(ff8_externals.sub_4AB450, 0x40);
    ff8_externals.battle_char_struct_dword_1D27B10 = (BYTE **)get_absolute_value(ff8_externals.battle_get_monster_name_sub_495100, 0xF);

    ff8_externals.sub_4AA920 = get_relative_call(ff8_externals.sub_4AB190, 0xED);
    ff8_externals.battle_get_actor_name_sub_47EAF0 = get_relative_call(ff8_externals.sub_4AA920, 0x97);
    ff8_externals.byte_1CFF1C3 = (BYTE *)get_absolute_value(ff8_externals.battle_get_actor_name_sub_47EAF0, 0x15);
    ff8_externals.unk_1CFDC70 = (char *)get_absolute_value(ff8_externals.battle_get_actor_name_sub_47EAF0, 0x1E);
    ff8_externals.unk_1CFDC7C = (char *)get_absolute_value(ff8_externals.battle_get_actor_name_sub_47EAF0, 0x28);
    ff8_externals.unk_1CFF84C = (char *)get_absolute_value(ff8_externals.battle_get_actor_name_sub_47EAF0, 0x44);
    ff8_externals.kernel = (ff8_kernel_vanilla_data *)get_absolute_value(ff8_externals.battle_get_actor_name_sub_47EAF0, 0x57);

    ff8_externals.battle_current_actor_talking = (DWORD *)get_absolute_value(ff8_externals.sub_485610, 0x36E);

    ff8_externals.battle_text_task_sub_5009B0 = (int (*)(int))get_relative_call(ff8_externals.sub_500CC0, 0x55);
    ff8_externals.sub_502380 = get_relative_call(ff8_externals.sub_500CC0, 0x69);
    uint32_t battle_animation_init = get_relative_call(ff8_externals.sub_502380, 0x3F);
    uint32_t battle_entity_update = get_absolute_value(battle_animation_init, 0x6);
    uint32_t battle_animation_update = get_relative_call(battle_entity_update, 0x10E);
    uint32_t battle_animation_opcode = get_absolute_value(battle_animation_update, 0x53);
    ff8_externals.battle_status_countdown = get_relative_call(get_relative_call(battle_entity_update, 0xAD), 0xBD);
    ff8_externals.battle_render_entity_sub_502D40 = get_relative_call(battle_entity_update, 0xE5);
    ff8_externals.battle_rebuild_entity_bones_sub_508F60 = get_relative_call(battle_entity_update, 0x125);
    ff8_externals.battle_read_animation_sub_508F90 = get_relative_call(get_relative_call(battle_animation_update, 0xD0), 0x11);
    ff8_externals.battle_build_bone_matrices_sub_508C90 = reinterpret_cast<void (*)(ff8_battle_anim_header *)>(get_relative_call(ff8_externals.battle_rebuild_entity_bones_sub_508F60, 0x9));
    ff8_externals.battle_compute_bones_world_matrices_sub_5095B0 = reinterpret_cast<void (*)(ff8_battle_anim_header *, ff8_psx_transform *)>(get_relative_call(ff8_externals.battle_render_entity_sub_502D40, 0xB2));
    ff8_externals.sub_5099D0 = get_relative_call(ff8_externals.battle_render_entity_sub_502D40, 0x11B);
    ff8_externals.world_calc_zoom_sub_50F900 = reinterpret_cast<int16_t (*)(int16_t *, int16_t **, uint32_t **)>(get_relative_call(ff8_externals.sub_5099D0, 0xCD));
    ff8_externals.sub_50FDF0 = get_relative_call(ff8_externals.sub_5099D0, 0x132);
    ff8_externals.battle_model_polygon_cursor = reinterpret_cast<uint16_t **>(get_absolute_value(ff8_externals.sub_50FDF0, 0x37));
    ff8_externals.gte_load_transform_sub_509B30 = reinterpret_cast<int (*)(ff8_psx_transform *)>(get_relative_call(ff8_externals.sub_5099D0, 0xBD));
    ff8_externals.battle_actor_sound = get_relative_call(get_relative_call(battle_animation_opcode, 0x5CD), 0xEF);
    ff8_externals.battle_actor_sound_3d = get_relative_call(battle_animation_update, 0x1F3);
    ff8_externals.battle_actor_sound_pan = get_relative_call(ff8_externals.battle_actor_sound_3d, 0xBF);
    ff8_externals.project_screen_position = (int (*)(void *, int16_t *, int *, int *))get_relative_call(ff8_externals.battle_actor_sound_pan, 0x1D);
    ff8_externals.field_footstep_sound = get_relative_call(common_externals.update_field_entities, 0x32C);
    ff8_externals.battle_actor_sounds = (uint32_t (*)[7])get_absolute_value(ff8_externals.battle_actor_sound, 0x81);
    ff8_externals.sub_50A790 = get_relative_call(ff8_externals.sub_502380, 0x51);
    ff8_externals.sub_50B2A0 = get_absolute_value(ff8_externals.sub_50A790, 0x62);
    ff8_externals.sub_502670 = get_absolute_value(ff8_externals.sub_502380, 0x22);
    ff8_externals.battle_entity_task_dispatch_sub_507080 = get_relative_call(ff8_externals.sub_502670, 0x110);
    ff8_externals.battle_character_dat_loader = get_absolute_value(ff8_externals.battle_entity_task_dispatch_sub_507080, 0x26);
    ff8_externals.battle_character_dat_loader_alt = get_absolute_value(ff8_externals.battle_entity_task_dispatch_sub_507080, 0x2D);
    ff8_externals.battle_monster_dat_loader = get_absolute_value(ff8_externals.battle_entity_task_dispatch_sub_507080, 0x4B);
    ff8_externals.battle_monster_file_load_call_site = ff8_externals.battle_monster_dat_loader + 0x240;
    ff8_externals.battle_load_file_sub_508480 = get_relative_call(ff8_externals.battle_monster_file_load_call_site, 0);

    ff8_externals.sub_50A9A0 = get_absolute_value(ff8_externals.sub_50A790, 0x7C);
    ff8_externals.battle_read_effect_sub_50AF20 = get_relative_call(ff8_externals.sub_50A9A0, 0xF4);
    ff8_externals.func_off_battle_effects_C81774 = (DWORD *)get_absolute_value(ff8_externals.battle_read_effect_sub_50AF20, 0x2C);
    if (FF8_US_VERSION)
    {
        uint32_t alexander_callback = get_absolute_value(ff8_externals.func_off_battle_effects_C81774[FF8BattleEffect::Alexander], 0x45);
        ff8_externals.battle_process_effect_scripts = (int (*)())get_relative_call(alexander_callback, 0x1BF);
    }
    ff8_externals.battle_magic_id = (int *)get_absolute_value(ff8_externals.battle_read_effect_sub_50AF20, 0x3E);
    ff8_externals.sub_571870 = get_relative_call(ff8_externals.battle_read_effect_sub_50AF20, 0x63);
    ff8_externals.func_off_battle_effect_textures_50AF93 = (DWORD *)get_absolute_value(ff8_externals.battle_read_effect_sub_50AF20, 0x6B);
    ff8_externals.get_battle_effect_buffer_sub_571B50 = get_relative_call(ff8_externals.battle_read_effect_sub_50AF20, 0x75);
    ff8_externals.get_battle_effect_buffer_size_sub_571B60 = ff8_externals.get_battle_effect_buffer_sub_571B50 + 0x10;
    ff8_externals.init_battle_effect_buffer_sub_571B80 = ff8_externals.get_battle_effect_buffer_size_sub_571B60 + 0x20;
    ff8_externals.battle_magic_effect_start_call = ff8_externals.sub_50A9A0 + 0x27F;
    ff8_externals.battle_play_camera_animation_sub_5099A0 = get_relative_call(ff8_externals.func_off_battle_effects_C81774[FF8BattleEffect::Cure], 0xA3);
    ff8_externals.battle_set_camera_track_sub_509970 = get_relative_call(ff8_externals.battle_play_camera_animation_sub_5099A0, 0x5);
    ff8_externals.battle_bind_anim_set_sub_5022C0 = get_relative_call(ff8_externals.func_off_battle_effects_C81774[FF8BattleEffect::WhiteWind], 0x76);
    ff8_externals.battle_set_com_file_data_sub_502270 = get_relative_call(ff8_externals.battle_bind_anim_set_sub_5022C0, 0x2F);

    ff8_externals.sub_6C3640 = get_relative_call(ff8_externals.func_off_battle_effects_C81774[FF8BattleEffect::Quezacotl], 0x5);
    ff8_externals.sub_6C3760 = get_absolute_value(ff8_externals.sub_6C3640, 0x8B);
    ff8_externals.vibrate_data_summon_quezacotl = (uint8_t **)get_absolute_value(ff8_externals.sub_6C3760, 0xB0);

    ff8_externals.sub_B586F0 = get_absolute_value(ff8_externals.func_off_battle_effects_C81774[FF8BattleEffect::Leviathan], 0x45);
    ff8_externals.sub_B64B80 = get_relative_call(ff8_externals.sub_B586F0, 0x1B5);
    ff8_externals.leviathan_funcs_B64C3C = (DWORD *)get_absolute_value(ff8_externals.sub_B64B80, 0xBF);
    ff8_externals.mag_data_palette_sub_B66560 = get_relative_call(ff8_externals.leviathan_funcs_B64C3C[FF8BattleEffectOpcode::UploadPalette75], 0x13);
    ff8_externals.effect_struct_27973EC = (DWORD **)get_absolute_value(ff8_externals.mag_data_palette_sub_B66560, 0x4);
    ff8_externals.mag_data_dword_2798A68 = (uint8_t **)get_absolute_value(ff8_externals.mag_data_palette_sub_B66560, 0x19);
    ff8_externals.effect_struct_2797624 = (DWORD **)get_absolute_value(ff8_externals.mag_data_palette_sub_B66560, 0x28);
    ff8_externals.battle_set_action_upload_raw_palette_sub_B666F0 = get_relative_call(ff8_externals.leviathan_funcs_B64C3C[FF8BattleEffectOpcode::UploadPalette75], 0xD4);
    ff8_externals.battle_set_action_upload_raw_palette_sub_B66400 = get_relative_call(ff8_externals.battle_set_action_upload_raw_palette_sub_B666F0, 0x141);

    ff8_externals.sub_B63230 = get_relative_call(ff8_externals.leviathan_funcs_B64C3C[FF8BattleEffectOpcode::UploadTexture39], 0x9);
    ff8_externals.mag_data_texture_sub_B66560 = get_relative_call(ff8_externals.sub_B63230, 0xA);
    ff8_externals.dword_27973E8 = (BYTE **)get_absolute_value(ff8_externals.mag_data_texture_sub_B66560, 0x8F);

    ff8_externals.load_magic_data_sub_571B80 = get_relative_call(ff8_externals.func_off_battle_effect_textures_50AF93[0], 0x5);
    ff8_externals.load_magic_data_sub_571900 = get_relative_call(ff8_externals.load_magic_data_sub_571B80, 0x1E);
    ff8_externals.load_magic_data_sub_5718E0 = get_relative_call(ff8_externals.func_off_battle_effect_textures_50AF93[198], 0x5);

    ff8_externals.sub_84D110 = get_absolute_value(ff8_externals.func_off_battle_effects_C81774[FF8BattleEffect::Scan], 0x28);
    ff8_externals.sub_84D1F0 = get_absolute_value(ff8_externals.sub_84D110, 0x14);
    ff8_externals.sub_84D230 = get_absolute_value(ff8_externals.sub_84D1F0, 0x9);
    ff8_externals.sub_84D2C0 = get_absolute_value(ff8_externals.sub_84D230, 0xC);
    ff8_externals.sub_84D4B0 = get_absolute_value(ff8_externals.sub_84D2C0, 0x3C);
    ff8_externals.sub_84F2A0 = get_absolute_value(ff8_externals.sub_84D4B0, 0x39);
    ff8_externals.sub_84F860 = get_absolute_value(ff8_externals.sub_84F2A0, 0x14);
    ff8_externals.sub_84F8D0 = get_absolute_value(ff8_externals.sub_84F860, 0xD);
    ff8_externals.scan_get_text_sub_B687C0 = get_relative_call(ff8_externals.sub_84F8D0, 0x88);
    ff8_externals.battle_entities_1D27BCB = get_absolute_value(ff8_externals.scan_get_text_sub_B687C0, 0x18);
    ff8_externals.scan_text_positions = get_absolute_value(ff8_externals.scan_get_text_sub_B687C0, 0x20);
    ff8_externals.scan_text_data = get_absolute_value(ff8_externals.scan_get_text_sub_B687C0, 0x27);
    uint32_t scan_viewer_setup = get_relative_call(ff8_externals.sub_84F8D0, 0xF7);
    ff8_externals.scan_get_camera_row = get_relative_call(scan_viewer_setup, 0x51);
    uint32_t scan2_root = get_absolute_value(ff8_externals.func_off_battle_effects_C81774[FF8BattleEffect::Scan2], 0x28);
    uint32_t scan2_root_spawn_emitter = get_absolute_value(scan2_root, 0x14);
    uint32_t scan2_emitter = get_absolute_value(scan2_root_spawn_emitter, 0x9);
    uint32_t scan2_emitter_spawn_scanner = get_absolute_value(scan2_emitter, 0xC);
    uint32_t scan2_scanner = get_absolute_value(scan2_emitter_spawn_scanner, 0x22);
    uint32_t scan2_scanner_spawn_camera = get_absolute_value(scan2_scanner, 0xD);
    uint32_t scan2_camera = get_absolute_value(scan2_scanner_spawn_camera, 0xE);
    uint32_t scan2_camera_setup = get_absolute_value(scan2_camera, 0xD);
    ff8_externals.scan2_get_camera_row = get_relative_call(scan2_camera_setup, 0xC);
    ff8_externals.get_card_name = get_relative_call(ff8_externals.sub_4EFCD0, 0x89);
    ff8_externals.card_name_positions = get_absolute_value(ff8_externals.get_card_name, 0xB);

    ff8_externals.battle_menu_loop_4A2690 = get_absolute_value(ff8_externals.battle_main_loop, 0x216);
    ff8_externals.battle_menu_sub_4A6660 = get_relative_call(ff8_externals.battle_menu_loop_4A2690, 0xAF);
    ff8_externals.battle_menu_sub_4A3D20 = get_relative_call(ff8_externals.battle_menu_sub_4A6660, 0);
    ff8_externals.battle_menu_sub_4A3EE0 = get_relative_call(ff8_externals.battle_menu_sub_4A3D20, 0x12A);
    ff8_externals.battle_menu_sub_4A4950 = get_relative_call(ff8_externals.battle_menu_sub_4A3D20, 0x139);
    ff8_externals.battle_menu_sub_4A5800 = get_relative_call(ff8_externals.battle_menu_sub_4A4950, 0x2BD);
    ff8_externals.battle_menu_add_exp_and_stat_bonus_496CB0 = (int (*)(int, uint16_t))get_relative_call(ff8_externals.battle_menu_sub_4A3EE0, 0x581);
    ff8_externals.character_data_1CFE74C = (byte *)get_absolute_value((uint32_t)ff8_externals.battle_menu_add_exp_and_stat_bonus_496CB0, 0xD);
    ff8_externals.battle_sub_485160 = get_relative_call(ff8_externals.sub_47CCB0, 0xB18);
    ff8_externals.battle_sub_48FE20 = get_relative_call(ff8_externals.battle_sub_485160, 0x91);
    ff8_externals.battle_sub_494410 = get_relative_call(ff8_externals.battle_sub_48FE20, FF8_US_VERSION ? 0x139C : (JP_VERSION ? 0x1300 : (FF8_SP_VERSION ? 0x130B : (FF8_IT_VERSION ? 0x1321 : (FF8_DE_VERSION ? 0x1338 : 0x1301)))));
    ff8_externals.battle_sub_494AF0 = (void (*)(int, int, int, int))get_relative_call(ff8_externals.battle_sub_494410, 0x525);

    uint32_t battle_damage_dispatch = get_relative_call(ff8_externals.battle_sub_48FE20, 0x858);
    uint32_t battle_mark_enemy_scanned = get_relative_call(battle_damage_dispatch, 0x311);
    ff8_externals.battle_enemy_scanned_read_operand = battle_damage_dispatch + 0x2F2;
    ff8_externals.battle_enemy_scanned_write_operand = battle_mark_enemy_scanned + 0x26;

    ff8_externals.fps_limiter = get_relative_call(ff8_externals.field_main_loop, 0x261);
    if (JP_VERSION)
    {
        ff8_externals.fps_limiter = get_relative_call(ff8_externals.fps_limiter, 0x0);
    }
    ff8_externals.time_volume_change_related_1A78BE0 = (double *)get_absolute_value(ff8_externals.fps_limiter, 0x3F);
    ff8_externals.menu_main_loop = get_absolute_value(ff8_externals.main_loop, JP_VERSION ? 0x514 : 0x526);
    ff8_externals.menu_timestamp = (uint64_t *)get_absolute_value(ff8_externals.menu_main_loop, 0x166);
    ff8_externals.menu_frame_time = (double *)get_absolute_value(ff8_externals.menu_main_loop, 0x18F);

    ff8_externals.field_vars_stack_1CFE9B8 = get_absolute_value(ff8_externals.opcode_pshm_w, 0x1E);

    common_externals.current_triangle_id = 0x0;
    common_externals.field_game_moment = (WORD *)(ff8_externals.field_vars_stack_1CFE9B8 + 0x100); // 0x1CFEAB8
}

void ff8_data()
{
    num_modes = sizeof(ff8_modes) / sizeof(ff8_modes[0]);

    ff8_find_externals();

    memcpy(modes, ff8_modes, sizeof(ff8_modes));

    text_colors[TEXTCOLOR_GRAY] = 0x08;
    text_colors[TEXTCOLOR_BLUE] = 0x01;
    text_colors[TEXTCOLOR_RED] = 0x04;
    text_colors[TEXTCOLOR_PINK] = 0x05;
    text_colors[TEXTCOLOR_GREEN] = 0x02;
    text_colors[TEXTCOLOR_LIGHT_BLUE] = 0x09;
    text_colors[TEXTCOLOR_YELLOW] = 0x0E;
    text_colors[TEXTCOLOR_WHITE] = 0x0F;
}
