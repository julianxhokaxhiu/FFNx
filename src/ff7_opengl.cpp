/****************************************************************************/
//    Copyright (C) 2009 Aali132                                            //
//    Copyright (C) 2018 quantumpencil                                      //
//    Copyright (C) 2018 Maxime Bacoux                                      //
//    Copyright (C) 2020 myst6re                                            //
//    Copyright (C) 2020 Chris Rizzitello                                   //
//    Copyright (C) 2020 John Pritchard                                     //
//    Copyright (C) 2026 Julian Xhokaxhiu                                   //
//    Copyright (C) 2023 Cosmos                                             //
//    Copyright (C) 2023 Marcin 'Maki' Gomulak                              //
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

#include "cfg.h"
#include "ff7.h"
#include "log.h"
#include "patch.h"
#include "ff7/defs.h"
#include "ff7/universal_buttons.h"
#include "ff7/psx_japanese_font.h"
#include "ff7/psx_japanese_text.h"
#include "ff7/psx_menu.h"
#include "ff7/multilanguage.h"
#include "ff7_data.h"
#include "ff7/widescreen.h"
#include "ff7/time.h"
#include "ff7/starfield.h"
#include "ff7/battle/defs.h"
#include "ff7/field/defs.h"
#include "ff7/world/defs.h"

unsigned char midi_fix[] = {0x8B, 0x4D, 0x14};
WORD snowboard_fix[] = {0x0F, 0x10, 0x0F};

static int ff7_get_psx_graphics_mode()
{
    return 0;
}

static int ff7_query_repeatable_input(int mask)
{
    if (*ff7_externals.input_repeat_interval == 0)
        return ff7_externals.get_button_held(mask);

    // A fresh press opens the shared gate, but must not repeat other held buttons.
    if (*ff7_externals.input_repeat_active == 0)
        return ff7_externals.get_button_pressed(mask);

    return ff7_externals.get_button_held(mask) ? *ff7_externals.input_repeat_gate : 0;
}

static ff7_polygon_set *ff7_swirl_update_60fps(ff7_game_obj *game_object, int update)
{
    const auto native_update = reinterpret_cast<ff7_polygon_set *(*)(ff7_game_obj *, int)>(ff7_externals.swirl_loop_sub_4026D4);
    auto &animation = *ff7_externals.swirl_animation;
    static ff7_swirl_animation previous;
    static uint32_t last_frame;
    static bool first_frame = true;
    static bool midpoint = false;
    static bool next_midpoint = false;

    if (!update)
    {
        first_frame = true;
        next_midpoint = false;
        return native_update(game_object, update);
    }
    if (first_frame || last_frame != frame_counter)
    {
        first_frame = false;
        last_frame = frame_counter;
        midpoint = next_midpoint;
        next_midpoint = !next_midpoint;
    }
    if (!midpoint)
    {
        previous = animation;
        return native_update(game_object, update);
    }

    const auto saved = animation;
    // Native drawing uses the transform before advancing it to the next tick.
    animation.rotation.z = (int(previous.rotation.z) + saved.rotation.z) / 2;
    animation.scale.x = (previous.scale.x + saved.scale.x) / 2;
    animation.scale.y = (previous.scale.y + saved.scale.y) / 2;
    --animation.frame_count;
    if (saved.frame_count >= 46)
    {
        // Execute the native color update even at the first halfway fade step.
        animation.frame_count = saved.frame_count == 46 ? 46 : saved.frame_count - 1;
        animation.fade = (saved.fade > 2 ? saved.fade - 2 : 0) + 4;
    }
    auto *result = native_update(game_object, update);
    animation = saved;
    return result;
}

static int ff7_swirl_draw_quad(const uint8_t *quad, ff7_graphics_object *graphics_object)
{
    const int result = ff7_externals.swirl_draw_quad(quad, graphics_object);
    nvertex *vertices = reinterpret_cast<nvertex *>(graphics_object->vertex_transform);

    // PSX UV endpoints are inclusive; triangles need the outer texel boundaries.
    vertices[1].u += graphics_object->u_offset;
    vertices[3].u += graphics_object->u_offset;
    vertices[2].v += graphics_object->v_offset;
    vertices[3].v += graphics_object->v_offset;
    if (quad[12] == 1)
    {
        vertices[0].u = 0.0f;
        vertices[2].u = 0.0f;
    }
    return result;
}

uint32_t ff7_credits_loop_gfx_begin_scene(uint32_t unknown, struct game_obj *game_object)
{
    if (drawFFNxLogoFrame(game_object))
    {
        if (ff7_externals.get_button_pressed(-1))
        {
            stopDrawFFNxLogo();
        }

        return 0;
    }

    return common_begin_scene(unknown, game_object);
}

void ff7_init_hooks(struct game_obj *_game_object)
{
    struct ff7_game_obj *game_object = (struct ff7_game_obj *)_game_object;

    common_externals.add_texture_format = game_object->externals->add_texture_format;
    common_externals.assert_calloc = game_object->externals->assert_calloc;
    common_externals.assert_malloc = game_object->externals->assert_malloc;
    common_externals.assert_free = game_object->externals->assert_free;
    common_externals.create_palette_for_tex = game_object->externals->create_palette_for_tex;
    common_externals.create_texture_format = game_object->externals->create_texture_format;
    common_externals.create_texture_set = game_object->externals->create_texture_set;
    common_externals.generic_light_polygon_set = game_object->externals->generic_light_polygon_set;
    common_externals.generic_load_group = game_object->externals->generic_load_group;
    common_externals.get_game_object = game_object->externals->get_game_object;
    ff7_externals.sub_6A2865 = game_object->externals->sub_6A2865;
    common_externals.make_pixelformat = game_object->externals->make_pixelformat;

    ff7_data(game_object);

    if (ff7_psx_mode)
        replace_function(ff7_externals.get_graphics_mode, ff7_get_psx_graphics_mode);

    ff7_init_menu_gauge_hooks();

    ff7::starfield::init(game_object);

    replace_function(ff7_externals.input_query_repeatable, ff7_query_repeatable_input);

    // Fix CTRL button status check
    const unsigned char quit_modifier_fix[] = {0xC1, 0xE9, 0x1F};
    memcpy_code((uint32_t)common_externals.engine_wndproc + 0x1D7, quit_modifier_fix, sizeof(quit_modifier_fix));

    if (game_width == 1280)
        MessageBoxA(gameHwnd, "Using this driver with the old high-res patch is NOT recommended, there will be glitches.", "Warning", 0);

    game_object->d3d2_flag = 1;
    game_object->nvidia_fix = 0;

    // Load Models atoi function
    replace_call_function(ff7_externals.field_load_models_atoi, ff7_field_load_models_atoi);

    // DirectInput hack, try to reacquire on any error
    memset_code(ff7_externals.dinput_getdata2 + 0x65, 0x90, 9);
    memset_code((uint32_t)common_externals.dinput_acquire_keyboard + 0x31, 0x90, 5);

    // Allow mouse cursor to be shown
    replace_function(ff7_externals.dinput_createdevice_mouse, noop);

    if (enable_external_mesh)
    {
        // TODO: Comment this if Chocobo's not visible in race
        replace_function(ff7_externals.draw_3d_model, draw_3d_model_smooth_skinning);
        // replace_function(ff7_externals.battle_sub_684CC6, battle_sub_684CC6);
        replace_function((uint32_t)ff7_externals.free_polygon_data, free_polygon_data);
    }
    else
    {
        // TODO: Comment this if Chocobo's not visible in race
        // replace_function(ff7_externals.draw_3d_model, draw_3d_model);
    }

    // sub_6B27A9 hack, replace d3d code
    memset_code((uint32_t)ff7_externals.sub_6B27A9 + 25, 0x90, 6);
    replace_function(ff7_externals.sub_6B26C0, draw_single_triangle);
    replace_function(ff7_externals.sub_6B2720, sub_6B2720);

    // replace framebuffer access routine with our own version
    replace_function(ff7_externals.sub_673F5C, sub_673F5C);

    for (uint32_t offset : {0x609, 0x63C, 0x675, 0x6A7})
        replace_call_function(ff7_externals.swirl_loop_sub_4026D4 + offset, ff7_swirl_draw_quad);

    replace_function(ff7_externals.destroy_d3d2_indexed_primitive, destroy_d3d2_indexed_primitive);

    replace_function(ff7_externals.load_animation, load_animation);
    replace_function(ff7_externals.read_battle_hrc, read_battle_hrc);
    replace_function(common_externals.destroy_tex_header, destroy_tex_header);
    replace_function(ff7_externals.load_p_file, load_p_file);
    replace_function(common_externals.load_tex_file, load_tex_file);

    // The game reads pc_name as maxbitsperpixel: compare it unsigned, for names above 2 GB (jg -> ja)
    patch_code_byte(ff7_externals.match_texture_format_sub_686C89 + 0xCA, 0x87);

    replace_function(ff7_externals.field_load_textures, ff7::field::field_load_textures);
    replace_function(ff7_externals.field_layer1_pick_tiles, ff7::field::field_layer1_pick_tiles);
    replace_function(ff7_externals.field_layer2_pick_tiles, ff7::field::field_layer2_pick_tiles);
    replace_function(ff7_externals.field_layer3_pick_tiles, ff7::field::field_layer3_pick_tiles);
    replace_function(ff7_externals.field_layer4_pick_tiles, ff7::field::field_layer4_pick_tiles);
    patch_code_byte(ff7_externals.field_draw_everything + 0xE2, 0x1D);
    patch_code_byte(ff7_externals.field_draw_everything + 0x353, 0x1D);
    replace_function(ff7_externals.open_flevel_siz, ff7::field::field_open_flevel_siz);
    replace_function(ff7_externals.field_init_scripted_bg_movement, ff7::field::field_init_scripted_bg_movement);
    replace_function(ff7_externals.field_update_scripted_bg_movement, ff7::field::field_update_scripted_bg_movement);

    replace_function(ff7_externals.get_equipment_stats, get_equipment_stats);

    replace_function(common_externals.open_file, open_file);
    replace_function(common_externals.read_file, read_file);
    replace_function(common_externals.__read_file, __read_file);
    replace_function(ff7_externals.__read, __read);
    replace_function(common_externals.write_file, write_file);
    replace_function(common_externals.close_file, close_file);
    replace_function(common_externals.get_filesize, get_filesize);
    replace_function(common_externals.tell_file, tell_file);
    replace_function(common_externals.seek_file, seek_file);
    replace_function(ff7_externals.open_lgp_file, open_lgp_file);
    replace_function(ff7_externals.lgp_chdir, lgp_chdir);
    replace_function(ff7_externals.lgp_open_file, lgp_open_file);
    replace_function(ff7_externals.lgp_read, lgp_read);
    replace_function(ff7_externals.lgp_read_file, lgp_read_file);
    replace_function(ff7_externals.lgp_get_filesize, lgp_get_filesize);
    replace_function(ff7_externals.lgp_seek_file, lgp_seek_file);

    replace_function(ff7_externals.magic_thread_start, ff7::battle::magic_thread_start);
    ff7::battle::battle_hook_init();

    replace_function(ff7_externals.kernel2_reset_counters, kernel2_reset_counters);
    replace_function(ff7_externals.kernel2_add_section, kernel2_add_section);
    replace_function(ff7_externals.kernel2_get_text, kernel2_get_text);
    patch_code_uint((uint32_t)ff7_externals.kernel_load_kernel2 + 0x1D, 20 * 65536);
    replace_call_function(ff7_externals.kernel_init + 0x1FD, ff7_load_kernel2_wrapper);
    replace_call_function(ff7_externals.battle_scene_bin_sub_5D1050 + 0x85, ff7::battle::load_scene_bin_chunk);

    replace_function(ff7_externals.read_field_file, ff7_read_field_file);

    // prevent FF7 from stopping the movie when the window gets unfocused
    replace_function(ff7_externals.wm_activateapp, ff7_wm_activateapp);

    // required for the soft reset
    replace_function(ff7_externals.engine_exit_game_mode_sub_666C78, ff7_engine_exit_game_mode);

    // required to fix missing gameover music and broken menu sound after playing it
    replace_call_function(ff7_externals.on_gameover_enter, ff7_on_gameover_enter);
    replace_call_function(ff7_externals.on_gameover_exit, ff7_on_gameover_exit);

    // Disable DirectSound creation when using the external SFX layer
    // TODO: We need to hook more functions in the engine as it causes crashes around the game the way it is now.
    // if (use_external_sfx)
    // {
    // 	replace_function(common_externals.directsound_create, ff7_dsound_create);
    // 	replace_function(common_externals.directsound_release, ff7_dsound_release);
    // 	replace_function(common_externals.directsound_createsoundbuffer, ff7_dsound_createsoundbuffer);
    // }

    // ##################################
    // animation glitch fixes
    // ##################################

    // phoenix camera animation glitch
    memset_code(ff7_externals.run_phoenix_main_loop_516297 + 0x3A5, 0x90, 49);
    memset_code(ff7_externals.run_phoenix_main_loop_516297 + 0x3F7, 0x90, 49);

    // ##################################
    // bugfixes to enhance game stability
    // ##################################

    // chocobo crash fix
    memset_code(ff7_externals.chocobo_fix - 12, 0x90, 36);

    // midi transition crash fix
    memcpy_code(ff7_externals.midi_fix, midi_fix, sizeof(midi_fix));
    memset_code(ff7_externals.midi_fix + sizeof(midi_fix), 0x90, 18 - sizeof(midi_fix));

    // snowboard crash fix
    memcpy(ff7_externals.snowboard_fix, snowboard_fix, sizeof(snowboard_fix));

    // coaster aim fix
    patch_code_byte(ff7_externals.coaster_sub_5EE150 + 0x129, 5);
    patch_code_byte(ff7_externals.coaster_sub_5EE150 + 0x14A, 5);
    patch_code_byte(ff7_externals.coaster_sub_5EE150 + 0x16D, 5);
    patch_code_byte(ff7_externals.coaster_sub_5EE150 + 0x190, 5);

    // condor minigame load unit textures fix
    replace_call_function(ff7_externals.sub_5F342C + 0x66E, ff7_condor_fix_unit_texture_load);
    replace_call_function(ff7_externals.sub_5F342C + 0x7B9, ff7_condor_fix_unit_texture_load);
    replace_call_function(ff7_externals.sub_5F342C + 0x904, ff7_condor_fix_unit_texture_load);
    replace_call_function(ff7_externals.sub_5F342C + 0x977, ff7_condor_fix_unit_texture_load);
    replace_call_function(ff7_externals.sub_5F342C + 0x9EA, ff7_condor_fix_unit_texture_load);
    replace_call_function(ff7_externals.sub_5F342C + 0xA35, ff7_condor_fix_unit_texture_load);

    // ##################################
    // menu UI glitch fix
    // ##################################
    replace_call_function(ff7_externals.battle_set_do_render_menu_call, ff7::battle::battle_menu_enter);

    // #####################
    // widescreen / uncrop
    // #####################
    if (widescreen_enabled || enable_uncrop)
        ff7_widescreen_hook_init();

    if (enable_time_cycle)
        ff7::time_hook_init();

    // #####################
    // new timer calibration
    // #####################

    // replace time diff
    replace_function((uint32_t)common_externals.diff_time, qpc_diff_time);

    if (ff7_fps_limiter >= FPS_LIMITER_DEFAULT)
    {
        ff7_set_main_loop(MODE_GAMEOVER, (uint32_t)ff7_gameover_main_loop);
        patch_code_uint((uint32_t)game_object->engine_loop_obj.main_loop + ff7_gameover_main_loop_offset, (uint32_t)ff7_gameover_main_loop);
        // replace rdtsc timing
        replace_function((uint32_t)common_externals.get_time, qpc_get_time);

        // override the timer calibration
        QueryPerformanceFrequency((LARGE_INTEGER *)&game_object->_countspersecond);
        game_object->countspersecond = (double)game_object->_countspersecond;

        replace_function(ff7_externals.fps_limiter_swirl, ff7_limit_fps);
        replace_function(ff7_externals.fps_limiter_battle, ff7_limit_fps);
        replace_function(ff7_externals.fps_limiter_coaster, ff7_limit_fps);
        replace_function(ff7_externals.fps_limiter_condor, ff7_limit_fps);
        replace_function(ff7_externals.fps_limiter_field, ff7_limit_fps);
        replace_function(ff7_externals.fps_limiter_highway, ff7_limit_fps);
        replace_function(ff7_externals.fps_limiter_snowboard, ff7_limit_fps);
        replace_function(ff7_externals.fps_limiter_worldmap, ff7_limit_fps);
        replace_function(ff7_externals.fps_limiter_chocobo, ff7_limit_fps);
        replace_function(ff7_externals.fps_limiter_submarine, ff7_limit_fps);
        replace_function(ff7_externals.fps_limiter_credits, ff7_limit_fps);
        replace_function(ff7_externals.fps_limiter_menu, ff7_limit_fps);

        if (ff7_fps_limiter >= FPS_LIMITER_30FPS)
        {
            battle_frame_multiplier = (ff7_fps_limiter == FPS_LIMITER_30FPS) ? 2 : 4;

            patch_divide_code<byte>(ff7_externals.battle_fps_menu_multiplier, battle_frame_multiplier); // Works perfectly only in 30 FPS

            ff7::battle::camera_hook_init();
            ff7::battle::animations_hook_init();

            if (ff7_fps_limiter == FPS_LIMITER_60FPS)
            {
                common_frame_multiplier = 2;

                static const double swirl_fps = 60.0;
                patch_code_dword(ff7_externals.swirl_enter_40164E + 0x181, (uint32_t)&swirl_fps);
                patch_code_byte(ff7_externals.swirl_main_loop + 0x79, 6);
                patch_code_byte(ff7_externals.swirl_main_loop + 0x184, 6);
                for (uint32_t offset : {0xC9, 0x124})
                    replace_call_function(ff7_externals.swirl_main_loop + offset, ff7_swirl_update_60fps);
                // 1 - sqrt(1 - 64/255): preserve approximately the native trail decay at twice the draw rate.
                patch_code_dword((uint32_t)ff7_externals.swirl_draw_quad + 0x9, 34);
            }
        }
    }

    // World fix (60 FPS, night cycle, external mesh)
    ff7::world::world_hook_init();

    // Field FPS fix (60FPS, 30FPS movies)
    ff7::field::ff7_field_hook_init();

    // ##########################
    // field eye to model mapping
    // ##########################
    replace_function(ff7_externals.field_models_eye_to_model, ff7::field::ff7_field_models_eye_to_model);

    // #####################
    // red XIII eye blinking
    // #####################
    byte ff7_redxiii_eye_fix[] = "\xEC\x79\x90\x00\x00\x00\x00\x00";
    memcpy_code((uint32_t)ff7_externals.field_models_eye_blink_buffer + 0x58, ff7_redxiii_eye_fix, sizeof(ff7_redxiii_eye_fix) - 1);

    // ##################
    // field eye blinking
    // ##################
    replace_function(uint32_t(ff7_externals.field_blink_3d_model_649B50), ff7::field::ff7_field_blink_eye_sub_649B50);
    // allow eye condition to always match
    memset_code(ff7_externals.opcode_kawai + 0x275, 0x90, 6);
    memset_code(ff7_externals.opcode_kawai + 0x294, 0x90, 2);
    // allow up to 128 eyes
    memset_code(ff7_externals.opcode_kawai + 0x286, 0x7F, 1);
    memset_code(ff7_externals.opcode_kawai + 0x2A1, 0x7F, 1);

    // #####################
    // field vertical center
    // #####################
    if (ff7_field_center || widescreen_enabled)
    {
        if (ff7_psx_mode)
        {
            patch_code_byte(ff7_externals.field_init_viewport_values + 0x194, ff7_field_center_offset);
            patch_code_int(ff7_externals.field_init_viewport_values + 0x157, 120);
        }
        else
        {
            patch_code_byte(ff7_externals.field_init_viewport_values + 0x35, 2 * ff7_field_center_offset);
            patch_code_int(ff7_externals.field_init_viewport_values + 0x6E, 240);
        }
    }

    // ########################
    // field direct color black
    // ########################
    patch_code_short(uint32_t(ff7_externals.field_convert_type2_layers) + 0xE3, 0x8000);

    // #####################
    // worldmap footsteps
    // #####################
    if (ff7_footsteps)
        replace_call_function(ff7_externals.world_update_player_74EA48 + 0xCDF, ff7::world::world_update_model_movement);

    // #####################
    // worldmap fx effects ( forest trail, ocean trail with highwind, etc. )
    // #####################
    switch (version)
    {
    case VERSION_FF7_102_US:
        patch_code_byte(reinterpret_cast<uint32_t>(ff7_externals.world_submit_draw_effects_75C283) + 0x2A8, 0x8);
        break;
    case VERSION_FF7_102_DE:
        patch_code_byte(reinterpret_cast<uint32_t>(ff7_externals.world_submit_draw_effects_75C283) + 0x2A8, 0x20);
        break;
    case VERSION_FF7_102_FR:
        patch_code_byte(reinterpret_cast<uint32_t>(ff7_externals.world_submit_draw_effects_75C283) + 0x2A8, 0x50);
        break;
    case VERSION_FF7_102_SP:
        patch_code_byte(reinterpret_cast<uint32_t>(ff7_externals.world_submit_draw_effects_75C283) + 0x2A8, 0xB0);
        break;
    }

    // #####################
    // battle toggle
    // #####################
    replace_call_function(ff7_externals.field_battle_toggle, ff7_toggle_battle_field);
    replace_call_function(ff7_externals.worldmap_battle_toggle, ff7_toggle_battle_worldmap);

    // #####################
    // auto attack toggle
    // #####################
    replace_call_function(ff7_externals.battle_menu_update_6CE8B3 + 0xD9, ff7_battle_menu_sub_6DB0EE);
    replace_call_function(ff7_externals.handle_actor_ready + 0x187, ff7_set_battle_menu_state_data_at_full_atb);

    // #####################
    // gamepad
    // #####################
    replace_function(ff7_externals.get_gamepad, ff7_get_gamepad);
    replace_function(ff7_externals.update_gamepad_status, ff7_update_gamepad_status);

    // ###########################
    // control battle/world camera
    // ###########################
    if (enable_analogue_controls)
    {
        replace_call_function(ff7_externals.battle_sub_42D992 + 0xFB, ff7::battle::update_battle_camera);
        replace_function((uint32_t)ff7_externals.field_clip_with_camera_range_6438F6, ff7::field::ff7_field_clip_with_camera_range);

        // Disable show targets with R2 in battles
        memset_code(ff7_externals.handle_actor_ready + 0xA8, 0x90, 29);
    }

    if (enable_steam_achievements)
        replace_call_function(ff7_externals.menu_sub_6CDA83 + 0x20, ff7_menu_battle_end_sub_6C9543);
    if (ff7_psx_mode)
    {
        if (use_psx_japanese_font())
            name_input_jp_install();
        ff7_init_psx_menu();
    }

    // ###########################
    // japanese text
    // ###########################
    // The menu loader also owns the universal field-button atlas for every language. Multi-font
    // glyph submission and flushing remain limited to JP and multibyte translations.
    replace_function((uint32_t)ff7_externals.engine_load_menu_graphics_objects_6C1468, engine_load_menu_graphics_objects_6C1468);
    const bool psx_japanese = use_psx_japanese_font();
    if (psx_japanese)
    {
        replace_function(ff7_externals.psx_japanese_field_text, psx_japanese_draw_field);
        replace_function(ff7_externals.psx_japanese_menu_text, psx_japanese_draw_text);
        replace_function(ff7_externals.psx_japanese_menu_character, psx_japanese_draw_character);
        replace_function(ff7_externals.psx_japanese_menu_width, psx_japanese_text_width);
        for (uint32_t call : ff7_externals.psx_japanese_font_draw_calls)
            replace_call_function(call, call == ff7_externals.psx_japanese_font_draw_calls[0] ? draw_psx_japanese_field_graphics : draw_psx_japanese_graphics);
        replace_call_function(ff7_externals.psx_japanese_font_reset_call, reset_psx_japanese_graphics);
        replace_function((uint32_t)ff7_externals.draw_text_top_display_6D1CC0, draw_text_top_display_6D1CC0_jp);
        replace_call_function(ff7_externals.chocobo_populate_race_data_call_77C448, chocobo_populate_race_data_jp);

        // PSX small text advances eight pixels, even in compact menus.
        const uint32_t small_text = get_relative_call(ff7_externals.menu_sub_7212FB, 0xA42);
        patch_code_byte(small_text + 0x8E, 8);
        replace_function((uint32_t)ff7_externals.menu_sub_6FAC38, psx_japanese_draw_small_character);
    }
    else if (ff7_japanese_edition || ff7_multibyte_font)
    {
        replace_function((uint32_t)ff7_externals.common_submit_draw_char_from_buffer_6F564E, common_submit_draw_char_from_buffer_6F564E_jp);
        replace_function(ff7_externals.sub_6F54A2, sub_6F54A2_jp);
        // jafont glyph FLUSH + field char submitter — without these, multibyte glyphs queue but never draw
        replace_function(ff7_externals.field_submit_draw_text_640x480_6E706D, field_submit_draw_text_640x480_6E706D_jp);
        replace_function((uint32_t)ff7_externals.field_draw_text_boxes_and_text_graphics_object_6ECA68, field_draw_text_boxes_and_text_graphics_object_6ECA68_jp);
        replace_function((uint32_t)ff7_externals.menu_draw_everything_6CC9D3, menu_draw_everything_6CC9D3_jp);
        replace_function((uint32_t)ff7_externals.battle_draw_menu_everything_6CEE84, battle_draw_menu_everything_6CEE84_jp);
        replace_function((uint32_t)ff7_externals.main_menu_draw_everything_maybe_6C0B91, main_menu_draw_everything_maybe_6C0B91_jp);
        // battle top-display bar (draw_text_top_display_6D1CC0): shares the same per-char draw path as the
        // rest of multibyte text. Without this hook, English-exe ff7_multibyte_font mode (Arabic) falls through
        // to the vanilla single-byte draw for this specific bar -> Arabic byte codes get reinterpreted as
        // vanilla Latin glyph indices -> garbled text (2026-07-09, reported in-battle). Moved here (out of
        // the ff7_japanese_edition-only block below) since it's needed by BOTH JP edition and ff7_multibyte_font.
        replace_function((uint32_t)ff7_externals.draw_text_top_display_6D1CC0, draw_text_top_display_6D1CC0_jp);
    }
    else
    {
        // Native text keeps the original renderer. Pass its frame to the universal F6-F9 submitter
        // by replacing `mov/push graphics_object; push 1; call; add esp, 8` in place.
        byte submit_vanilla_prompt_patch[] = {
            0xFF, 0x75,
            0xE0, // push [ebp-0x20] (graphics_object)
            0x6A,
            0x01, // push 1 (use_alpha)
            0x55, // push ebp (caller_frame)
            0xE8, 0x00, 0x00, 0x00,
            0x00, // call universal_buttons_submit_vanilla_prompt
            0x83, 0xC4,
            0x0C, // add esp, 12
        };
        uint32_t submit_vanilla_prompt_address = ff7_externals.field_submit_draw_text_640x480_6E706D + 0x36E;
        memcpy_code(submit_vanilla_prompt_address, submit_vanilla_prompt_patch, sizeof(submit_vanilla_prompt_patch));
        replace_call(submit_vanilla_prompt_address + 0x6, universal_buttons_submit_vanilla_prompt);
        if (ff7_psx_mode)
        {
            const uint32_t low_text = get_relative_call(ff7_externals.field_submit_and_draw_text_box_and_text_6EBF2C, 0x8DA);
            const uint32_t submit = low_text + 0x372;
            constexpr byte arguments[] = {0x52, 0x6A, 0x01, 0xE8};
            constexpr byte cleanup[] = {0x83, 0xC4, 0x08};
            if (!low_text || *(uint16_t *)submit != 0x158B || get_absolute_value(submit, 2) != reinterpret_cast<uint32_t>(ff7_externals.menu_win_blend_4_graphics_object_DC104C) || memcmp(reinterpret_cast<const void *>(submit + 6), arguments, sizeof(arguments)) != 0 || get_relative_call(submit, 9) != reinterpret_cast<uint32_t>(common_externals.draw_graphics_object) || memcmp(reinterpret_cast<const void *>(submit + 14), cleanup, sizeof(cleanup)) != 0)
                ffnx_error("FF7 PSX field buttons: native submission site does not match executable version %u.\n", version);
            else
            {
                byte patch[] = {0xFF, 0x35, 0, 0, 0, 0, 0x6A, 0x01, 0x55, 0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x0C};
                memcpy(patch + 2, reinterpret_cast<const void *>(submit + 2), 4);
                memcpy_code(submit, patch, sizeof(patch));
                replace_call(submit + 9, universal_buttons_submit_vanilla_prompt);
            }
        }
        replace_call_function(ff7_externals.field_submit_and_draw_text_box_and_text_6EBF2C + 0xBD, universal_buttons_flush_vanilla_field);
        replace_call_function(ff7_externals.field_submit_and_draw_text_box_and_text_6EBF2C + 0x633, universal_buttons_flush_vanilla_field);
        replace_call_function(ff7_externals.field_draw_everything + 0x3A2, universal_buttons_flush_vanilla_field);
        replace_call_function((uint32_t)ff7_externals.world_wm0_overworld_draw_all_74C179 + 0x23D, universal_buttons_flush_vanilla_field);
        replace_call_function((uint32_t)ff7_externals.world_wm2_underwater_draw_all_74C3F0 + 0x15F, universal_buttons_flush_vanilla_field);
        replace_call_function((uint32_t)ff7_externals.world_wm3_snowstorm_draw_all_74C589 + 0xED, universal_buttons_flush_vanilla_field);
        for (uint32_t offset : {0x174, 0x186, 0x199, 0x1AC, 0x1BE})
            replace_call_function((uint32_t)ff7_externals.field_draw_text_boxes_and_text_graphics_object_6ECA68 + offset, field_draw_graphics_object_full_viewport);
    }
    replace_function((uint32_t)ff7_externals.field_text_box_window_opening_6317A9, field_text_box_window_opening_6317A9_autosize);
    replace_call_function(ff7_externals.world_opcode_message + 0x5A, world_text_box_window_opening_autosize);
    replace_call_function(ff7_externals.world_opcode_ask + 0x5A, world_text_box_window_opening_autosize);
    ff7::battle::battle_text_autosize_init();
    if (!ff7_psx_mode)
    {
        replace_call_function(ff7_externals.chocobo_betting_ui_quad_call, universal_buttons_submit_chocobo_quad);
        for (uint32_t address : ff7_externals.chocobo_gift_text_call_addresses)
            replace_call_function(address, chocobo_draw_text_up);
    }
    if (!ff7_japanese_edition && !psx_japanese)
        replace_call_function(ff7_externals.chocobo_end_scene_call_77B79E, universal_buttons_flush_chocobo);
    if (ff7_japanese_edition && !psx_japanese)
    {
        replace_call_function(ff7_externals.chocobo_end_scene_call_77B79E, chocobo_end_scene_with_jafonts);
        replace_call_function(ff7_externals.chocobo_populate_race_data_call_77C448, chocobo_populate_race_data_jp);
        replace_call_function(ff7_externals.chocobo_name_text_call_776B76, chocobo_draw_text_up);
        replace_function(ff7_externals.menu_draw_with_viewport_6FA12F, menu_draw_with_viewport_6FA12F_jp);
        replace_function(ff7_externals.menu_draw_640x480_6FA347, menu_draw_640x480_6FA347_jp);
        replace_call_function(ff7_externals.flush_battle_text_640x480_6DC1EB + 0x5A, battle_draw_graphics_object_and_jafonts);
        replace_call_function(ff7_externals.flush_battle_text_640x480_6DC1EB + 0x22F, battle_reset_graphics_object_and_jafonts);

        for (uint32_t i = 0; i < ff7_externals.japanese_text_small_glyph_call_count; ++i)
            replace_call_function(ff7_externals.japanese_text_small_glyph_call_addresses[i], common_submit_draw_text_from_buffer_jp);
        replace_call_function(ff7_externals.menu_sub_6DE3DB + 0x392, battle_command_text_width_jp);

        // Match the item/materia cursor stride to the proportional Japanese label spacing.
        patch_code_byte(ff7_externals.menu_shop_loop + 0xC9, 85);

        replace_function((uint32_t)ff7_externals.draw_string_from_buffer_sub_6F5B03, common_submit_draw_text_from_buffer_large_jp);
        replace_call_function(ff7_externals.japanese_text_large_glyph_char_call_6DD3C3, common_submit_draw_char_from_buffer_large_6F564E_jp);
        replace_call_function(ff7_externals.japanese_text_large_glyph_char_call_7193DE, common_submit_draw_char_from_buffer_large_6F564E_jp);
        // replace_function((uint32_t)	ff7_externals.field_text_box_window_paging_631945, field_text_box_window_paging_631945_jp);
        patch_code_byte((uint32_t)ff7_externals.field_dialog_print_table_632C4E, 0xC);
        patch_code_byte((uint32_t)ff7_externals.field_dialog_print_table_632C4E + 0x1, 0xC);
        patch_code_byte((uint32_t)ff7_externals.field_dialog_print_table_632C4E + 0x2, 0xC);
        patch_code_byte((uint32_t)ff7_externals.field_dialog_print_table_632C4E + 0x3, 0xC);
        patch_code_byte((uint32_t)ff7_externals.field_dialog_print_table_632C4E + 0x4, 0xC);

        // 3-mode (hiragana/katakana/eisuu) name-entry screen
        name_input_jp_install();
    }
    if (ff7_externals.menu_sub_6CDE72 && !ff7_psx_mode)
    {
        replace_call_function(ff7_externals.menu_sub_6CDE72 + 0x202, universal_buttons_draw_config_binding);
        replace_call_function(ff7_externals.menu_sub_6CDE72 + 0x4A1, universal_buttons_draw_config_binding);
    }
    if (!ff7_japanese_edition && !ff7_multibyte_font && !psx_japanese)
    {
        replace_call_function((uint32_t)ff7_externals.menu_draw_everything_6CC9D3 + 0xE5, universal_buttons_flush_menu);
        replace_call_function((uint32_t)ff7_externals.menu_draw_everything_6CC9D3 + 0x11F, universal_buttons_flush_menu);
    }
    if (ff7_psx_mode && !psx_japanese)
    {
        bool compatible = true;
        for (uint32_t call : ff7_externals.psx_japanese_font_draw_calls)
            compatible &= *(byte *)call == 0xE8 && (get_relative_call(call, 0) == reinterpret_cast<uint32_t>(ff7_externals.engine_draw_graphics_object) || get_relative_call(call, 0) == reinterpret_cast<uint32_t>(universal_buttons_flush_menu));
        if (compatible)
        {
            for (uint32_t call : ff7_externals.psx_japanese_font_draw_calls)
                replace_call_function(call, universal_buttons_flush_menu);
            replace_call_function(ff7_externals.psx_japanese_font_reset_call, reset_psx_japanese_graphics);
        }
        else
            ffnx_error("FF7 PSX window: native graphics flush calls do not match executable version %u\n", version);
    }

    // ######################
    //  menu rendering fix
    // ######################
    replace_call_function(ff7_externals.timer_menu_sub + 0x72F, ff7_menu_sub_6F5C0C);
    replace_call_function(ff7_externals.timer_menu_sub + 0xD77, ff7_menu_sub_6FAC38);

    // ######################
    //  day night time cycle
    // ######################
    if (enable_time_cycle)
    {
        replace_call_function(ff7_externals.battle_draw_text_ui_graphics_objects_call, ff7::battle::draw_ui_graphics_objects_wrapper);
        replace_call_function(ff7_externals.battle_draw_box_ui_graphics_objects_call, ff7::battle::draw_ui_graphics_objects_wrapper);
    }

    // #############################################
    //  steam save game preservation and other fixes
    // #############################################
    if (steam_edition || ff7_steam_rerelease_edition)
    {
        switch (version)
        {
        case VERSION_FF7_102_US:
            if (steam_edition)
                replace_call_function(ff7_externals.menu_sub_6FEDB0 + 0x1096, ff7_write_save_file);
            // Disable "Normal" setting in Controller section of the Config menu (it softlocks on Steam)
            memset_code(ff7_externals.config_menu_sub + 0x8AC, 0x90, 0xE6);
            break;
        case VERSION_FF7_102_DE:
            if (steam_edition)
                replace_call_function(ff7_externals.menu_sub_6FEDB0 + 0x10B2, ff7_write_save_file);
            // Disable "Normal" setting in Controller section of the Config menu (it softlocks on Steam)
            memset_code(ff7_externals.config_menu_sub + 0x8B3, 0x90, 0xE6);
            break;
        case VERSION_FF7_102_FR:
            if (steam_edition)
                replace_call_function(ff7_externals.menu_sub_6FEDB0 + 0x10B2, ff7_write_save_file);
            // Disable "Normal" setting in Controller section of the Config menu (it softlocks on Steam)
            memset_code(ff7_externals.config_menu_sub + 0x8AC, 0x90, 0xE6);
            break;
        case VERSION_FF7_102_SP:
            if (steam_edition)
                replace_call_function(ff7_externals.menu_sub_6FEDB0 + 0x10FE, ff7_write_save_file);
            // Disable "Normal" setting in Controller section of the Config menu (it softlocks on Steam)
            memset_code(ff7_externals.config_menu_sub + 0x8B3, 0x90, 0xE6);
            break;
        }

        // Restore Steam release behavior on character name screen when using gamepads in Steam Input mode
        // Aali driver used to patch out these three functions to fix this issue
        replace_function(ff7_externals.set_default_input_settings_save, noop);
        replace_function(ff7_externals.keyboard_name_input, noop);
        replace_function(ff7_externals.restore_input_settings, noop);

        // Patch the default config bitmask so that "Customize" controller option is enabled by default
        memset_code(ff7_externals.config_initialize + 0x36, 0x45, 1);
    }

    // ###############################
    //  steam achievement unlock calls
    // ###############################
    if (enable_steam_achievements)
    {
        // BATTLE SQUARE
        replace_call_function(ff7_externals.battle_sub_42A0E7 + 0x78, ff7::battle::load_battle_stage);

        // GIL, MASTER MATERIA, BATTLE WON
        replace_call_function(ff7_externals.battle_enemy_killed_sub_433BD2 + 0x2AF, ff7::battle::battle_sub_5C7F94);
        if (version == VERSION_FF7_102_US)
        {
            replace_call_function(ff7_externals.menu_shop_loop + 0x327B, ff7_get_materia_gil);
        }
        else
        {
            replace_call_function(ff7_externals.menu_shop_loop + 0x3373, ff7_get_materia_gil);
        }
        replace_function(ff7_externals.opcode_increase_gil_call, ff7_opcode_increase_gil_call);

        // 1ST LIMIT BREAK
        replace_function(ff7_externals.display_battle_action_text_sub_6D71FA, ff7::battle::display_battle_action_text_sub_6D71FA);

        // MATERIA GOT
        replace_call_function(ff7_externals.opcode_add_materia_inventory_call + 0x43, ff7_menu_sub_6CBCF3);
        replace_call_function(ff7_externals.menu_sub_705D16 + 0x1729, ff7_menu_sub_6CC17F);
        replace_call_function(ff7_externals.menu_sub_705D16 + 0x1819, ff7_menu_sub_6CC17F);

        // LAST LIMIT BREAK
        replace_function(ff7_externals.menu_decrease_item_quantity, ff7_menu_decrease_item_quantity);

        // GOLD CHOCOBO, YUFFIE, VINCENT: called through update_field_entities
        replace_call_function(ff7_externals.opcode_setbyte + 0x14, ff7_chocobo_field_entity_60FA7D);
        replace_call_function(ff7_externals.opcode_biton + 0x3A, ff7_character_regularly_field_entity_60FA7D);

        // INITIALIZATION AT LOAD SAVE FILE
        switch (version)
        {
        case VERSION_FF7_102_US:
        case VERSION_FF7_102_SP:
            replace_call_function(ff7_externals.menu_sub_7212FB + 0xE9D, ff7_load_save_file);
            break;
        case VERSION_FF7_102_DE:
        case VERSION_FF7_102_FR:
            replace_call_function(ff7_externals.menu_sub_7212FB + 0xEC5, ff7_load_save_file);
            break;
        }

        // For RE-RELEASE edition
        replace_call_function(ff7_externals.battle_loop + 0xB78, ff7_engine_switch_game_loop_sub_666CF2);
        replace_call_function(ff7_externals.chocobo_main_loop + 0x7E, ff7_chocobo_switch_mode_76DB33);
        patch_code_dword(ff7_externals.highway_exit_address_location, (DWORD)ff7_highway_exit_650340);
    }

    replace_call(ff7_externals.credits_main_loop + 0xAC, ff7_credits_loop_gfx_begin_scene);

    // ######################
    //  snowboard .P model vertices limit fix + allow float vertex data type
    // ######################
    replace_function(ff7_externals.snowboard_parse_model_vertices_732159, ff7_snowboard_parse_model_vertices);

    // Multilanguage patch support for 2026 edition
    if (ff7_2026_rerelease && !ff7_japanese_edition)
        ff7::multilanguage::init();
}

struct ff7_gfx_driver *ff7_load_driver(void *_game_object)
{
    struct ff7_gfx_driver *ret = (ff7_gfx_driver *)external_calloc(1, sizeof(*ret));

    ret->init = common_init;
    ret->cleanup = common_cleanup;
    ret->lock = common_lock;
    ret->unlock = common_unlock;
    ret->flip = common_flip;
    ret->clear = common_clear;
    ret->clear_all = common_clear_all;
    ret->setviewport = common_setviewport;
    ret->setbg = common_setbg;
    ret->prepare_polygon_set = common_prepare_polygon_set;
    ret->load_group = common_load_group;
    ret->setmatrix = common_setmatrix;
    ret->unload_texture = common_unload_texture;
    ret->load_texture = common_load_texture;
    ret->palette_changed = common_palette_changed;
    ret->write_palette = common_write_palette;
    ret->blendmode = common_blendmode;
    ret->light_polygon_set = common_light_polygon_set;
    ret->field_64 = common_field_64;
    ret->setrenderstate = common_setrenderstate;
    ret->_setrenderstate = common_setrenderstate;
    ret->__setrenderstate = common_setrenderstate;
    ret->field_74 = common_field_74;
    ret->field_78 = common_field_78;
    ret->draw_deferred = common_draw_deferred;
    ret->field_80 = common_field_80;
    ret->field_84 = common_field_84;
    ret->begin_scene = common_begin_scene;
    ret->end_scene = common_end_scene;
    ret->field_90 = common_field_90;
    ret->setrenderstate_flat2D = common_setrenderstate_2D;
    ret->setrenderstate_smooth2D = common_setrenderstate_2D;
    ret->setrenderstate_textured2D = common_setrenderstate_2D;
    ret->setrenderstate_paletted2D = common_setrenderstate_2D;
    ret->_setrenderstate_paletted2D = common_setrenderstate_2D;
    ret->draw_flat2D = common_draw_2D;
    ret->draw_smooth2D = common_draw_2D;
    ret->draw_textured2D = common_draw_2D;
    ret->draw_paletted2D = common_draw_paletted2D;
    ret->setrenderstate_flat3D = common_setrenderstate_3D;
    ret->setrenderstate_smooth3D = common_setrenderstate_3D;
    ret->setrenderstate_textured3D = common_setrenderstate_3D;
    ret->setrenderstate_paletted3D = common_setrenderstate_3D;
    ret->_setrenderstate_paletted3D = common_setrenderstate_3D;
    ret->draw_flat3D = common_draw_3D;
    ret->draw_smooth3D = common_draw_3D;
    ret->draw_textured3D = common_draw_3D;
    ret->draw_paletted3D = common_draw_paletted3D;
    ret->setrenderstate_flatlines = common_setrenderstate_2D;
    ret->setrenderstate_smoothlines = common_setrenderstate_2D;
    ret->draw_flatlines = common_draw_lines;
    ret->draw_smoothlines = common_draw_lines;
    ret->field_EC = common_field_EC;

    return ret;
}
