/****************************************************************************/
//    Copyright (C) 2009 Aali132                                            //
//    Copyright (C) 2018 quantumpencil                                      //
//    Copyright (C) 2018 Maxime Bacoux                                      //
//    Copyright (C) 2020 myst6re                                            //
//    Copyright (C) 2020 Chris Rizzitello                                   //
//    Copyright (C) 2020 John Pritchard                                     //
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

#include "globals.h"
#include "common.h"
#include "ff8.h"
#include "fake_dd.h"
#include "patch.h"
#include "log.h"
#include "macro.h"
#include "movies.h"
#include "gl.h"
#include "renderer.h"
#include "gamepad.h"
#include "joystick.h"
#include "sdl_gamepad.h"
#include "gamehacks.h"
#include "utils.h"
#include "vibration.h"
#include "ff8/file.h"
#include "ff8/vram.h"
#include "ff8/save_data.h"
#include "ff8/kernel_item.h"
#include "ff8/battle.h"
#include "ff8/field.h"
#include "ff8/sound.h"
#include "ff8/kernel.h"
#include "ff8/remaster.h"
#include "ff8/menu/menu.h"
#include "ff8/esc_menu.h"
#include "ff8/input.h"
#include "metadata.h"
#include "achievement.h"
#include "ff8/widescreen.h"
#include "ff8/world.h"

#include <array>
#include <chrono>
#include <cstring>
#include <vector>

unsigned char texture_reload_fix1[] = {0x5B, 0x5F, 0x5E, 0x5D, 0x81, 0xC4, 0x10, 0x01, 0x00, 0x00};
unsigned char texture_reload_fix2[] = {0x5F, 0x5E, 0x5D, 0x5B, 0x81, 0xC4, 0x8C, 0x00, 0x00, 0x00};
int left_stick_y = 0x80;
int left_stick_x = 0x80;
int right_stick_y = 0x80;
int right_stick_x = 0x80;
static const double ff8_swirl_half_pixel_double = 0.5;
static const float ff8_swirl_half_pixel_float = 0.5f;

std::chrono::time_point<std::chrono::high_resolution_clock> intro_credits_music_start_time;
constexpr int intro_credits_fade_frames = 33;
constexpr int intro_credits_adjusted_frames = 438; // Instead of 374 in the Game
constexpr int intro_credits_frames_between_music_start_and_first_image = 180;

uint8_t *extended_memory = nullptr;
uint16_t *field_current_poly = nullptr;

int (*ff8_opcode_old_battle)(int);

enum class ff8_battle_effect_layout_patch_mode
{
    direct,
    effect_arena,
    effect_arena_push,
    relative_call,
};

struct ff8_battle_effect_layout_patch
{
    uint32_t address;
    uint32_t classic_offset;
    uint32_t remastered_offset;
    ff8_battle_effect_layout_patch_mode mode;
};

static void patch_ff8_remastered_battle_effect_layout()
{
    if (!FF8_US_VERSION)
    {
        ffnx_warning("FF8 Remastered battle effect layout: unsupported game version, skipping.\n");
        return;
    }

    struct runtime_layout_patch
    {
        uint16_t script_id;
        uint32_t remastered_offset;
    };

    static constexpr runtime_layout_patch runtime_patches[] = {
        {623, 0x1DE7AC},
    };

    static const auto process_battle_effect_scripts = []() -> int {
        uint8_t *effect_state = reinterpret_cast<uint8_t *>(*ff8_externals.effect_struct_27973EC);
        const uint16_t script_id = *reinterpret_cast<uint16_t *>(effect_state + 0xA0);

        for (const auto &patch : runtime_patches)
        {
            if (script_id != patch.script_id)
                continue;

            const uint32_t workspace = uint32_t(extended_memory) + 0x200000 + patch.remastered_offset;
            if (*reinterpret_cast<uint32_t *>(effect_state + 0x70) != workspace)
            {
                *reinterpret_cast<uint32_t *>(effect_state + 0x70) = workspace;
                *reinterpret_cast<uint32_t *>(effect_state + 0x74) = workspace;
            }
            break;
        }

        return ff8_externals.battle_process_effect_scripts();
    };

    static const ff8_battle_effect_layout_patch patches[] = {
        {0x58D770, 0x2E000, 0xCE000, ff8_battle_effect_layout_patch_mode::direct},
        {0x58D776, 0x2F800, 0xCF800, ff8_battle_effect_layout_patch_mode::direct},
        {0x58D77B, 0x31800, 0xD1800, ff8_battle_effect_layout_patch_mode::direct},
        {0x58D940, 0x2E000, 0xCE000, ff8_battle_effect_layout_patch_mode::direct},
        {0x58D946, 0x2F800, 0xCF800, ff8_battle_effect_layout_patch_mode::direct},
        {0x58D94B, 0x31800, 0xD1800, ff8_battle_effect_layout_patch_mode::direct},
        {0x58DB20, 0x2E000, 0xCE000, ff8_battle_effect_layout_patch_mode::direct},
        {0x58DB26, 0x2F800, 0xCF800, ff8_battle_effect_layout_patch_mode::direct},
        {0x58DB2B, 0x31800, 0xD1800, ff8_battle_effect_layout_patch_mode::direct},
        {0x58DD00, 0x2E000, 0xCE000, ff8_battle_effect_layout_patch_mode::direct},
        {0x58DD06, 0x2F800, 0xCF800, ff8_battle_effect_layout_patch_mode::direct},
        {0x58DD0B, 0x31800, 0xD1800, ff8_battle_effect_layout_patch_mode::direct},
        {0x5A877E, 0x2A000, 0xCA000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5A8784, 0x2B000, 0xCB000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5A8789, 0x20000, 0xC0000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C0D5B, 0x2C000, 0xCC000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C0D6C, 0x2D000, 0xCD000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C0D78, 0x33000, 0xD3000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C0D7E, 0x2E000, 0xCE000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C0D83, 0x30800, 0xD0800, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C0FF4, 0x10000, 0x40000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C1025, 0x10000, 0x40000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C11EF, 0x10000, 0x40000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C123F, 0x10000, 0x40000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C75A8, 0x20000, 0xC0000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C75C4, 0x24000, 0xC4000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C7851, 0x20000, 0xC0000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C78A6, 0x24000, 0xC4000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C7A09, 0x20000, 0xC0000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C7F61, 0x10000, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x5C7F74, 0x18000, 0x40000, ff8_battle_effect_layout_patch_mode::direct},
        {0x592605, 0x22000, 0x80000, ff8_battle_effect_layout_patch_mode::direct},
        {0x595F8C, 0x22000, 0x80000, ff8_battle_effect_layout_patch_mode::direct},
        {0x596750, 0x22000, 0x80000, ff8_battle_effect_layout_patch_mode::direct},
        {0x59679A, 0x2379C, 0x8179C, ff8_battle_effect_layout_patch_mode::direct},
        {0x5926A2, 0x2200FB8, FF8_GILGAMESH_G_DESCRIPTOR_SOURCE_OFFSET, ff8_battle_effect_layout_patch_mode::effect_arena_push},
        {0x62A7EB, 0x30800, 0xD0800, ff8_battle_effect_layout_patch_mode::direct},
        {0x62A7FC, 0x31800, 0xD1800, ff8_battle_effect_layout_patch_mode::direct},
        {0x62A802, 0x32800, 0xD2800, ff8_battle_effect_layout_patch_mode::direct},
        {0x62A807, 0x38800, 0xD8800, ff8_battle_effect_layout_patch_mode::direct},
        {0x62A83C, 0xEECC30, 0x80000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x62AA6C, 0x14800, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x62AACC, 0x14800, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x62ABD2, 0x14800, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x62AC03, 0x14800, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x62ACF9, 0x14800, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x62ADE8, 0x14800, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x6326E0, 0x2D000, 0xCD000, ff8_battle_effect_layout_patch_mode::direct},
        {0x6326E6, 0x2E800, 0xCE800, ff8_battle_effect_layout_patch_mode::direct},
        {0x6326EB, 0x2F800, 0xCF800, ff8_battle_effect_layout_patch_mode::direct},
        {0x632950, 0x11000, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x632981, 0x11000, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x632A9A, 0x11000, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x632ACB, 0x11000, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x632AE7, 0x11000, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x632B1A, 0x11000, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x63E73B, 0x2E000, 0xCE000, ff8_battle_effect_layout_patch_mode::direct},
        {0x63E741, 0x2F000, 0xCF000, ff8_battle_effect_layout_patch_mode::direct},
        {0x63E753, 0x30000, 0xD0000, ff8_battle_effect_layout_patch_mode::direct},
        {0x63E759, 0x31000, 0xD1000, ff8_battle_effect_layout_patch_mode::direct},
        {0x63E770, 0x32000, 0xD2000, ff8_battle_effect_layout_patch_mode::direct},
        {0x63E776, 0x33000, 0xD3000, ff8_battle_effect_layout_patch_mode::direct},
        {0x63E77B, 0x37000, 0xD7000, ff8_battle_effect_layout_patch_mode::direct},
        {0x63F3AB, 0x10000, 0x40000, ff8_battle_effect_layout_patch_mode::direct},
        {0x63F3DD, 0x10000, 0x40000, ff8_battle_effect_layout_patch_mode::direct},
        {0x63F455, 0x10000, 0x40000, ff8_battle_effect_layout_patch_mode::direct},
        {0x63F6C5, 0x10000, 0x40000, ff8_battle_effect_layout_patch_mode::direct},
        {0x6472EB, 0x30000, 0xD0000, ff8_battle_effect_layout_patch_mode::direct},
        {0x6472FC, 0x31000, 0xD1000, ff8_battle_effect_layout_patch_mode::direct},
        {0x647302, 0x32000, 0xD2000, ff8_battle_effect_layout_patch_mode::direct},
        {0x647307, 0x38000, 0xD8000, ff8_battle_effect_layout_patch_mode::direct},
        {0x64756C, 0x14000, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x6475CC, 0x14000, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x6476D4, 0x14000, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x647705, 0x14000, 0x60000, ff8_battle_effect_layout_patch_mode::direct},
        {0x654661, 0xD94, 0x80D94, ff8_battle_effect_layout_patch_mode::direct},
        {0x654C3F, 0xD94, 0x80D94, ff8_battle_effect_layout_patch_mode::direct},
        {0x654D1E, 0xD94, 0x80D94, ff8_battle_effect_layout_patch_mode::direct},
        {0x6550D5, 0xD94, 0x80D94, ff8_battle_effect_layout_patch_mode::direct},
        {0x65524D, 0xD94, 0x80D94, ff8_battle_effect_layout_patch_mode::direct},
        {0x655285, 0xD94, 0x80D94, ff8_battle_effect_layout_patch_mode::direct},
        {0x6552CC, 0xD94, 0x80D94, ff8_battle_effect_layout_patch_mode::direct},
        {0x655371, 0xD94, 0x80D94, ff8_battle_effect_layout_patch_mode::direct},
        {0x654817, 0x3505C, 0x3F7F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x654826, 0x3704C, 0x417E0, ff8_battle_effect_layout_patch_mode::direct},
        {0x654833, 0x3505C, 0x3F7F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x654842, 0x3505C, 0x3F7F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x65484F, 0x3704C, 0x417E0, ff8_battle_effect_layout_patch_mode::direct},
        {0x65485E, 0x3505C, 0x3F7F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x654880, 0x4C244, 0x569D8, ff8_battle_effect_layout_patch_mode::direct},
        {0x6548C3, 0x3505C, 0x3F7F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x6548E4, 0x4AFAC, 0x55740, ff8_battle_effect_layout_patch_mode::direct},
        {0x654909, 0x4BBC4, 0x56358, ff8_battle_effect_layout_patch_mode::direct},
        {0x65492C, 0x4B558, 0x55CEC, ff8_battle_effect_layout_patch_mode::direct},
        {0x65494F, 0x4BBC4, 0x56358, ff8_battle_effect_layout_patch_mode::direct},
        {0x654974, 0x4AFAC, 0x55740, ff8_battle_effect_layout_patch_mode::direct},
        {0x654994, 0x3903C, 0x437D0, ff8_battle_effect_layout_patch_mode::direct},
        {0x6549A3, 0x3B02C, 0x457C0, ff8_battle_effect_layout_patch_mode::direct},
        {0x6549B2, 0x3D01C, 0x477B0, ff8_battle_effect_layout_patch_mode::direct},
        {0x6549BF, 0x3F00C, 0x497A0, ff8_battle_effect_layout_patch_mode::direct},
        {0x6549CE, 0x40FFC, 0x4B790, ff8_battle_effect_layout_patch_mode::direct},
        {0x6549DD, 0x42FEC, 0x4D780, ff8_battle_effect_layout_patch_mode::direct},
        {0x6549EA, 0x44FDC, 0x4F770, ff8_battle_effect_layout_patch_mode::direct},
        {0x6549F9, 0x46FCC, 0x51760, ff8_battle_effect_layout_patch_mode::direct},
        {0x654A08, 0x48FBC, 0x53750, ff8_battle_effect_layout_patch_mode::direct},
        {0x654AD5, 0x3505C, 0x3F7F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x654AE4, 0x3704C, 0x417E0, ff8_battle_effect_layout_patch_mode::direct},
        {0x654AF3, 0x3903C, 0x437D0, ff8_battle_effect_layout_patch_mode::direct},
        {0x654B00, 0x3B02C, 0x457C0, ff8_battle_effect_layout_patch_mode::direct},
        {0x654B0F, 0x3D01C, 0x477B0, ff8_battle_effect_layout_patch_mode::direct},
        {0x654B1E, 0x3F00C, 0x497A0, ff8_battle_effect_layout_patch_mode::direct},
        {0x654B2B, 0x40FFC, 0x4B790, ff8_battle_effect_layout_patch_mode::direct},
        {0x654B3A, 0x42FEC, 0x4D780, ff8_battle_effect_layout_patch_mode::direct},
        {0x654B49, 0x44FDC, 0x4F770, ff8_battle_effect_layout_patch_mode::direct},
        {0x654B56, 0x46FCC, 0x51760, ff8_battle_effect_layout_patch_mode::direct},
        {0x654B65, 0x48FBC, 0x53750, ff8_battle_effect_layout_patch_mode::direct},
        {0x654B74, 0x4AFAC, 0x55740, ff8_battle_effect_layout_patch_mode::direct},
        {0x654B81, 0x4CF9C, 0x57730, ff8_battle_effect_layout_patch_mode::direct},
        {0x654C0F, 0x51D40, 0x5C4D4, ff8_battle_effect_layout_patch_mode::direct},
        {0x654CC1, 0x51D40, 0x5C4D4, ff8_battle_effect_layout_patch_mode::direct},
        {0x654CF8, 0x4EF8C, 0x59720, ff8_battle_effect_layout_patch_mode::direct},
        {0x654E3A, 0x35F7C, 0x40710, ff8_battle_effect_layout_patch_mode::direct},
        {0x6550AD, 0x3B4E4, 0x45C78, ff8_battle_effect_layout_patch_mode::direct},
        {0x65532A, 0x31B5C, 0x3C2F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x655418, 0x3505C, 0x3F7F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x655563, 0x3505C, 0x3F7F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x6555F7, 0x3505C, 0x3F7F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x655627, 0x42E54, 0x4D5E8, ff8_battle_effect_layout_patch_mode::direct},
        {0x655829, 0x4BBC4, 0x56358, ff8_battle_effect_layout_patch_mode::direct},
        {0x6560BF, 0x3505C, 0x3F7F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x656148, 0x42620, 0x4CDB4, ff8_battle_effect_layout_patch_mode::direct},
        {0x659784, 0x397CC, 0x43F60, ff8_battle_effect_layout_patch_mode::direct},
        {0x6597EF, 0x3505C, 0x3F7F0, ff8_battle_effect_layout_patch_mode::direct},
        {0x659822, 0x35F7C, 0x40710, ff8_battle_effect_layout_patch_mode::direct},
        {0x6611A3, 0x881C, 0x2081C, ff8_battle_effect_layout_patch_mode::direct},
        {0x6611BD, 0x1881C, 0x6081C, ff8_battle_effect_layout_patch_mode::direct},
        {0x6626FC, 0x00000446, 0x80000446, ff8_battle_effect_layout_patch_mode::direct},
        {0x663827, 0x00000446, 0x80000446, ff8_battle_effect_layout_patch_mode::direct},
        {0x66DA03, 0x6204, 0x400000, ff8_battle_effect_layout_patch_mode::direct},
        {0x66DA1D, 0x16204, 0x410000, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C3773, 0x2E50, 0xA0000, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C378D, 0x15E50, 0x80000, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C51C6, 0x2E50, 0x80000, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C3CE2, 0x3C25C, 0x4425C, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C3D17, 0x3C27C, 0x4427C, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C3D27, 0x3BA5C, 0x43A5C, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C3D43, 0x3C27C, 0x4427C, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C3D61, 0x3F200, 0xFF200, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C769B, 0x40200, 0x48200, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C76B2, 0x43A00, 0x4BA00, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C779A, 0x43A00, 0x4BA00, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C77A4, 0x43A00, 0x4BA00, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C77AD, 0x40200, 0x48200, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C77B4, 0x40200, 0x48200, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C78EC, 0x43A00, 0x4BA00, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C796A, 0x43A00, 0x4BA00, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C7CCB, 0x3CA02, 0xFCA02, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C7CE2, 0x3F1FC, 0xFF1FC, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C7E38, 0x3F1FC, 0xFF1FC, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C7E42, 0x3F1FC, 0xFF1FC, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C7E4E, 0x3C9FC, 0xFC9FC, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C83F5, 0x3F1FC, 0xFF1FC, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C8B55, 0x3C25E, 0x4425E, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C8BB5, 0x3C27A, 0x4427A, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C8BF6, 0x3C25C, 0x4425C, ff8_battle_effect_layout_patch_mode::direct},
        {0x6C8C26, 0x3C27C, 0x4427C, ff8_battle_effect_layout_patch_mode::direct},
        {0x6ED367, 0x71D4, 0xA0000, ff8_battle_effect_layout_patch_mode::direct},
        {0x6ED37D, 0x151D4, 0x80000, ff8_battle_effect_layout_patch_mode::direct},
        {0x70EE36, 0x25658C0, 0xC0000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x70EE4A, 0x25658C0, 0xC0000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x7155BB, 0x25642E8, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x717663, 0x25642E8, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x73A29F, 0x19F1018, 0x20000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x73A2B9, 0x19D1018, 0xA0000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x73A2E1, 0x19DFCC4, 0x24000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x73A303, 0x19E10F8, 0x27000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x73A30D, 0x19EBF30, 0x37000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x73A317, 0x19ED200, 0x39000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x73A321, 0x19EE4D0, 0x3B000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x73A32B, 0x19F19BC, 0x3D000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x73A33B, 0x19E0F58, 0x26000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x73A345, 0x19E1028, 0x26100, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x746BC3, 0x258BFB0, 0xC0000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x797774, 0xA108C483, 0xB808C483, ff8_battle_effect_layout_patch_mode::direct},
        {0x797778, 0x25C9F70, 0x80000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x797784, 0x8000, 0x10000, ff8_battle_effect_layout_patch_mode::direct},
        {0x797795, 0x8000, 0x10000, ff8_battle_effect_layout_patch_mode::direct},
        {0x79E55C, 0x25CA868, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x7B0A1A, 0x25D4AF8, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x7BD82F, 0x25DF508, 0x90000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x81F4E9, 0x262B1E8, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x84C247, 0x2690BE8, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x88CA49, 0x26F6BA0, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x89DBF7, 0x270E560, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8C00A7, 0x274C3E0, 0x420000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8C00B1, 0x27437C0, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6ABF, 0x278C79C, 0x403004, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6ACE, 0x278C798, 0x403000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6ADA, 0x278C628, 0x400010, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6ADF, 0x278A228, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6B0D, 0x278A238, 0x400180, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6B12, 0x278C788, 0x400170, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6BB9, 0x278C79C, 0x403004, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6BC4, 0x277AEC4, 0x403010, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6BD2, 0x278C798, 0x403000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6BDD, 0x277AEC4, 0x403010, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6BF6, 0x278A228, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6C18, 0x278C788, 0x400170, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6C9E, 0x278A228, 0x400000, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6E85, 0x278C7E8, 0x402580, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6E8C, 0x278C89E, 0x402636, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6E96, 0x278C7E8, 0x402580, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6F50, 0x277AEC4, 0x403010, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D6F7D, 0x277AEC4, 0x403010, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D7019, 0x277AEC4, 0x403010, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D703F, 0x277AEC4, 0x403010, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D7DB7, 0x278C788, 0x400170, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D7DC1, 0x277AEC4, 0x403010, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D825D, 0x277AEC8, 0x403014, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D8262, 0x278C7E8, 0x402580, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8D82B3, 0x277AEC4, 0x403010, ff8_battle_effect_layout_patch_mode::effect_arena},
        {0x8DFFA3, 0xB65150, 0x8DFF70, ff8_battle_effect_layout_patch_mode::relative_call},
        {0xB004CF, 0xB0BFC0, reinterpret_cast<uint32_t>(+process_battle_effect_scripts), ff8_battle_effect_layout_patch_mode::relative_call},
        {0x1871A5C, 0x7A24, 0x17CD8, ff8_battle_effect_layout_patch_mode::direct},
        {0x1873E4C, 0x13BA8, 0x200000, ff8_battle_effect_layout_patch_mode::direct},
    };

    for (const auto &patch : patches)
    {
        const bool valid = patch.mode == ff8_battle_effect_layout_patch_mode::relative_call ? *reinterpret_cast<const uint8_t *>(patch.address) == 0xE8 && patch.address + 5 + *reinterpret_cast<const int32_t *>(patch.address + 1) == patch.classic_offset : patch.mode == ff8_battle_effect_layout_patch_mode::effect_arena_push ? *reinterpret_cast<const uint8_t *>(patch.address) == 0xA1 && *reinterpret_cast<const uint32_t *>(patch.address + 1) == patch.classic_offset && *reinterpret_cast<const uint8_t *>(patch.address + 5) == 0x50 : *reinterpret_cast<const uint32_t *>(patch.address) == patch.classic_offset;

        if (!valid)
        {
            ffnx_warning("FF8 Remastered battle effect layout: unexpected value at 0x%08X, skipping patches.\n", patch.address);
            return;
        }
    }

    const uint32_t effect_arena = uint32_t(extended_memory) + 0x200000;

    for (const auto &patch : patches)
    {
        const uint32_t value = patch.mode == ff8_battle_effect_layout_patch_mode::effect_arena || patch.mode == ff8_battle_effect_layout_patch_mode::effect_arena_push ? effect_arena + patch.remastered_offset : patch.remastered_offset;

        if (patch.mode == ff8_battle_effect_layout_patch_mode::relative_call)
        {
            replace_call(patch.address, reinterpret_cast<void *>(value));
        }
        else if (patch.mode == ff8_battle_effect_layout_patch_mode::effect_arena_push)
        {
            patch_code_byte(patch.address, 0x68);
            patch_code_dword(patch.address + 1, value);
            patch_code_byte(patch.address + 5, 0x90);
        }
        else
        {
            patch_code_dword(patch.address, value);
        }
    }
}

// BdLinkTask failure path: report which task pool ran out so its capacity can be sized.
static void ff8_battle_link_task_failed(const char *message)
{
    uint32_t *stack = reinterpret_cast<uint32_t *>(&message);
    const uint32_t caller = stack[3];
    uint8_t *descriptor = reinterpret_cast<uint8_t *>(stack[4]);

    if (descriptor != nullptr)
    {
        uint8_t *records = *reinterpret_cast<uint8_t **>(descriptor + 8);
        const int16_t stride = *reinterpret_cast<int16_t *>(descriptor + 0xC);
        const int16_t count = *reinterpret_cast<int16_t *>(descriptor + 0xE);
        int active = 0;

        for (int16_t i = 0; records != nullptr && i < count; ++i)
            if (records[i * stride] & 1)
                ++active;

        ffnx_warning("BdLinkTask failed: caller=0x%08X descriptor=0x%08X records=0x%08X stride=0x%X count=%d active=%d\n", caller, uint32_t(descriptor), uint32_t(records), stride, count, active);
    }

    reinterpret_cast<void (*)(const char *)>(common_externals.debug_print)(message);
}

static void patch_ff8_battle_link_task_diagnostic()
{
    if (!FF8_US_VERSION || !more_debug)
        return;

    const uint32_t call_site = ff8_externals.battle_link_task_failed_call;
    if (*reinterpret_cast<const uint8_t *>(call_site) != 0xE8 || get_relative_call(call_site, 0) != common_externals.debug_print)
    {
        ffnx_warning("BdLinkTask diagnostic: unexpected call at 0x%08X, skipping.\n", call_site);
        return;
    }

    replace_call(call_site, ff8_battle_link_task_failed);
}

void ff8gl_field_78(struct ff8_polygon_set *polygon_set, struct ff8_game_obj *game_object)
{
    struct matrix_set *matrix_set;
    struct p_hundred *hundred_data = 0;
    uint32_t group_counter;

    if (trace_all)
        ffnx_trace("dll_gfx: field_78\n");

    if (!game_object->in_scene)
        return;

    if (polygon_set == 0)
        return;

    if (polygon_set->field_0 == 0)
        return;

    matrix_set = polygon_set->matrix_set;

    hundred_data = 0;

    if (polygon_set->field_2C)
        hundred_data = polygon_set->hundred_data;

    group_counter = 0;

    while (group_counter < polygon_set->numgroups)
    {
        uint32_t defer = false;
        uint32_t zsort = false;

        if (polygon_set->per_group_hundreds)
            hundred_data = polygon_set->hundred_data_group_array[group_counter];

        if (hundred_data)
        {
            if (game_object->field_91C && hundred_data->zsort)
                zsort = true;
            else if (!game_object->field_928)
                defer = (hundred_data->options & (BIT(V_ALPHABLEND) | BIT(V_TMAPBLEND)));
        }

        if (!defer)
            common_setrenderstate(hundred_data, (struct game_obj *)game_object);

        if (matrix_set && matrix_set->matrix_projection)
            gl_set_d3dprojection_matrix(matrix_set->matrix_projection);

        if (hundred_data)
            hundred_data = &hundred_data[1];

        group_counter++;
    }
}

void ff8gl_field_54(struct texture_set *texture_set, struct game_obj *game_object)
{
    if (trace_all)
        ffnx_trace("field_54\n");
}

void ff8gl_field_58(struct texture_set *texture_set, struct game_obj *game_object)
{
    if (trace_all)
        ffnx_trace("field_58\n");
}

void ff8gl_field_5C(struct texture_set *texture_set, struct game_obj *game_object)
{
    if (trace_all)
        ffnx_trace("field_5C\n");
}

void ff8gl_field_60(struct palette *palette, struct texture_set *texture_set)
{
    if (trace_all)
        ffnx_trace("field_60\n");
}

void ff8gl_field_84(uint32_t unknown, struct game_obj *game_object)
{
    if (trace_all)
        ffnx_trace("field_84\n");
}

void ff8gl_field_88()
{
    if (trace_all)
        ffnx_trace("field_88\n");
}

void ff8_destroy_tex_header(struct ff8_tex_header *tex_header)
{
    if (!tex_header)
        return;

    if ((uint32_t)tex_header->file.pc_name > 32)
        external_free(tex_header->file.pc_name);

    external_free(tex_header->old_palette_data);
    external_free(tex_header->palette_colorkey);
    external_free(tex_header->tex_format.palette_data);
    external_free(tex_header->image_data);

    external_free(tex_header);
}

struct ff8_tex_header *ff8_load_tex_file(struct ff8_file_context *file_context, char *filename)
{
    struct ff8_tex_header *ret = (struct ff8_tex_header *)common_externals.create_tex_header();
    struct ff8_file *file = ff8_open_file(file_context, filename);
    uint32_t i, len;

    if (!file)
        goto error;
    if (!ff8_read_file(sizeof(*ret), ret, file))
        goto error;

    ret->image_data = 0;
    ret->old_palette_data = 0;
    ret->palette_colorkey = 0;
    ret->tex_format.palette_data = 0;

    if (ret->version != 2)
        goto error;
    else
    {
        if (ret->tex_format.use_palette)
        {
            ret->tex_format.palette_data = (uint32_t *)common_externals.alloc_read_file(4, ret->tex_format.palette_size, (struct file *)file);
            if (!ret->tex_format.palette_data)
                goto error;
        }

        ret->image_data = (unsigned char *)common_externals.alloc_read_file(ret->tex_format.bytesperpixel, ret->tex_format.width * ret->tex_format.height, (struct file *)file);
        if (!ret->image_data)
            goto error;

        if (ret->use_palette_colorkey)
        {
            ret->palette_colorkey = (char *)common_externals.alloc_read_file(1, ret->palettes, (struct file *)file);
            if (!ret->palette_colorkey)
                goto error;
        }
    }

    if (file_context->file_container != nullptr)
    { // tex files inside FS archives only (JP version has temp tdw textures outside archives)
        ret->file.pc_name = (char *)external_calloc(1024, sizeof(char));

        if (ret->file.pc_name != nullptr)
        {
            len = _snprintf(ret->file.pc_name, 511, "%s", &filename[7]);

            for (i = 0; i < len; i++)
            {
                if (ret->file.pc_name[i] == '.')
                {
                    if (!_strnicmp(&ret->file.pc_name[i], ".TEX", 4))
                        ret->file.pc_name[i] = 0;
                    else
                        ret->file.pc_name[i] = '_';
                }
            }

            // Remastered alternative name
            char langPath[16] = {}, suffix[ZZZ_FILENAME_MAX_SIZE] = {}, remasterFileName[ZZZ_FILENAME_MAX_SIZE] = {};
            concat_lang_str(langPath);
            _snprintf(suffix, sizeof(suffix), "%s", filename + 7 + strlen(ff8_externals.archive_path_prefix));

            // Disable if ff8_high_res_font is 0 or 1 + font
            if (!is_remastered_hd_textures_disabled("menu") && (ff8_high_res_font == -1 || ff8_high_res_font == 2 || (!strstr(suffix, "hires\\sysevn") && !strstr(suffix, "hires\\sysodd") && !strstr(suffix, "hires\\sysfld") && !strstr(suffix, "hires\\sysfld") && !strstr(suffix, "font8"))))
            {
                // Non-paletted + lang path
                _snprintf(remasterFileName, sizeof(remasterFileName), "textures\\%s_%s.png", suffix, langPath);
                if (ff8_remastered_edition && g_FF8ZzzArchiveMain.fileExists(remasterFileName))
                {
                    _snprintf(ret->file.pc_name + 512, 511, "%s_%s", suffix, langPath);
                }
                else
                {
                    // Paletted + lang path
                    _snprintf(remasterFileName, sizeof(remasterFileName), "textures\\%s\\%s\\0.png", suffix, langPath);
                    if (ff8_remastered_edition && g_FF8ZzzArchiveMain.fileExists(remasterFileName))
                    {
                        _snprintf(ret->file.pc_name + 512, 511, "%s\\%s", suffix, langPath);
                    }
                    else
                    {
                        strncpy(ret->file.pc_name + 512, suffix, strlen(suffix));
                    }
                }
            }
        }
    }

    ff8_close_file(file);
    return ret;

error:
    ff8_destroy_tex_header(ret);
    ff8_close_file(file);
    return 0;
}

#define TEXRELOAD_BUFFER_SIZE 64

struct
{
    char *image_data;
    uint32_t size;
    struct ff8_texture_set *texture_set;
} reload_buffer[TEXRELOAD_BUFFER_SIZE] = {};
uint32_t reload_buffer_index = 0;

// this function is wedged into the middle of a function designed to reload a Direct3D texture
// when the image data changes
void texture_reload_hack(struct texture_page *texture_page, struct ff8_texture_set *texture_set)
{
    uint32_t i;
    uint32_t size;
    VOBJ(tex_header, tex_header, texture_set->tex_header);

    size = VREF(tex_header, tex_format.width) * VREF(tex_header, tex_format.height) * VREF(tex_header, tex_format.bytesperpixel);

    // a circular buffer holds the last TEXRELOAD_BUFFER_SIZE textures that went through here
    // and their respective image data so that we can see if anything actually changed and avoid
    // unnecessary texture reloads
    for (i = 0; i < TEXRELOAD_BUFFER_SIZE; i++)
    {
        if (reload_buffer[i].texture_set == texture_set && reload_buffer[i].size == size && memcmp(reload_buffer[i].image_data, VREF(tex_header, image_data), size) == 0)
        {
            return;
        }
    }

    TexturePacker::TiledTex tiledTex = texturePacker.getTiledTex(VREF(tex_header, image_data));
    Tim::Bpp texBpp = Tim::Bpp(texture_page->color_key);

    if (tiledTex.isValid() && texBpp != tiledTex.bpp())
    {
        if (trace_all || trace_vram)
            ffnx_trace("%s: ignore reload because BPP does not match 0x%X (bpp vram=%d, bpp tex=%d, source bpp tex=%d) image_data=0x%X\n", __func__, texture_set, tiledTex.bpp(), VREF(tex_header, tex_format.bytesperpixel), texBpp, VREF(tex_header, image_data));

        return;
    }

    common_unload_texture((struct texture_set *)texture_set);
    common_load_texture((struct texture_set *)texture_set, texture_set->tex_header, texture_set->texture_format);

    reload_buffer[reload_buffer_index].texture_set = texture_set;
    if (reload_buffer[reload_buffer_index].image_data != nullptr && reload_buffer[reload_buffer_index].size != size)
    {
        driver_free(reload_buffer[reload_buffer_index].image_data);
        reload_buffer[reload_buffer_index].image_data = nullptr;
    }
    if (reload_buffer[reload_buffer_index].image_data == nullptr)
    {
        reload_buffer[reload_buffer_index].image_data = (char *)driver_malloc(size);
    }
    memcpy(reload_buffer[reload_buffer_index].image_data, VREF(tex_header, image_data), size);
    reload_buffer[reload_buffer_index].size = size;
    reload_buffer_index = (reload_buffer_index + 1) % TEXRELOAD_BUFFER_SIZE;

    stats.texture_reloads++;

    if (trace_all || trace_vram)
        ffnx_trace("texture_reload_hack: 0x%X (bpp=%d, sourceBpp=%d) image_data=0x%X\n", texture_set, VREF(tex_header, tex_format.bytesperpixel), texBpp, VREF(tex_header, image_data));
}

void texture_reload_hack1(struct texture_page *texture_page, uint32_t unknown1, uint32_t unknown2)
{
    struct ff8_texture_set *texture_set = (struct ff8_texture_set *)texture_page->tri_gfxobj->hundred_data->texture_set;

    texture_reload_hack(texture_page, texture_set);
}

void texture_reload_hack2(struct texture_page *texture_page, uint32_t unknown1, uint32_t unknown2)
{
    struct ff8_texture_set *texture_set = (struct ff8_texture_set *)texture_page->sub_tri_gfxobj->hundred_data->texture_set;

    texture_reload_hack(texture_page, texture_set);
}

void ff8_unload_texture(struct ff8_texture_set *texture_set)
{
    uint32_t i;

    // remove any references to this texture
    for (i = 0; i < TEXRELOAD_BUFFER_SIZE; i++)
        if (reload_buffer[i].texture_set == texture_set)
            reload_buffer[i].texture_set = 0;
}

void swirl_sub_56D390(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    static struct tex_header *last_tex_header = 0;
    ff8_widescreen_framebuffer_capture(x, w);
    struct tex_header *tex_header = make_framebuffer_tex(256, 256, x, y, w, h, false);

    if (last_tex_header)
        ff8_destroy_tex_header((struct ff8_tex_header *)last_tex_header);

    if (trace_all)
        ffnx_trace("swirl_sub_56D390: (%i, %i) %ix%i 0x%x (0x%x)\n", x, y, w, h, *ff8_externals.swirl_texture1, tex_header);

    struct ff8_texture_set *texture_set = (struct ff8_texture_set *)(*ff8_externals.swirl_texture1)->hundred_data->texture_set;

    common_unload_texture((*ff8_externals.swirl_texture1)->hundred_data->texture_set);
    common_load_texture((*ff8_externals.swirl_texture1)->hundred_data->texture_set, tex_header, texture_set->texture_format);

    last_tex_header = tex_header;
}

static void ff8_swirl_draw_wipe(ff8_graphics_object *graphics_object, ff8_game_obj *game_object)
{
    nvertex *vertices = reinterpret_cast<nvertex *>(graphics_object->field_74);

    // The native wipe still writes pairs; expand backwards into its native quad allocation.
    for (uint32_t row = graphics_object->indexed_vertices->count; row > 0; --row)
    {
        const nvertex left = vertices[(row - 1) * 2];
        const nvertex right = vertices[(row - 1) * 2 + 1];
        const uint32_t base = (row - 1) * 4;
        vertices[base] = left;
        vertices[base + 1] = right;
        vertices[base + 2] = left;
        vertices[base + 3] = right;
        vertices[base + 2]._.y += 1.0f;
        vertices[base + 3]._.y += 1.0f;
    }

    ff8_externals.graphics_setrendererstate_draw_sub_4178D7(graphics_object, game_object);
}

void ff8_set_render_to_vram_current_screen_flag_before_battle()
{
    if (trace_all)
        ffnx_trace("%s\n", __func__);

    // Disable software frame rendering to VRAM (by not doing anything here) because it is not needed anymore
}

void ff8_wm_set_render_to_vram_current_screen_flag_before_battle()
{
    if (trace_all)
        ffnx_trace("%s\n", __func__);

    // There is currently an visual issue in the last worldmap frame before swirl if this flag is enabled
    // We lose the shadows, but keep the full battle transition effect
    *ff8_externals.sub_blending_capability = false;

    ff8_set_render_to_vram_current_screen_flag_before_battle();
}

void ff8_swirl_init(float a1)
{
    if (trace_all)
        ffnx_trace("%s\n", __func__);

    // Reenable the flag that was disabled in worldmap
    *ff8_externals.sub_blending_capability = true;

    ((void (*)(float))ff8_externals.sub_460B60)(a1);
}

int ff8_init_gamepad()
{
    if (use_sdl_gamepad)
    {
        if (sdlgamepad.Refresh())
            return TRUE;
    }
    else if (xinput_connected)
    {
        if (gamepad.Refresh())
            return TRUE;
    }
    else
    {
        if (joystick.Refresh())
            return TRUE;
    }

    return FALSE;
}

int ff8_get_analog_value(int8_t port, int type, int8_t offset)
{
    if (type == 0)
    {
        return right_stick_x;
    }

    if (type == 1)
    {
        return right_stick_y;
    }

    if (type == 2)
    {
        return left_stick_x;
    }

    if (type == 3)
    {
        return left_stick_y;
    }

    return -1;
}

int ff8_get_analog_value_wm(int8_t port, int type, int8_t offset)
{
    if (left_stick_x != 0x80 || left_stick_y != 0x80)
    {
        int *keyscans = *(int **)(ff8_externals.worldmap_input_update_sub_559240 + (FF8_US_VERSION ? 0x64 : 0x61));
        int index = **(int **)(ff8_externals.worldmap_input_update_sub_559240 + (FF8_US_VERSION ? 0x9 : 0x6));
        keyscans[index] &= 0x0FFF; // Remove d-pad keys
    }

    return ff8_get_analog_value(port, type, offset);
}

LPDIJOYSTATE2 ff8_update_gamepad_status()
{
    ff8_externals.dinput_gamepad_state->rgdwPOV[0] = -1;
    ff8_externals.dinput_gamepad_state->lX = 0;
    ff8_externals.dinput_gamepad_state->lY = 0;
    ff8_externals.dinput_gamepad_state->lRx = 0;
    ff8_externals.dinput_gamepad_state->lRy = 0;

    nxVibrationEngine.rumbleUpdate();

    int lX = 0, lY = 0, rX = 0, rY = 0;

    if (use_sdl_gamepad)
    {
        if (!sdlgamepad.Refresh() || !gamehacks.canInputBeProcessed())
            return ff8_externals.dinput_gamepad_state;

        if ((sdlgamepad.leftStickY > 0.5f) || sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_DPAD_UP))
        {
            ff8_externals.dinput_gamepad_state->lY = 0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 0;
        }
        else if ((sdlgamepad.leftStickY < -0.5f) || sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_DPAD_DOWN))
        {
            ff8_externals.dinput_gamepad_state->lY = -0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 18000;
        }

        if ((sdlgamepad.leftStickX < -0.5f) || sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_DPAD_LEFT))
        {
            ff8_externals.dinput_gamepad_state->lX = 0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 27000;
        }
        else if ((sdlgamepad.leftStickX > 0.5f) || sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_DPAD_RIGHT))
        {
            ff8_externals.dinput_gamepad_state->lX = -0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 9000;
        }

        lY = int(sdlgamepad.leftStickY * 0x80);
        lX = int(sdlgamepad.leftStickX * 0x80);
        rY = int(sdlgamepad.rightStickY * 0x80);
        rX = int(sdlgamepad.rightStickX * 0x80);

        if (sdlgamepad.rightStickY > 0.5f)
            ff8_externals.dinput_gamepad_state->lRy = 0xFFFFFFFFFFFFFFFF;
        else if (sdlgamepad.rightStickY < -0.5f)
            ff8_externals.dinput_gamepad_state->lRy = -0xFFFFFFFFFFFFFFFF;

        if (sdlgamepad.rightStickX > 0.5f)
            ff8_externals.dinput_gamepad_state->lRx = -0xFFFFFFFFFFFFFFFF;
        else if (sdlgamepad.rightStickX < -0.5f)
            ff8_externals.dinput_gamepad_state->lRx = 0xFFFFFFFFFFFFFFFF;

        ff8_externals.dinput_gamepad_state->lZ = 0;
        ff8_externals.dinput_gamepad_state->lRz = 0;
        ff8_externals.dinput_gamepad_state->rglSlider[0] = 0;
        ff8_externals.dinput_gamepad_state->rglSlider[1] = 0;
        ff8_externals.dinput_gamepad_state->rgdwPOV[1] = -1;
        ff8_externals.dinput_gamepad_state->rgdwPOV[2] = -1;
        ff8_externals.dinput_gamepad_state->rgdwPOV[3] = -1;
        ff8_externals.dinput_gamepad_state->rgbButtons[0] = sdlgamepad.IsPressed(steam_stock_launcher ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_WEST) ? 0x80 : 0;           // Cross (Steam)/Square
        ff8_externals.dinput_gamepad_state->rgbButtons[1] = sdlgamepad.IsPressed(steam_stock_launcher ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_SOUTH) ? 0x80 : 0;           // Circle (Steam)/Cross
        ff8_externals.dinput_gamepad_state->rgbButtons[2] = sdlgamepad.IsPressed(steam_stock_launcher ? SDL_GAMEPAD_BUTTON_WEST : SDL_GAMEPAD_BUTTON_EAST) ? 0x80 : 0;            // Square (Steam)/Circle
        ff8_externals.dinput_gamepad_state->rgbButtons[3] = sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_NORTH) ? 0x80 : 0;                                                            // Triangle
        ff8_externals.dinput_gamepad_state->rgbButtons[4] = sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) ? 0x80 : 0;                                                    // L1
        ff8_externals.dinput_gamepad_state->rgbButtons[5] = sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) ? 0x80 : 0;                                                   // R1
        ff8_externals.dinput_gamepad_state->rgbButtons[6] = (steam_stock_launcher ? sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_BACK) : sdlgamepad.leftTrigger > 0.85f) ? 0x80 : 0;   // SELECT (Steam)/L2
        ff8_externals.dinput_gamepad_state->rgbButtons[7] = (steam_stock_launcher ? sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_START) : sdlgamepad.rightTrigger > 0.85f) ? 0x80 : 0; // START (Steam)/R2
        ff8_externals.dinput_gamepad_state->rgbButtons[8] = (steam_stock_launcher ? sdlgamepad.leftTrigger > 0.85f : sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_BACK)) ? 0x80 : 0;   // L2 (Steam)/SELECT
        ff8_externals.dinput_gamepad_state->rgbButtons[9] = (steam_stock_launcher ? sdlgamepad.rightTrigger > 0.85f : sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_START)) ? 0x80 : 0; // R2 (Steam)/START
        ff8_externals.dinput_gamepad_state->rgbButtons[10] = sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_LEFT_STICK) ? 0x80 : 0;                                                      // L3
        ff8_externals.dinput_gamepad_state->rgbButtons[11] = sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_RIGHT_STICK) ? 0x80 : 0;                                                     // R3
        ff8_externals.dinput_gamepad_state->rgbButtons[12] = sdlgamepad.IsPressed(SDL_GAMEPAD_BUTTON_GUIDE) ? 0x80 : 0;                                                           // PS Button
    }
    else if (xinput_connected)
    {
        if (!gamepad.Refresh() || !gamehacks.canInputBeProcessed())
            return 0;

        if ((gamepad.leftStickY > 0.5f) || gamepad.IsPressed(XINPUT_GAMEPAD_DPAD_UP))
        {
            ff8_externals.dinput_gamepad_state->lY = 0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 0;
        }
        else if ((gamepad.leftStickY < -0.5f) || gamepad.IsPressed(XINPUT_GAMEPAD_DPAD_DOWN))
        {
            ff8_externals.dinput_gamepad_state->lY = -0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 18000;
        }

        if ((gamepad.leftStickX < -0.5f) || gamepad.IsPressed(XINPUT_GAMEPAD_DPAD_LEFT))
        {
            ff8_externals.dinput_gamepad_state->lX = 0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 27000;
        }
        else if ((gamepad.leftStickX > 0.5f) || gamepad.IsPressed(XINPUT_GAMEPAD_DPAD_RIGHT))
        {
            ff8_externals.dinput_gamepad_state->lX = -0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 9000;
        }

        lY = int(gamepad.leftStickY * 0x80);
        lX = int(gamepad.leftStickX * 0x80);
        rY = int(gamepad.rightStickY * 0x80);
        rX = int(gamepad.rightStickX * 0x80);

        if (gamepad.rightStickY > 0.5f)
            ff8_externals.dinput_gamepad_state->lRy = 0xFFFFFFFFFFFFFFFF;
        else if (gamepad.rightStickY < -0.5f)
            ff8_externals.dinput_gamepad_state->lRy = -0xFFFFFFFFFFFFFFFF;

        if (gamepad.rightStickX > 0.5f)
            ff8_externals.dinput_gamepad_state->lRx = -0xFFFFFFFFFFFFFFFF;
        else if (gamepad.rightStickX < -0.5f)
            ff8_externals.dinput_gamepad_state->lRx = 0xFFFFFFFFFFFFFFFF;

        ff8_externals.dinput_gamepad_state->lZ = 0;
        ff8_externals.dinput_gamepad_state->lRz = 0;
        ff8_externals.dinput_gamepad_state->rglSlider[0] = 0;
        ff8_externals.dinput_gamepad_state->rglSlider[1] = 0;
        ff8_externals.dinput_gamepad_state->rgdwPOV[1] = -1;
        ff8_externals.dinput_gamepad_state->rgdwPOV[2] = -1;
        ff8_externals.dinput_gamepad_state->rgdwPOV[3] = -1;
        ff8_externals.dinput_gamepad_state->rgbButtons[0] = gamepad.IsPressed(steam_stock_launcher ? XINPUT_GAMEPAD_A : XINPUT_GAMEPAD_X) ? 0x80 : 0;                   // Cross (Steam)/Square
        ff8_externals.dinput_gamepad_state->rgbButtons[1] = gamepad.IsPressed(steam_stock_launcher ? XINPUT_GAMEPAD_B : XINPUT_GAMEPAD_A) ? 0x80 : 0;                   // Circle (Steam)/Cross
        ff8_externals.dinput_gamepad_state->rgbButtons[2] = gamepad.IsPressed(steam_stock_launcher ? XINPUT_GAMEPAD_X : XINPUT_GAMEPAD_B) ? 0x80 : 0;                   // Square (Steam)/Circle
        ff8_externals.dinput_gamepad_state->rgbButtons[3] = gamepad.IsPressed(XINPUT_GAMEPAD_Y) ? 0x80 : 0;                                                             // Triangle
        ff8_externals.dinput_gamepad_state->rgbButtons[4] = gamepad.IsPressed(XINPUT_GAMEPAD_LEFT_SHOULDER) ? 0x80 : 0;                                                 // L1
        ff8_externals.dinput_gamepad_state->rgbButtons[5] = gamepad.IsPressed(XINPUT_GAMEPAD_RIGHT_SHOULDER) ? 0x80 : 0;                                                // R1
        ff8_externals.dinput_gamepad_state->rgbButtons[6] = (steam_stock_launcher ? gamepad.IsPressed(XINPUT_GAMEPAD_BACK) : gamepad.leftTrigger > 0.85f) ? 0x80 : 0;   // SELECT (Steam)/L2
        ff8_externals.dinput_gamepad_state->rgbButtons[7] = (steam_stock_launcher ? gamepad.IsPressed(XINPUT_GAMEPAD_START) : gamepad.rightTrigger > 0.85f) ? 0x80 : 0; // START (Steam)/R2
        ff8_externals.dinput_gamepad_state->rgbButtons[8] = (steam_stock_launcher ? gamepad.leftTrigger > 0.85f : gamepad.IsPressed(XINPUT_GAMEPAD_BACK)) ? 0x80 : 0;   // L2 (Steam)/SELECT
        ff8_externals.dinput_gamepad_state->rgbButtons[9] = (steam_stock_launcher ? gamepad.rightTrigger > 0.85f : gamepad.IsPressed(XINPUT_GAMEPAD_START)) ? 0x80 : 0; // R2 (Steam)/START
        ff8_externals.dinput_gamepad_state->rgbButtons[10] = gamepad.IsPressed(XINPUT_GAMEPAD_LEFT_THUMB) ? 0x80 : 0;                                                   // L3
        ff8_externals.dinput_gamepad_state->rgbButtons[11] = gamepad.IsPressed(XINPUT_GAMEPAD_RIGHT_THUMB) ? 0x80 : 0;                                                  // R3
        ff8_externals.dinput_gamepad_state->rgbButtons[12] = gamepad.IsPressed(0x400) ? 0x80 : 0;                                                                       // PS Button
    }
    else
    {
        if (!joystick.Refresh() || !gamehacks.canInputBeProcessed())
            return 0;

        if ((joystick.GetState()->lY < joystick.GetDeadZone(-0.5f)) || joystick.GetState()->rgdwPOV[0] == 0)
        {
            ff8_externals.dinput_gamepad_state->lY = 0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 0;
        }
        else if ((joystick.GetState()->lY > joystick.GetDeadZone(0.5f)) || joystick.GetState()->rgdwPOV[0] == 18000)
        {
            ff8_externals.dinput_gamepad_state->lY = -0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 18000;
        }

        if ((joystick.GetState()->lX < joystick.GetDeadZone(-0.5f)) || joystick.GetState()->rgdwPOV[0] == 27000)
        {
            ff8_externals.dinput_gamepad_state->lX = 0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 27000;
        }
        else if ((joystick.GetState()->lX > joystick.GetDeadZone(0.5f)) || joystick.GetState()->rgdwPOV[0] == 9000)
        {
            ff8_externals.dinput_gamepad_state->lX = -0xFFFFFFFFFFFFFFFF;
            ff8_externals.dinput_gamepad_state->rgdwPOV[0] = 9000;
        }

        lY = -int(joystick.GetState()->lY * 0x80 / SHRT_MAX);
        lX = int(joystick.GetState()->lX * 0x80 / SHRT_MAX);
        rY = -int(joystick.GetState()->lRy * 0x80 / SHRT_MAX);
        rX = int(joystick.GetState()->lRx * 0x80 / SHRT_MAX);

        if (joystick.GetState()->lRy < joystick.GetDeadZone(-0.5f))
            ff8_externals.dinput_gamepad_state->lRy = 0xFFFFFFFFFFFFFFFF;
        else if (joystick.GetState()->lRy > joystick.GetDeadZone(0.5f))
            ff8_externals.dinput_gamepad_state->lRy = -0xFFFFFFFFFFFFFFFF;

        if (joystick.GetState()->lRx > joystick.GetDeadZone(0.5f))
            ff8_externals.dinput_gamepad_state->lRx = -0xFFFFFFFFFFFFFFFF;
        else if (joystick.GetState()->lRx < joystick.GetDeadZone(-0.5f))
            ff8_externals.dinput_gamepad_state->lRx = 0xFFFFFFFFFFFFFFFF;

        ff8_externals.dinput_gamepad_state->lZ = 0;
        ff8_externals.dinput_gamepad_state->lRz = 0;
        ff8_externals.dinput_gamepad_state->rglSlider[0] = 0;
        ff8_externals.dinput_gamepad_state->rglSlider[1] = 0;
        ff8_externals.dinput_gamepad_state->rgdwPOV[1] = -1;
        ff8_externals.dinput_gamepad_state->rgdwPOV[2] = -1;
        ff8_externals.dinput_gamepad_state->rgdwPOV[3] = -1;
        ff8_externals.dinput_gamepad_state->rgbButtons[0] = joystick.GetState()->rgbButtons[0] & 0x80 ? 0x80 : 0;   // Square
        ff8_externals.dinput_gamepad_state->rgbButtons[1] = joystick.GetState()->rgbButtons[1] & 0x80 ? 0x80 : 0;   // Cross
        ff8_externals.dinput_gamepad_state->rgbButtons[2] = joystick.GetState()->rgbButtons[2] & 0x80 ? 0x80 : 0;   // Circle
        ff8_externals.dinput_gamepad_state->rgbButtons[3] = joystick.GetState()->rgbButtons[3] & 0x80 ? 0x80 : 0;   // Triangle
        ff8_externals.dinput_gamepad_state->rgbButtons[4] = joystick.GetState()->rgbButtons[4] & 0x80 ? 0x80 : 0;   // L1
        ff8_externals.dinput_gamepad_state->rgbButtons[5] = joystick.GetState()->rgbButtons[5] & 0x80 ? 0x80 : 0;   // R1
        ff8_externals.dinput_gamepad_state->rgbButtons[6] = joystick.GetState()->rgbButtons[6] & 0x80 ? 0x80 : 0;   // L2
        ff8_externals.dinput_gamepad_state->rgbButtons[7] = joystick.GetState()->rgbButtons[7] & 0x80 ? 0x80 : 0;   // R2
        ff8_externals.dinput_gamepad_state->rgbButtons[8] = joystick.GetState()->rgbButtons[8] & 0x80 ? 0x80 : 0;   // SELECT
        ff8_externals.dinput_gamepad_state->rgbButtons[9] = joystick.GetState()->rgbButtons[9] & 0x80 ? 0x80 : 0;   // START
        ff8_externals.dinput_gamepad_state->rgbButtons[10] = joystick.GetState()->rgbButtons[10] & 0x80 ? 0x80 : 0; // L3
        ff8_externals.dinput_gamepad_state->rgbButtons[11] = joystick.GetState()->rgbButtons[11] & 0x80 ? 0x80 : 0; // R3
        ff8_externals.dinput_gamepad_state->rgbButtons[12] = joystick.GetState()->rgbButtons[12] & 0x80 ? 0x80 : 0; // PS Button
    }

    left_stick_y = -lY + 0x80;
    if (left_stick_y > 255)
        left_stick_y = 255;
    if (left_stick_y < 0)
        left_stick_y = 0;

    left_stick_x = lX + 0x80;
    if (left_stick_x > 255)
        left_stick_x = 255;
    if (left_stick_x < 0)
        left_stick_x = 0;

    int mul = (left_stick_x - 128) * (left_stick_x - 128) + (left_stick_y - 128) * (left_stick_y - 128);
    if (mul < 1600)
    {
        left_stick_y = 0x80;
        left_stick_x = 0x80;
    }

    right_stick_y = -rY + 0x80;
    if (right_stick_y > 255)
        right_stick_y = 255;
    if (right_stick_y < 0)
        right_stick_y = 0;

    right_stick_x = rX + 0x80;
    if (right_stick_x > 255)
        right_stick_x = 255;
    if (right_stick_x < 0)
        right_stick_x = 0;

    mul = (right_stick_x - 128) * (right_stick_x - 128) + (right_stick_y - 128) * (right_stick_y - 128);
    if (mul < 1600)
    {
        right_stick_y = 0x80;
        right_stick_x = 0x80;
    }

    return ff8_externals.dinput_gamepad_state;
}

int ff8_get_input_device_capabilities_number_of_buttons(int a1)
{
    return (use_sdl_gamepad || xinput_connected) ? 10 : std::min<DWORD>(joystick.GetCaps()->dwButtons, 10);
}

static int (*ff8_field_key_tests[4])(ff8_field_state_common *);

template <size_t Index> static int ff8_field_key_test(ff8_field_state_common *field)
{
    uint8_t *argument = field->stack_data + field->stack_current_position * sizeof(uint32_t);
    uint32_t buttons;
    std::memcpy(&buttons, argument, sizeof(buttons));
    const uint32_t mapped_buttons = ff8_japanese_buttons_to_engine(buttons);
    std::memcpy(argument, &mapped_buttons, sizeof(mapped_buttons));
    const int result = ff8_field_key_tests[Index](field);
    std::memcpy(argument, &buttons, sizeof(buttons));
    return result;
}

int ff8_get_key_state(WPARAM dinput_scan_code)
{
    int virt_key = 0;

    // Esc menu Restart: for a moment only Ctrl+R reads as held (right Ctrl is enough), so the field, world map or battle
    // runs its own reset, and Q held meanwhile (L1 by default) does not make FFNx's Ctrl+Q quit
    if (ff8_esc_menu_restarting())
        return dinput_scan_code == DIK_RCONTROL || dinput_scan_code == DIK_R;

    if (!*ff8_externals.keyboard_state || dinput_scan_code > 0xFF)
    {
        return 0; // What are you doing, William?
    }

    switch (dinput_scan_code)
    {
    // Force real Q key, instead of directinput's positional DIK_Q (which is A in Azerty keyboards)
    case DIK_Q:
        virt_key = 'Q';
        break;
    case DIK_R:
        virt_key = 'R';
        break;
    // Keep the old implementation to prevent performance issues with using GetKeyState on each frame
    default: // DIK_LCONTROL, DIK_RCONTROL, and everything else
        return (*ff8_externals.keyboard_state)[dinput_scan_code];
    }

    return (GetKeyState(virt_key) & 0x8000) != 0;
}

int is_q_pressed = 0;

int ff8_is_window_active()
{
    if (gameHwnd == GetActiveWindow() || ff8_always_capture_input)
    {
        ff8_externals.engine_eval_keyboard_gamepad_input();
        ff8_externals.has_keyboard_gamepad_input();

        if (simulate_OK_button)
        {
            // Flag the button OK as pressed
            ff8_externals.engine_input_confirmed_buttons[1] = ff8_externals.engine_input_valid_buttons[1] = 0x40;

            // End simulation right here before we press this button by mistake in other windows
            simulate_OK_button = false;
        }

        // Allow to quit the game anywhere
        if ((ff8_get_key_state(DIK_LCONTROL) || ff8_get_key_state(DIK_RCONTROL)) && ff8_get_key_state(DIK_Q))
        {
            if (is_q_pressed > 20)
            {
                ((ff8_game_obj *)common_externals.get_game_object())->do_quit = 1;
                is_q_pressed = 0;
            }
            else
            {
                is_q_pressed += 1;
            }
        }
        else
        {
            is_q_pressed = 0;
        }

        ff8_esc_menu_update(ff8_get_key_state(DIK_ESCAPE));
    }

    return 0;
}

bool ff8_skip_movies()
{
    uint32_t mode = getmode_cached()->driver_mode;

    if (ff8_externals.movie_object->movie_is_playing)
    {
        if (mode == MODE_FIELD)
        {
            // Prevent game acting weird or wrong if movie is skipped
            if (*common_externals.current_field_id == 339 // dosea_2
            )
            {
                return false;
            }

            // Force last frame for field scripts
            ff8_externals.movie_object->movie_current_frame = 0xFFFF;
            (*ff8_externals.savemap_field)->current_frame = 0xFFFF;
            ff8_externals.sub_5304B0();
        }
        else if (mode == MODE_CREDITS)
        {
            if (enable_ffmpeg_videos)
                ff8_stop_movie();
            else
                ((void (*)())common_externals.stop_movie)();
        }

        return true;
    }
    else
    {
        if (mode == MODE_CREDITS)
        {
            *ff8_externals.credits_counter = 256;
            *ff8_externals.credits_loop_state = 18;

            return true;
        }
    }

    return false;
}

int ff8_opcode_battle(int unk)
{
    int ret = ff8_opcode_old_battle(unk);

    next_battle_scene_id = *ff8_externals.battle_encounter_id;
    next_music_is_battle = true;

    return ret;
}

uint32_t ff8_menu_battle_sound(void *battle_sound_data)
{
    // Battles started from the menu (Magical Lamp) skip the field and worldmap triggers
    next_battle_scene_id = *ff8_externals.global_battle_encounter_id_1CFF6E0;
    next_music_is_battle = true;

    return ((uint32_t (*)(void *))ff8_externals.sm_battle_sound)(battle_sound_data);
}

int ff8_toggle_battle_field()
{
    int ret = 0;

    if (gamehacks.wantsBattle())
        ret = ff8_externals.sub_47CA90();

    if (ret > 0)
    {
        next_battle_scene_id = *ff8_externals.battle_encounter_id;
        next_music_is_battle = true;
    }

    return ret;
}

int ff8_toggle_battle_worldmap(WORD *battle_id)
{
    int ret = 0;

    if (gamehacks.wantsBattle())
        ret = ff8_externals.sub_541C80(battle_id);

    if (ret > 0)
    {
        next_battle_scene_id = *battle_id;
        next_music_is_battle = true;
    }

    return ret;
}

uint32_t ff8_retry_configured_drive(char *filename, uint8_t *data)
{
    int32_t res = ff8_externals.sm_pc_read(filename, data);

    if (!res)
    {
        char dataDrive[8];
        char modifiedFilename[MAX_PATH];

        ff8_externals.reg_get_data_drive(dataDrive, 4);
        dataDrive[7] = '\0'; // For safety

        if (trace_files || trace_all)
            ffnx_trace("%s: filename=%s, dataDrive=%s, diskDataPath=%s\n", __func__, filename, dataDrive, ff8_externals.disk_data_path);

        if (GetDriveTypeA(dataDrive) == DRIVE_CDROM)
        {
            strcpy(modifiedFilename, dataDrive);
            char *filenameNoDrive = strrchr(filename, ':');
            if (filenameNoDrive != nullptr)
            {
                strncat(modifiedFilename, filenameNoDrive + 1, MAX_PATH);

                if (strncmp(modifiedFilename, filename, MAX_PATH) != 0)
                {
                    res = ff8_externals.sm_pc_read(modifiedFilename, data);

                    if (res)
                    {
                        strncpy(ff8_externals.disk_data_path, dataDrive, 260);
                        strncat(ff8_externals.disk_data_path, "\\", 260);

                        if (trace_files || trace_all)
                            ffnx_trace("%s: diskDataPath changed %s\n", __func__, ff8_externals.disk_data_path);
                    }
                }
            }
        }
    }

    return res;
}

uint32_t ff8_credits_main_loop_gfx_begin_scene(uint32_t unknown, struct game_obj *game_object)
{
    if (drawFFNxLogoFrame(game_object))
    {
        ff8_externals.input_fill_keystate();

        if (((ff8_externals.input_get_keyscan(0, 0) & ff8_externals.input_get_keyscan(1, 0)) & 0xF0) != 0)
        {
            stopDrawFFNxLogo();
        }

        return 0;
    }

    return common_begin_scene(unknown, game_object);
}

int credits_controller_music_play(void *data)
{
    int ret = ((int (*)(void *))ff8_externals.sdmusicplay)(data);

    intro_credits_music_start_time = highResolutionNow();

    return ret;
}

int credits_controller_input_call()
{
    if (*ff8_externals.credits_counter == 0)
    {
        int frameCountAdjusted = intro_credits_frames_between_music_start_and_first_image + *ff8_externals.credits_current_step_image * intro_credits_adjusted_frames + intro_credits_fade_frames;

        int realFramesEllapsed = int((60.0 / 1000.0) * (elapsedMicroseconds(intro_credits_music_start_time) / 1000.0));
        int waitFor = frameCountAdjusted - realFramesEllapsed;

        // Add frames on each image display
        if (waitFor > 0)
        {
            *ff8_externals.credits_current_image_global_counter_start += waitFor;
        }
    }

    return ((int (*)())ff8_externals.sub_52FE80)();
}

char new_game_text_cache[64] = "";
char load_game_text_cache[64] = "";

char *ff8_get_text_cached(int pool_id, int cat_id, int text_id, int a4, char *cache)
{
    if (*cache == '\0')
    {
        memcpy(cache, ((char *(*)(int, int, int, int))ff8_externals.get_text_data)(pool_id, cat_id, text_id, a4), sizeof(new_game_text_cache));
    }

    return cache;
}

char *ff8_get_text_cached_new_game(int pool_id, int cat_id, int text_id, int a4)
{
    return ff8_get_text_cached(pool_id, cat_id, text_id, a4, new_game_text_cache);
}

char *ff8_get_text_cached_load_game(int pool_id, int cat_id, int text_id, int a4)
{
    return ff8_get_text_cached(pool_id, cat_id, text_id, a4, load_game_text_cache);
}

int ff8_create_save_file(int slot, char *save)
{
    int ret = ((int (*)(int, char *))ff8_externals.create_save_file_sub_4C6E50)(slot, save);

    uint8_t savefile_slot = slot > 1 ? 2 : 1;
    uint8_t savefile_save = atoi(&save[strlen(save) - 2]) + 1;
    ffnx_trace("Save: user saved in slot%d_save%02i\n", savefile_slot, savefile_save);
    metadataPatcher.updateFF8(savefile_slot, savefile_save);

    return ret;
}

int ff8_create_save_file_chocobo_world(int unused, int data_source, int offset, size_t size)
{
    int ret = ((int (*)(int, int, int, size_t))ff8_externals.create_save_chocobo_world_file_sub_4C6620)(unused, data_source, offset, size);

    ffnx_trace("Save: user saved in slot:choco\n");
    if (ret > 0)
        metadataPatcher.updateFF8(3, 0);

    return ret;
}

int ff8_cardgame_postgame_func_534BC0()
{
    g_FF8SteamAchievements->unlockPlayTripleTriadAchievement();
    return ff8_externals.cardgame_func_534BC0();
}

void ff8_cardgame_enter_hook_sub_460B60(float a1)
{
    g_FF8SteamAchievements->initOwnedTripleTriadRareCards(ff8_externals.savemap->triple_triad);
    ((void (*)(float))ff8_externals.sub_460B60)(a1);
}

void ff8_cardgame_exit_hook_sub_4972A0()
{
    g_FF8SteamAchievements->unlockLoserTripleTriadAchievement(ff8_externals.savemap->triple_triad);
    ((void (*)())ff8_externals.sub_4972A0)();
}

int ff8_cardgame_add_card_to_squall_original(int card_idx)
{
    // update known cards
    if (card_idx >= 77)
        ff8_externals.savemap->triple_triad.cards_rare[(card_idx - 77) / 8] |= 1 << ((card_idx - 77) % 8);
    else
        ff8_externals.savemap->triple_triad.cards[card_idx] |= 0x80u;

    // add card to squall
    if (card_idx >= 77)
    {
        ff8_externals.savemap->triple_triad.card_locations[card_idx - 77] = 240; // SQUALL
        return 0;
    }
    else if ((ff8_externals.savemap->triple_triad.cards[card_idx] & 0x7Fu) >= 100)
    {
        return -1;
    }
    else
    {
        ++ff8_externals.savemap->triple_triad.cards[card_idx];
        return 0;
    }
}

int ff8_cardgame_add_card_to_squall(int card_idx)
{
    int ret = ff8_cardgame_add_card_to_squall_original(card_idx);
    g_FF8SteamAchievements->unlockCollectorTripleTriadAchievement(ff8_externals.savemap->triple_triad);
    return ret;
}

int ff8_cardgame_update_card_with_location_original(int card_idx, int card_location)
{
    if (card_idx >= 77)
    {
        ff8_externals.savemap->triple_triad.card_locations[card_idx - 77] = card_location;
        return 0;
    }
    else
    {
        byte card_value = ff8_externals.savemap->triple_triad.cards[card_idx];
        if (card_location == 240) // SQUALL location
        {
            if ((card_value & 0x7Fu) < 100)
            {
                ff8_externals.savemap->triple_triad.cards[card_idx] = card_value + 1;
                return 0;
            }
        }
        else if ((card_value & 0x7F) != 0)
        {
            ff8_externals.savemap->triple_triad.cards[card_idx] = card_value - 1;
            return 0;
        }
        return -1;
    }
}

int ff8_cardgame_update_card_with_location(int card_idx, int card_location)
{
    int ret = ff8_cardgame_update_card_with_location_original(card_idx, card_location);
    if (card_location == 240) // Squall location
    {
        g_FF8SteamAchievements->unlockCollectorTripleTriadAchievement(ff8_externals.savemap->triple_triad);
    }
    return ret;
}

int ff8_cardgame_sub_535D00(void *tt_data)
{
    uint16_t prev_card_wins = ff8_externals.savemap->triple_triad.victory_count;
    int ret = ff8_externals.cardgame_sub_535D00(tt_data);
    if (ff8_externals.savemap->triple_triad.victory_count > prev_card_wins)
    {
        g_FF8SteamAchievements->increaseCardWinsAndUnlockProfessionalAchievement();
    }
    return ret;
}

int ff8_field_opcode_CARDGAME(int field_data)
{
    int ret = ff8_externals.opcode_cardgame(field_data);
    if (ret == 2) // cardgame exited
    {
        uint8_t deck_id = *ff8_externals.cardgame_deck_id_1DCD7AD;
        int cardgame_result = *(int *)(field_data + 324);
        if (deck_id == 202 && cardgame_result == 0) // Won against quistis
        {
            g_FF8SteamAchievements->unlockCardClubMasterAchievement(ff8_externals.savemap->field);
        }
    }
    return ret;
}

void ff8_enable_gf_sub_47E480(int gf_idx)
{
    ff8_externals.savemap->gfs[gf_idx].exists |= 1u;
    // NOTE: This function for Diablos is called when starting his battle
    if (gf_idx != SteamAchievementsFF8::DIABLOS_GF_IDX)
    {
        g_FF8SteamAchievements->unlockGuardianForceAchievement(gf_idx);
    }
}

void ff8_update_seed_exp_4C30E0(int seed_lvl)
{
    ff8_externals.update_seed_exp_4C30E0(seed_lvl);
    g_FF8SteamAchievements->unlockTopSeedRankAchievement(ff8_externals.savemap->field_header.seedExp);
}

int ff8_field_opcode_POPM_W(void *field_data, int memory_offset)
{
    int ret = ff8_externals.opcode_popm_w(field_data, memory_offset);
    if (memory_offset == 16) // seed exp
    {
        g_FF8SteamAchievements->unlockTopSeedRankAchievement(ff8_externals.savemap->field_header.seedExp);
    }
    if (memory_offset == 256 && ff8_externals.savemap->field.game_moment == 3000) // Ragnarok found
    {
        g_FF8SteamAchievements->unlockRagnarokAchievement();
    }
    return ret;
}

int ff8_field_opcode_POPM_B(void *field_data, int memory_offset)
{
    int ret = ff8_externals.opcode_popm_b(field_data, memory_offset);
    if (memory_offset == 0x130 || memory_offset == 0x131) // timber maniacs offset
    {
        g_FF8SteamAchievements->unlockTimberManiacsAchievement(ff8_externals.savemap->field.timber_maniacs);
    }
    return ret;
}

int ff8_field_opcode_ADDSEEDLEVEL(void *field_data)
{
    int ret = ff8_externals.opcode_addseedlevel(field_data);
    g_FF8SteamAchievements->unlockTopSeedRankAchievement(ff8_externals.savemap->field_header.seedExp);
    return ret;
}

void ff8_field_update_seed_level()
{
    ((void (*)())ff8_externals.field_update_seed_level_52B140)();
    g_FF8SteamAchievements->unlockTopSeedRankAchievement(ff8_externals.savemap->field_header.seedExp);
    g_FF8SteamAchievements->unlockMaxGilAchievement(ff8_externals.savemap->gil);
    g_FF8SteamAchievements->unlockFirstSalaryAchievement();
}

void ff8_worldmap_update_seed_level()
{
    ((void (*)())ff8_externals.worldmap_update_seed_level_651C10)();
    g_FF8SteamAchievements->unlockTopSeedRankAchievement(ff8_externals.savemap->field_header.seedExp);
    g_FF8SteamAchievements->unlockMaxGilAchievement(ff8_externals.savemap->gil);
    g_FF8SteamAchievements->unlockFirstSalaryAchievement();
}

// Replacing a specific call that is called when player remodel weapon just before assigning the new
// weapon id to the character
int ff8_menu_junkshop_get_char_id_hook_4ABC40(int chars_available_bitmap, int char_idx)
{
    int char_id = ff8_externals.sub_4ABC40(chars_available_bitmap, char_idx);
    g_FF8SteamAchievements->initPreviousWeaponIdBeforeUpgrade(char_id, ff8_externals.savemap->chars[char_id].weapon_id);
    return char_id;
}

// Replacing a specific call that is called when player remodel weapon just after assigning the new
// weapon id to the character
int ff8_menu_junkshop_hook_4EA770(int a1, uint32_t a2)
{
    int ret = ff8_externals.sub_4EA770(a1, a2);
    g_FF8SteamAchievements->unlockUpgradeWeaponAchievement(*ff8_externals.savemap);
    return ret;
}

// Replacing a call done before computing max HP for a character in order to get the
// index "party_char_id"
void ff8_hook_sub_4954B0(int party_char_id)
{
    ff8_externals.sub_4954B0(party_char_id);
    g_FF8SteamAchievements->initStatCharIdUnderStatCompute(party_char_id);
}

int ff8_compute_char_max_hp_496310(int multiplier, int char_id)
{
    int max_hp_mul = ff8_externals.compute_char_max_hp_496310(multiplier, char_id);
    byte stat_char_id = g_FF8SteamAchievements->getStatCharIdUnderStatCompute();
    if (stat_char_id != 0xFFu)
    {
        int max_hp = ff8_externals.char_comp_stats_1CFF000[stat_char_id].unk3[14] * max_hp_mul / 100;
        g_FF8SteamAchievements->unlockMaxHpAchievement(max_hp);
    }
    return max_hp_mul;
}

int ff8_field_opcode_ADDGIL(void *field_data)
{
    int ret = ff8_externals.opcode_addgil(field_data);
    g_FF8SteamAchievements->unlockMaxGilAchievement(ff8_externals.savemap->gil);
    return ret;
}

void ff8_menu_shop_sub_4EBE40(byte *menu_data)
{
    uint16_t menu_op = *(uint16_t *)(menu_data + 16);
    bool is_menu_sell_buy = ((*ff8_externals.menu_data_1D76A9C) & 0x40) != 0;
    ((void (*)(byte *))ff8_externals.menu_shop_sub_4EBE40)(menu_data);
    byte is_sell = *(byte *)(menu_data + 70);
    if (menu_op == 12 && is_menu_sell_buy && is_sell)
    {
        uint32_t gil = *(uint32_t *)(menu_data + 40);
        g_FF8SteamAchievements->unlockMaxGilAchievement(gil);
    }
}

int ff8_battle_menu_add_exp_and_bonus_496CB0(int party_char_id, uint16_t exp)
{
    byte char_id = *(ff8_externals.character_data_1CFE74C + party_char_id);
    int ret = ff8_externals.battle_menu_add_exp_and_stat_bonus_496CB0(party_char_id, exp);
    if (char_id != 0xFF)
    {
        int level = ff8_externals.get_char_level_4961D0(ff8_externals.savemap->chars[char_id].exp, char_id);
        g_FF8SteamAchievements->unlockTopLevelAchievement(level);
    }
    if (*ff8_externals.global_battle_encounter_id_1CFF6E0 == SteamAchievementsFF8::DIABLOS_ENCOUNTER_ID)
    {
        g_FF8SteamAchievements->unlockGuardianForceAchievement(SteamAchievementsFF8::DIABLOS_GF_IDX);
    }
    return ret;
}

// Replace a function that is called before increasing the kills of a character
void ff8_battle_after_enemy_kill_sub_494AF0(int party_char_id, int monster_id, int current_actor_second_byte, int a2)
{
    // NOTE: achievement function needs to be called before since 494AF0 increase GF kills
    g_FF8SteamAchievements->increaseKillsAndTryUnlockAchievement(*ff8_externals.savemap);
    ff8_externals.battle_sub_494AF0(party_char_id, monster_id, current_actor_second_byte, a2);
}

// This function does not replace any hooked function, it is just a helper function for the drawpoint logic
void handle_drawpoint_update()
{
    if (enable_steam_achievements)
    {
        g_FF8SteamAchievements->increaseMagicDrawsAndTryUnlockAchievement(*ff8_externals.savemap);
    }

    if (ff8_remastered_edition)
    {
        // NOTE:Achievement is unlocked at 100, there is no need to increase it further also because
        // it uses only 7 bits to store the draw magic count
        if (ff8_externals.savemap->header.curr_disk.bytes.magic_finder_storage < 100)
        {
            ff8_externals.savemap->header.curr_disk.bytes.magic_finder_storage++;
        }
    }
}

int ff8_opcode_drawpoint_sub_4A0850(int a1, int draw_magic_count)
{
    int ret = ff8_externals.opcode_drawpoint_sub_4A0850(a1, draw_magic_count);
    handle_drawpoint_update();
    return ret;
}

void ff8_set_drawpoint_state_52D190(uint8_t drawpoint_id, char value)
{
    ff8_externals.set_drawpoint_state_521D90(drawpoint_id, value);
    handle_drawpoint_update();
}

int ff8_battle_get_magic_draw_amount_48FD20(int actor_idx, int monster_id, int magic_id)
{
    int ret = ff8_externals.battle_get_draw_magic_amount_48FD20(actor_idx, monster_id, magic_id);
    if (enable_steam_achievements)
    {
        g_FF8SteamAchievements->increaseMagicStockAndTryUnlockAchievement(*ff8_externals.savemap);
    }

    if (ff8_remastered_edition)
    {
        // NOTE:Achievement is unlocked at 100, there is no need to increase it further also because
        // it uses only 7 bits to store the draw magic count
        if (ff8_externals.savemap->header.curr_disk.bytes.draw_magic_storage < 100)
        {
            ff8_externals.savemap->header.curr_disk.bytes.draw_magic_storage++;
        }
    }
    return ret;
}

char ff8_menu_use_item_sub_4F81F0(int menu_data_pointer)
{
    uint16_t mode = *(uint16_t *)(menu_data_pointer + 16);
    char ret = ff8_externals.menu_use_items_sub_4F81F0(menu_data_pointer);
    if (mode == 111) // Show quistis blue magic unlocked message
    {
        g_FF8SteamAchievements->unlockQuistisLimitBreaksAchievement(ff8_externals.savemap->lb.quistis_lb);
    }
    return ret;
}

int ff8_play_sfx_at_unlock_rinoa_limit_break(int a1, int a2, uint32_t a3, uint32_t a4)
{
    int ret = ((int (*)(int, int, uint32_t, uint32_t))ff8_externals.sfx_play_to_current_playing_channel)(a1, a2, a3, a4);
    g_FF8SteamAchievements->unlockRinoaLimitBreaksAchievement(ff8_externals.savemap->lb.angelo_completed_lb);
    return ret;
}

void ff8_obtain_proof_of_omega(int tut_info_id)
{
    ff8_externals.update_tutorial_info_4AD170(tut_info_id);
    g_FF8SteamAchievements->unlockOmegaDestroyedAchievement();
}

void ff8_battle_after_set_result_to_won_sub_494D40()
{
    ff8_externals.battle_sub_494D40();
    if (*ff8_externals.global_battle_encounter_id_1CFF6E0 == 750 && *ff8_externals.battle_result_state_1CFF6E7 == 4)
    { // Won Pupu encounter
        g_FF8SteamAchievements->unlockPupuQuestAchievement(ff8_externals.savemap->worldmap.pupu_quest);
    }
}

int ff8_menu_choco_add_item_to_player_47ED00(int item_id, char quantity)
{
    int ret = ff8_externals.add_item_to_player_sub_47ED00(item_id, quantity);
    g_FF8SteamAchievements->unlockChocoLootAchievement();
    return ret;
}

void ff8_menu_chocobo_sub_4FF8F0()
{
    ff8_externals.menu_chocobo_sub_4FF8F0();
    g_FF8SteamAchievements->unlockTopLevelBokoAchievement(ff8_externals.savemap->choco_world.level);
}

int ff8_world_sub_54D7E0(WORD *a1)
{
    bool obel_quest_was_finished = ff8_externals.savemap->worldmap.obel_quest[2] & 1;
    int ret = ((int (*)(WORD *))ff8_externals.sub_54D7E0)(a1);
    if (!obel_quest_was_finished && (ff8_externals.savemap->worldmap.obel_quest[2] & 1))
    {
        g_FF8SteamAchievements->unlockObelLakeQuestAchievement();
    }
    return ret;
}

// NOTE:Re-implementation of the function to add item to player items (sub_47ED00)
// because the original function in FF8 exe code has been completely replaced
int ff8_add_item_to_player(int item_id, char quantity)
{
    if (ff8_kernel_item_active())
        return ff8_kernel_item_add(item_id, quantity);
    if (!item_id)
    {
        return 0;
    }

    auto items = ff8_player_items();
    for (size_t i = 0; i < items.size(); ++i)
    {
        if (items[i].item_id == item_id)
        {
            items[i].item_quantity += quantity;
            if (items[i].item_quantity < 100)
            {
                return 0;
            }
            else
            {
                items[i].item_quantity = 100;
                return 1;
            }
        }
    }

    int open_slot = 0;
    for (open_slot = 0; open_slot < 198 && items[open_slot].item_id; open_slot++)
        ;
    if (open_slot >= 198)
    {
        return 1;
    }
    items[open_slot].item_id = item_id;
    items[open_slot].item_quantity += quantity;
    if (items[open_slot].item_quantity < 100)
    {
        return 0;
    }
    else
    {
        items[open_slot].item_quantity = 100;
        return 1;
    }
}

int ff8_add_item_to_player_wrapper(int item_id, char quantity)
{
    int ret = ff8_add_item_to_player(item_id, quantity);
    if (SteamAchievementsFF8::itemIsMagazine(item_id))
    {
        g_FF8SteamAchievements->unlockMagazineAddictAchievement(ff8_player_items());
    }
    return ret;
}

void ff8_menu_shop_update_gil_and_items(int gil)
{
    bool bought_magazine = false;
    auto items = ff8_player_items();
    for (size_t i = 0; i < items.size(); ++i)
    {
        if (SteamAchievementsFF8::itemIsMagazine(items[i].item_id) && ff8_externals.menu_shop_staged_items_1D8D058[items[i].item_id] > items[i].item_quantity)
        {
            bought_magazine = true;
            break;
        }
    }

    ff8_externals.menu_shop_update_gil_and_items_4EB9F0(gil);

    if (bought_magazine)
    {
        g_FF8SteamAchievements->unlockMagazineAddictAchievement(ff8_player_items());
    }
}

int ff8_limit_fps()
{
    static time_t last_gametime;
    time_t gametime;
    double framerate = 30.0f;

    struct ff8_game_obj *game_object = (ff8_game_obj *)common_externals.get_game_object();
    struct game_mode *mode = getmode_cached();

    // For cross music play (vanilla music only)
    qpc_get_time(&gametime);
    *ff8_externals.time_volume_change_related_1A78BE0 = (1000.0 / game_object->countspersecond) * qpc_diff_time(&gametime, &last_gametime, nullptr);

    if (ff8_fps_limiter < FPS_LIMITER_60FPS)
    {
        switch (mode->driver_mode)
        {
        case MODE_BATTLE:
            if (ff8_fps_limiter < FPS_LIMITER_30FPS)
                framerate = 15.0f;
            break;
        case MODE_CREDITS:
        case MODE_CARDGAME:
            framerate = 60.0f;
            break;
        }
    }
    else
    {
        switch (mode->driver_mode)
        {
        case MODE_FIELD:
        case MODE_WORLDMAP:
        case MODE_BATTLE:
        case MODE_SWIRL:
        case MODE_CREDITS:
            framerate = 60.0f;
            break;
        }
    }

    switch (mode->mode)
    {
    case FF8_MODE_MENU:
    case FF8_MODE_TUTO:
    case FF8_MODE_11:
        framerate = 60.0f;
        break;
    }

    framerate *= gamehacks.getCurrentSpeedhack();
    double frame_time = game_object->countspersecond / framerate;

    do
        qpc_get_time(&gametime);
    while (gametime > last_gametime && qpc_diff_time(&gametime, &last_gametime, nullptr) < frame_time);

    last_gametime = gametime;

    return 0;
}

int ff8_main_menu_controller(ff8_menu_save_task *task)
{
    constexpr unsigned save_count = 30;
    constexpr unsigned full_progress = 4096;
    constexpr unsigned max_updates = 8;
    const bool main_menu = getmode_cached()->mode == FF8_MODE_MAIN_MENU;
    const bool scanning = main_menu && task->state >= 24 && task->state <= 27;
    const bool loading = main_menu && task->state >= 72 && task->state <= 76;
    auto controller = reinterpret_cast<int (*)(ff8_menu_save_task *)>(ff8_externals.main_menu_controller);

    if (!scanning && !loading)
    {
        return controller(task);
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(2);
    int ret = 0;
    for (unsigned update = 0; update < max_updates; ++update)
    {
        const uint16_t previous_state = task->state;
        const uint8_t previous_index = task->scan_index;
        const uint16_t previous_progress = task->state == 24 ? 0 : task->progress;

        // Let native I/O checks decide completion instead of waiting for the bar to fill.
        if ((scanning && task->state == 25 && task->scan_index >= save_count) || (loading && task->state == 75))
        {
            task->progress = full_progress;
        }

        ret = controller(task);

        if (scanning)
        {
            if (task->state < 25 || task->state > 27)
                break;

            unsigned half_slots = 2 * std::min<unsigned>(task->scan_index, save_count);
            if (task->state == 26 || task->state == 27)
                ++half_slots;
            unsigned progress = std::max<unsigned>(previous_progress, half_slots * full_progress / (2 * save_count));
            task->progress = static_cast<uint16_t>(std::min(full_progress, progress));
        }
        else if (task->state < 72 || task->state > 76)
        {
            break;
        }

        // Yield on pending I/O or the frame budget instead of spinning through more polls.
        if ((task->state == previous_state && task->scan_index == previous_index) || std::chrono::steady_clock::now() >= deadline)
        {
            break;
        }
    }

    return ret;
}

double ff8_menu_limit_fps(time_t *)
{
    ff8_limit_fps();
    common_externals.get_time(ff8_externals.menu_timestamp);

    // Satisfy the native comparison so it does not wait a second time.
    return *ff8_externals.menu_frame_time;
}

void ff8_field_3d_models_push_rects(int a1, uint16_t *a2, int a3, int a4)
{
    field_current_poly = a2;

    ff8_externals.field_push_mch_vertices_rect_sub_533A90(a1, a2, a3, a4);

    field_current_poly = nullptr;
}

void ff8_field_calc_triangle_condition()
{
    ff8_externals.calc_model_triangle_condition_sub_45EE10();

    // The current rect is refused, but this is a rect, with 4 vertices, and only one triangle was checked here (field_current_poly[0], field_current_poly[1], field_current_poly[2])
    if (uint32_t(*ff8_externals.calc_model_poly_condition_result_dword_1CA8A70) >= 1500000)
    {
        // Retry with another triangle (field_current_poly[1], field_current_poly[2], field_current_poly[3])
        ff8_externals.set_current_triangle_sub_45E160(ff8_externals.dword_1DC6314[field_current_poly[1]], ff8_externals.dword_1DC6314[field_current_poly[2]], ff8_externals.dword_1DC6314[field_current_poly[3]]);
        ff8_externals.calc_model_triangle_condition_sub_45EE10();

        // With this triangle, a negative result is OK, so we override the result for the game to accept it
        *ff8_externals.calc_model_poly_condition_result_dword_1CA8A70 = *ff8_externals.calc_model_poly_condition_result_dword_1CA8A70 > -1500000 && *ff8_externals.calc_model_poly_condition_result_dword_1CA8A70 <= 0 ? 1 : 1500001;
    }

    field_current_poly += 14;
}

void ff8_init_hooks(struct game_obj *_game_object)
{
    struct ff8_game_obj *game_object = (struct ff8_game_obj *)_game_object;

    game_object->dddevice = &_fake_dddevice;
    game_object->front_surface[0] = &_fake_dd_front_surface;
    game_object->front_surface[1] = &_fake_dd_back_surface;
    game_object->dd2interface = &_fake_dddevice;
    game_object->d3d2device = &_fake_d3d2device;

    if (ff8_ssigpu_debug)
        ff8_externals.show_vram_window();

    replace_function(ff8_externals.engine_eval_process_input, ff8_is_window_active);
    replace_function(ff8_externals.get_key_state, ff8_get_key_state);

    if (ff8_remastered_edition && !JP_VERSION && game_language == GAME_LANGUAGE_JP)
    {
        // Localized scripts use Japanese action bits; physical input keeps the engine's configured bindings.
        constexpr uint32_t opcodes[] = {0x6D, 0x6E, 0x14C, 0x14D};
        constexpr auto handlers = std::array{ff8_field_key_test<0>, ff8_field_key_test<1>, ff8_field_key_test<2>, ff8_field_key_test<3>};

        for (size_t i = 0; i < handlers.size(); ++i)
        {
            ff8_field_key_tests[i] = reinterpret_cast<int (*)(ff8_field_state_common *)>(common_externals.execute_opcode_table[opcodes[i]]);
            patch_code_dword(uint32_t(&common_externals.execute_opcode_table[opcodes[i]]), uint32_t(handlers[i]));
        }
    }

    replace_function(ff8_externals.swirl_sub_56D390, swirl_sub_56D390);
    patch_code_byte(ff8_externals.swirl_wipe_init + 0x42, 0xA); // Native smooth 2D quads instead of smooth lines.
    replace_call(ff8_externals.swirl_wipe_draw + 0x14, reinterpret_cast<void *>(ff8_externals.swirl_allocate_quads));
    replace_call(ff8_externals.swirl_wipe_draw + 0x1B6, ff8_swirl_draw_wipe);
    replace_call(ff8_externals.worldmap_with_fog_sub_53FAC0 + (FF8_US_VERSION ? 0xB3C : (JP_VERSION ? 0xB24 : 0xB2F)), ff8_wm_set_render_to_vram_current_screen_flag_before_battle);
    replace_function(ff8_externals.set_render_to_vram_current_screen_flag_before_battle, ff8_set_render_to_vram_current_screen_flag_before_battle);
    replace_call(ff8_externals.swirl_enter + 0x9, ff8_swirl_init);

    replace_function(common_externals.destroy_tex_header, ff8_destroy_tex_header);
    replace_function(common_externals.load_tex_file, ff8_load_tex_file);

    replace_function(common_externals.open_file, ff8_open_file);
    replace_call(uint32_t(ff8_externals.fs_archive_search_filename) + 0x10, ff8_fs_archive_search_filename2);
    replace_call(ff8_externals.moriya_filesystem_open + 0x126, ff8_fs_archive_sub_archive_get_filename);
    // Open temp.fs/temp.fl/temp.fi
    replace_call(ff8_externals.moriya_filesystem_open + 0x705, ff8_fs_archive_open_temp);
    // Search file in temp.fs archive (field)
    replace_call(ff8_externals.moriya_filesystem_open + 0x776, ff8_fs_archive_search_filename_sub_archive);
    // Search file in FS archive
    replace_call(ff8_externals.moriya_filesystem_open + 0x83C, ff8_fs_archive_search_filename_sub_archive);
    replace_function(ff8_externals._open, ff8_open);
    replace_function(ff8_externals.fopen, ff8_fopen);
    if (ff8_remastered_edition)
    {
        replace_function(uint32_t(ff8_externals._lseek), ff8_lseek);
        replace_function(uint32_t(ff8_externals._read), ff8_read);
        replace_function(uint32_t(ff8_externals._write), ff8_write);
        replace_function(uint32_t(ff8_externals._close), ff8_close);
        replace_function(uint32_t(ff8_externals._filelength), ff8_filelength);
        replace_function(ff8_externals.field_filename_concat_extension, ff8_fs_archive_field_concat_extension);
    }
    replace_call(ff8_externals.moriya_filesystem_close + 0x1F, ff8_fs_archive_free_file_container_sub_archive);

    ff8_read_file = (uint32_t (*)(uint32_t, void *, struct ff8_file *))common_externals.read_file;
    ff8_close_file = (void (*)(struct ff8_file *))common_externals.close_file;

    // #####################
    // Adding LZ4 support to FS archives
    // #####################

    // Insert a call to ff8_fs_archive_patch_compression to pass the compression type
    // 83 BD D4 FD FF FF 01|0F 84(addrCompre)|E9(addrUnkComp)
    // 51|E8 (addrPatch)|83 C4 04|E9(addrCompre) 90 90 90 90
    uint32_t read_or_uncompress_fs_data_jump_to_uncompress = *(uint32_t *)(ff8_externals.read_or_uncompress_fs_data + 0x54 + 2);
    memcpy_code(ff8_externals.read_or_uncompress_fs_data + 0x4D, "\x51\xE8\x00\x00\x00\x00\x83\xC4\x04\xE9\x00\x00\x00\x00\x90\x90\x90\x90", 18);
    replace_call(ff8_externals.read_or_uncompress_fs_data + 0x4D + 1, ff8_fs_archive_patch_compression);
    patch_code_dword(ff8_externals.read_or_uncompress_fs_data + 0x4D + 10, read_or_uncompress_fs_data_jump_to_uncompress - 1);
    // Obtain the compressed and the uncompressed sizes
    replace_call(ff8_externals.read_or_uncompress_fs_data + 0x153, ff8_fs_archive_malloc_source_data);
    replace_call(ff8_externals.read_or_uncompress_fs_data + 0x188, ff8_fs_archive_malloc_target_data);
    // Replace the LZS algorithm by LZ4 if compression type is 2
    replace_call(ff8_externals.read_or_uncompress_fs_data + 0x1E6, ff8_fs_archive_uncompress_data);

    memset_code(ff8_externals.movie_hack1, 0x90, 14);
    memset_code(ff8_externals.movie_hack2, 0x90, 8);

    ff8_externals.d3dcaps[0] = true;  // Has DDSCAPS_OVERLAY capability in Hardware Emulation Layer + Enable alpha on textures
    ff8_externals.d3dcaps[1] = true;  // Enable alpha on textures
    ff8_externals.d3dcaps[2] = false; // Emulate substractive blending via non-paletted texture if enabled
    ff8_externals.d3dcaps[3] = true;  // Seems to divide by 2 one vertex if disabled
    ff8_externals.d3dcaps[4] = false;
    *ff8_externals.sub_blending_capability = true;
    patch_code_byte(ff8_externals.sub_45CDD0 + 0x12, 2); // Force comparison to current driver, to enable substractive blending in field fade in/out

    // Fix save format
    if (version == VERSION_FF8_12_FR_NV || version == VERSION_FF8_12_SP_NV || version == VERSION_FF8_12_IT_NV)
    {
        unsigned char ff8fr_savefix1[] = "\xC0\xEA\x03\x8A\x41\x6D\x80\xE2"
                                         "\x01\x24\xFE\x0A\xD0\x88\x51\x6D";
        unsigned char ff8fr_savefix2[] = "\x8A\x50\x6D\xC0\xE9\x03\x80\xE1"
                                         "\x01\x80\xE2\xFE\x0A\xCA\x88\x48"
                                         "\x6D";

        memcpy_code(ff8_externals.sub_53BB90 + 0x952, ff8fr_savefix1, sizeof(ff8fr_savefix1) - 1);
        memcpy_code(ff8_externals.sub_53C750 + 0x8B0, ff8fr_savefix1, sizeof(ff8fr_savefix1) - 1);

        memcpy_code(ff8_externals.sub_544630 + 0xE2, ff8fr_savefix2, sizeof(ff8fr_savefix2) - 1);

        patch_code_byte(ff8_externals.sub_544630 + 0x12F, 0x7D);

        patch_code_byte(ff8_externals.sub_548080 + 0x174, 0x6E);
        patch_code_byte(ff8_externals.sub_548080 + 0x1A3, 0x6E);
        patch_code_byte(ff8_externals.sub_548080 + 0x1C7, 0x6E);
        patch_code_byte(ff8_externals.sub_548080 + 0x1E5, 0x6E);

        patch_code_byte(ff8_externals.sub_549E80 + 0x1CE, 0x6E);

        patch_code_byte(ff8_externals.sub_546100 + 0x952, 0x6D);
        patch_code_byte(ff8_externals.sub_546100 + 0x9A6, 0x74);

        patch_code_byte(ff8_externals.sub_546100 + 0xA23, 0x7C);
        patch_code_byte(ff8_externals.sub_546100 + 0xA67, 0x7C);
        patch_code_byte(ff8_externals.sub_546100 + 0xA90, 0x7C);

        patch_code_byte(ff8_externals.sub_54A0D0 + 0x151, 0x6E);

        patch_code_byte(ff8_externals.sub_54D7E0 + 0xB6, 0x74);
        patch_code_byte(ff8_externals.sub_54D7E0 + 0xE0, 0x74);
        patch_code_byte(ff8_externals.sub_54D7E0 + 0x14A, 0x7C);

        patch_code_byte(ff8_externals.sub_54FDA0 + 0x51, 0x70);
        patch_code_byte(ff8_externals.sub_54FDA0 + 0xB6, 0x70);
        patch_code_byte(ff8_externals.sub_54FDA0 + 0x17F, 0x70);
        patch_code_byte(ff8_externals.sub_54FDA0 + 0x1C7, 0x70);
        patch_code_byte(ff8_externals.sub_54FDA0 + 0x1DB, 0x70);
    }

    // Update the metadata file when a save file is modified
    if (steam_edition)
    {
        replace_call(ff8_externals.main_menu_controller + (JP_VERSION ? 0x1004 : 0xF8D), ff8_create_save_file);
        replace_call(ff8_externals.menu_chocobo_world_controller + 0x9F6, ff8_create_save_file_chocobo_world);
        replace_call(ff8_externals.menu_chocobo_world_controller + (JP_VERSION ? 0xF8D : 0xFA3), ff8_create_save_file_chocobo_world);
        replace_call(ff8_externals.menu_chocobo_world_controller + (JP_VERSION ? 0x11A5 : 0x11BB), ff8_create_save_file_chocobo_world);
        replace_call(ff8_externals.menu_chocobo_world_controller + (JP_VERSION ? 0x13D6 : 0x13EC), ff8_create_save_file_chocobo_world);
    }

    // don't set system speaker config to stereo
    memset_code(common_externals.directsound_create + 0x6D, 0x90, 34);

    if (NV_VERSION)
    {
        // Keep the shared half-pixel correction for ordinary rendering, but not the swirl zoom geometry.
        patch_code_double(ff8_externals.nvidia_half_pixel_fix_double, 0.0);
        patch_code_float(ff8_externals.nvidia_half_pixel_fix_float, 0.0f);

        patch_code_dword(ff8_externals.swirl_zoom_transition + 0x3E, uint32_t(&ff8_swirl_half_pixel_double));
        patch_code_dword(ff8_externals.swirl_zoom_transition + 0xAC, uint32_t(&ff8_swirl_half_pixel_float));
        patch_code_dword(ff8_externals.swirl_zoom_transition + 0xBC, uint32_t(&ff8_swirl_half_pixel_float));
        patch_code_dword(ff8_externals.swirl_zoom_transition + 0xC7, uint32_t(&ff8_swirl_half_pixel_float));
        patch_code_dword(ff8_externals.swirl_zoom_transition + 0xE5, uint32_t(&ff8_swirl_half_pixel_float));
    }

    memcpy_code(ff8_externals.sub_4653B0 + 0xA5, texture_reload_fix1, sizeof(texture_reload_fix1));
    replace_function(ff8_externals.sub_4653B0 + 0xA5 + sizeof(texture_reload_fix1), texture_reload_hack1);

    memcpy_code(ff8_externals.sub_465720 + 0xB3, texture_reload_fix2, sizeof(texture_reload_fix2));
    replace_function(ff8_externals.sub_465720 + 0xB3 + sizeof(texture_reload_fix2), texture_reload_hack2);

    patch_code_dword(uint32_t(ff8_externals.menu_callbacks[16].func) + 0x8, uint32_t(ff8_main_menu_controller));
    patch_code_word(ff8_externals.main_menu_render_sub_4E5550 + 0xF6, 0xFFFF);

    // #####################
    // new timer calibration
    // #####################

    // replace time diff
    replace_function((uint32_t)common_externals.diff_time, qpc_diff_time);

    if (ff8_fps_limiter >= FPS_LIMITER_DEFAULT)
    {
        // replace rdtsc timing
        replace_function((uint32_t)common_externals.get_time, qpc_get_time);

        // override the timer calibration
        QueryPerformanceFrequency((LARGE_INTEGER *)&game_object->_countspersecond);
        game_object->countspersecond = (double)game_object->_countspersecond;

        replace_function(ff8_externals.fps_limiter, ff8_limit_fps);

        replace_call(ff8_externals.menu_main_loop + 0x188, ff8_menu_limit_fps);
        replace_call(ff8_externals.menu_main_loop + 0x1C1, ff8_menu_limit_fps);
    }

    // Gamepad
    replace_function(ff8_externals.dinput_init_gamepad, ff8_init_gamepad);
    replace_function(ff8_externals.dinput_update_gamepad_status, ff8_update_gamepad_status);
    replace_function(ff8_externals.dinput_get_input_device_capabilities_number_of_buttons, ff8_get_input_device_capabilities_number_of_buttons);

    if (steam_stock_launcher)
    {
        // Create ff8input.cfg with the same default values than the FF8_Launcher

        // When the game starts without ff8input.cfg file
        patch_code_byte(ff8_externals.input_init + 0x29, 225); // 226 => 225
        patch_code_byte(ff8_externals.input_init + 0x3C, 224); // 225 => 224
        patch_code_byte(ff8_externals.input_init + 0x53, 226); // 224 => 226
        patch_code_byte(ff8_externals.input_init + 0xA7, 232); // 230 => 232
        patch_code_byte(ff8_externals.input_init + 0xBA, 233); // 231 => 233
        patch_code_byte(ff8_externals.input_init + 0xD1, 230); // 232 => 230
        patch_code_byte(ff8_externals.input_init + 0xE4, 231); // 233 => 231

        // When the player reset the controls in the game menu
        patch_code_byte(ff8_externals.ff8input_cfg_reset + 0xD8, 225);  // 226 => 225
        patch_code_byte(ff8_externals.ff8input_cfg_reset + 0xEB, 224);  // 225 => 224
        patch_code_byte(ff8_externals.ff8input_cfg_reset + 0x102, 226); // 224 => 226
        patch_code_byte(ff8_externals.ff8input_cfg_reset + 0x156, 232); // 230 => 232
        patch_code_byte(ff8_externals.ff8input_cfg_reset + 0x169, 233); // 231 => 233
        patch_code_byte(ff8_externals.ff8input_cfg_reset + 0x180, 230); // 232 => 230
        patch_code_byte(ff8_externals.ff8input_cfg_reset + 0x193, 231); // 233 => 231
    }

    // #####################
    // Analog 360 patch
    // #####################
    // Field
    replace_call(ff8_externals.sub_4789A0 + (JP_VERSION ? 0x320 : 0x336), ff8_get_analog_value); // Test if available
    replace_call(ff8_externals.sub_4789A0 + (JP_VERSION ? 0x331 : 0x347), ff8_get_analog_value); // lX
    replace_call(ff8_externals.sub_4789A0 + (JP_VERSION ? 0x345 : 0x35B), ff8_get_analog_value); // lY
    // Worldmap
    replace_call(ff8_externals.worldmap_input_update_sub_559240 + (FF8_US_VERSION ? 0xC2 : 0xBF), ff8_get_analog_value_wm); // lX
    replace_call(ff8_externals.worldmap_input_update_sub_559240 + (FF8_US_VERSION ? 0xD2 : 0xCF), ff8_get_analog_value);    // lY
    replace_call(ff8_externals.worldmap_input_update_sub_559240 + (FF8_US_VERSION ? 0xE2 : 0xDF), ff8_get_analog_value);    // rX
    replace_call(ff8_externals.worldmap_input_update_sub_559240 + (FF8_US_VERSION ? 0xF2 : 0xEF), ff8_get_analog_value);    // rY

    // Do not alter worldmap texture UVs (Maki's patch) http://forums.qhimm.com/index.php?topic=16327.0
    if (FF8_US_VERSION)
    {
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x180, 0); // +-2 replaced by 0
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x18A, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x198, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1A2, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1B2, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1BC, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1CC, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1D6, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1E6, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1F0, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1F8, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x202, 0);
    }
    else
    {
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x19F, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1AA, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1BB, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1C6, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1D9, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1E4, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x1F7, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x202, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x215, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x220, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x229, 0);
        patch_code_byte(ff8_externals.worldmap_alter_uv_sub_553B40 + 0x234, 0);
    }

    // #####################
    // battle toggle
    // #####################
    replace_call_function(ff8_externals.sub_4789A0 + (JP_VERSION ? 0x674 : 0x68B), ff8_toggle_battle_field);
    replace_call_function(ff8_externals.battle_trigger_worldmap, ff8_toggle_battle_worldmap);
    replace_call(ff8_externals.main_loop + (JP_VERSION ? 0x68E : 0x69D), ff8_menu_battle_sound);

    // Allow squaresoft logo skip by pressing a button
    patch_code_byte(ff8_externals.load_credits_image + 0x5FD, 0); // if (intro_step >= 0) ...
    // Add FFNx Logo
    replace_call(ff8_externals.credits_main_loop + 0x6D, ff8_credits_main_loop_gfx_begin_scene);
    // Fix credits intro synchronization with the music
    replace_call(ff8_externals.load_credits_image + 0x164, credits_controller_music_play);
    replace_call(ff8_externals.load_credits_image + 0x305, credits_controller_input_call);

    if (!steam_edition && !ff8_remastered_edition)
    {
        // Look again with the DataDrive specified in the register
        replace_call(ff8_externals.get_disk_number + 0x6E, ff8_retry_configured_drive);
        replace_call(ff8_externals.cdcheck_sub_52F9E0 + 0x15E, ff8_retry_configured_drive);
    }

    // Force SFX IDs for Quezacotl
    patch_code_dword(int(ff8_externals.vibrate_data_summon_quezacotl) - 16, 240030); // 240030 - 240000 + 370 = ID 400
    patch_code_dword(int(ff8_externals.vibrate_data_summon_quezacotl) - 12, 240033); // 240033 - 240000 + 370 = ID 403
    patch_code_dword(int(ff8_externals.vibrate_data_summon_quezacotl) - 8, 240036);  // 240036 - 240000 + 370 = ID 406
    patch_code_dword(int(ff8_externals.vibrate_data_summon_quezacotl) - 4, 240039);  // 240039 - 240000 + 370 = ID 409

    if (!FF8_US_VERSION && !JP_VERSION)
    {
        // Fix "New Game" and "Load Game" texts converted to "Doomtrain" and "Alexander" when starting a new game
        replace_call(ff8_externals.main_menu_render_sub_4E5550 + 0x203, ff8_get_text_cached_new_game);
        replace_call(ff8_externals.main_menu_render_sub_4E5550 + 0x222, ff8_get_text_cached_load_game);
    }

    // All possible message and ask windows
    ff8_opcode_old_battle = (int (*)(int))ff8_externals.opcode_battle;
    patch_code_dword((uint32_t)&common_externals.execute_opcode_table[0x69], (DWORD)&ff8_opcode_battle);

    // ###############################
    //  FF8 remastered support
    // ###############################
    //  draw magic from draw points increase counter in savemap
    replace_call(ff8_externals.opcode_drawpoint + 0x6B7, (void *)ff8_opcode_drawpoint_sub_4A0850);
    replace_call(ff8_externals.sub_54E9B0 + (FF8_US_VERSION ? 0x845 : (FF8_SP_VERSION ? 0x89A : 0x85F)), (void *)ff8_set_drawpoint_state_52D190);

    // draw magic via stock in battle increase counter in savemap
    replace_call(ff8_externals.battle_sub_48D200 + (FF8_US_VERSION ? 0x354 : (JP_VERSION ? 0x36F : 0x355)), (void *)ff8_battle_get_magic_draw_amount_48FD20);

    // ###############################
    //  steam achievement unlock calls
    // ###############################
    if (enable_steam_achievements)
    {
        // triple triad
        patch_code_dword((uint32_t)&ff8_externals.cardgame_funcs[4], (uint32_t)&ff8_cardgame_postgame_func_534BC0);
        replace_call(ff8_externals.sub_534640 + 0x8D, (void *)ff8_cardgame_enter_hook_sub_460B60);
        replace_call(ff8_externals.sub_534640 + 0x51, (void *)ff8_cardgame_exit_hook_sub_4972A0);
        replace_function(ff8_externals.cardgame_add_card_to_squall_534840, (void *)ff8_cardgame_add_card_to_squall);
        replace_function(ff8_externals.cardgame_update_card_with_location_5347F0, (void *)ff8_cardgame_update_card_with_location);
        patch_code_dword(ff8_externals.cargame_func_535C90 + 0x19, (uint32_t)&ff8_cardgame_sub_535D00);

        // cc master
        patch_code_dword((uint32_t)&common_externals.execute_opcode_table[0x13A], (uint32_t)&ff8_field_opcode_CARDGAME);

        // guardian forces
        replace_function(ff8_externals.enable_gf_sub_47E480, (void *)ff8_enable_gf_sub_47E480);

        // seed rank A (also max GIL)
        replace_call(ff8_externals.menu_23_controller_sub_4D4D30 + (JP_VERSION ? 0x929 : 0x928), (void *)ff8_update_seed_exp_4C30E0);
        patch_code_dword((uint32_t)&common_externals.execute_opcode_table[0x0D], (uint32_t)&ff8_field_opcode_POPM_W);
        patch_code_dword((uint32_t)&common_externals.execute_opcode_table[0x153], (uint32_t)&ff8_field_opcode_ADDSEEDLEVEL);
        replace_call(common_externals.update_field_entities + 0x120, (void *)ff8_field_update_seed_level);
        replace_call(ff8_externals.worldmap_update_steps_sub_6519D0 + 0x152, (void *)ff8_worldmap_update_seed_level);

        // handyman: upgrade weapon
        replace_call(ff8_externals.menu_junkshop_sub_4EA890 + (JP_VERSION ? 0x5F0 : 0x5C1), (void *)ff8_menu_junkshop_get_char_id_hook_4ABC40);
        replace_call(ff8_externals.menu_junkshop_sub_4EA890 + (JP_VERSION ? 0x63A : 0x60B), (void *)ff8_menu_junkshop_hook_4EA770);

        // max HP
        replace_call(ff8_externals.compute_char_stats_sub_495960 + 0x68, (void *)ff8_hook_sub_4954B0);
        replace_call(ff8_externals.compute_char_stats_sub_495960 + 0x94, (void *)ff8_compute_char_max_hp_496310);

        // max GIL
        replace_call((uint32_t)ff8_externals.menu_callbacks[11].func + 0x1F0, (void *)ff8_menu_shop_sub_4EBE40);
        patch_code_dword((uint32_t)ff8_externals.menu_callbacks[11].func + 0x39, (uint32_t)ff8_menu_shop_sub_4EBE40);
        patch_code_dword((uint32_t)&common_externals.execute_opcode_table[0x151], (uint32_t)&ff8_field_opcode_ADDGIL);

        // max LEVEL
        replace_call(ff8_externals.battle_menu_sub_4A3EE0 + 0x581, (void *)ff8_battle_menu_add_exp_and_bonus_496CB0);

        // kills
        replace_call(ff8_externals.battle_sub_494410 + 0x525, (void *)ff8_battle_after_enemy_kill_sub_494AF0);

        // timber maniacs
        patch_code_dword((uint32_t)&common_externals.execute_opcode_table[0x0B], (uint32_t)&ff8_field_opcode_POPM_B);

        // quistis blue magics
        replace_call((uint32_t)ff8_externals.menu_callbacks[2].func + 0x152, (void *)ff8_menu_use_item_sub_4F81F0);
        patch_code_dword((uint32_t)ff8_externals.menu_callbacks[2].func + 0x8, (uint32_t)ff8_menu_use_item_sub_4F81F0);

        // dog trainer rinoa
        replace_call(ff8_externals.field_update_rinoa_limit_breaks_52B320 + 0x5D, (void *)ff8_play_sfx_at_unlock_rinoa_limit_break);
        replace_call(ff8_externals.worldmap_update_steps_sub_6519D0 + 0x225, (void *)ff8_play_sfx_at_unlock_rinoa_limit_break);

        // omega destroyed
        replace_call(ff8_externals.battle_ai_opcode_sub_487DF0 + (FF8_US_VERSION ? 0x216C : (JP_VERSION ? 0x2148 : (FF8_SP_VERSION ? 0x21A0 : 0x2176))), (void *)ff8_obtain_proof_of_omega);

        // pupu side quest
        replace_call(ff8_externals.battle_check_won_sub_486500 + 0x66, (void *)ff8_battle_after_set_result_to_won_sub_494D40);

        // chocobo world
        replace_call(ff8_externals.menu_chocobo_world_controller + (JP_VERSION ? 0x17FE : 0x1814), (void *)ff8_menu_choco_add_item_to_player_47ED00);
        replace_call(ff8_externals.menu_chocobo_world_controller + (JP_VERSION ? 0x13BA : 0x13D0), (void *)ff8_menu_chocobo_sub_4FF8F0);
        // chocobo achievement is implemented in aask opcode (voice section)

        // magazine addict
        replace_function((uint32_t)ff8_externals.add_item_to_player_sub_47ED00, (void *)ff8_add_item_to_player_wrapper);
        replace_call(ff8_externals.menu_shop_sub_4EBE40 + 0x11A7, (void *)ff8_menu_shop_update_gil_and_items);

        // obel lake quest
        replace_call(ff8_externals.worldmap_with_fog_sub_53FAC0 + (FF8_US_VERSION ? 0x3C2 : 0x3C4), (void *)ff8_world_sub_54D7E0);
    }

    // #####################
    // widescreen / uncrop
    // #####################
    if (widescreen_enabled)
        ff8_widescreen_hook_init();

    // #####################
    // 3D model extended memory
    // #####################
    extended_memory = (uint8_t *)driver_malloc(0x2000000); // 32 MB

    if (extended_memory)
    {
        uint32_t memory_offsets = get_absolute_value(ff8_externals.sub_47CCB0, 0xBB) - 4; // sub_47CCB0 reads the table's second entry
        uint32_t battle_model_memory_offset = ff8_remastered_edition ? 0x800000 : 0x80000;
        uint32_t battle_character_memory_offset = ff8_remastered_edition ? 0xC00000 : 0x100000;
        patch_code_dword(memory_offsets + 0xC, uint32_t(extended_memory) + 0x1000000);
        patch_code_dword(memory_offsets + 0x18, uint32_t(extended_memory) + battle_model_memory_offset);
        patch_code_dword(memory_offsets + 0x1C, uint32_t(extended_memory) + battle_model_memory_offset);
        patch_code_dword(memory_offsets + 0x20, uint32_t(extended_memory) + battle_character_memory_offset);
        patch_code_dword(memory_offsets + 0x24, uint32_t(extended_memory) + battle_character_memory_offset);
        patch_code_dword(memory_offsets + 0x2C, uint32_t(extended_memory) + 0x180000);
        patch_code_dword(memory_offsets + 0x30, uint32_t(extended_memory) + 0x180000);
        patch_code_dword(memory_offsets + 0x34, uint32_t(extended_memory) + 0x180000);

        if (ff8_remastered_edition)
        {
            patch_code_byte(ff8_externals.battle_character_dat_loader + 0xA2, 0x11);
            patch_code_byte(ff8_externals.battle_character_dat_loader_alt + 0x138, 0x11);
            patch_code_dword(ff8_externals.sub_50B2A0 + 0x1E4, 0x20000);
            patch_code_dword(ff8_externals.sub_50B2A0 + 0x1EA, 0x40000);
            patch_code_byte(ff8_externals.sub_50B2A0 + 0x1F5, 0x11);
            patch_code_dword(ff8_externals.sub_50B2A0 + 0x26B, 0x20000);
            patch_code_byte(ff8_externals.sub_50B2A0 + 0x278, 0x11);
            patch_code_dword(ff8_externals.sub_50B2A0 + 0x27C, 0x40000);
        }

        // Extend field data size
        patch_code_dword(ff8_externals.read_field_data + (JP_VERSION ? 0xF64 : 0xED1), uint32_t(extended_memory) + 0x17F0000);
        patch_code_dword(ff8_externals.read_field_data + (JP_VERSION ? 0xF6B : 0xED8), uint32_t(extended_memory) + 0x1800000);

        // Relocate effect buffer
        patch_code_dword(ff8_externals.sub_571870 + 0x3, FF8_BATTLE_EFFECT_BUFFER_SIZE / 4);                                                      // Patch size
        patch_code_dword(ff8_externals.sub_571870 + 0xA, uint32_t(extended_memory) + FF8_BATTLE_EFFECT_BUFFER_OFFSET);                            // Patch offset
        patch_code_dword(ff8_externals.get_battle_effect_buffer_sub_571B50 + 0x1, uint32_t(extended_memory) + FF8_BATTLE_EFFECT_BUFFER_OFFSET);   // Patch offset
        patch_code_dword(ff8_externals.get_battle_effect_buffer_size_sub_571B60 + 0x1, FF8_BATTLE_EFFECT_BUFFER_SIZE);                            // Patch size
        patch_code_dword(ff8_externals.init_battle_effect_buffer_sub_571B80 + 0x5, FF8_BATTLE_EFFECT_BUFFER_SIZE);                                // Patch size
        patch_code_dword(ff8_externals.init_battle_effect_buffer_sub_571B80 + 0x13, uint32_t(extended_memory) + FF8_BATTLE_EFFECT_BUFFER_OFFSET); // Patch offset

        // Fault on the instruction that runs past the effect buffer instead of silently
        // corrupting unrelated state and crashing much later somewhere else.
        if (more_debug)
        {
            // extended_memory is not page aligned, so round up to avoid protecting arena bytes.
            uint8_t *guard = (uint8_t *)((uintptr_t(extended_memory) + FF8_BATTLE_EFFECT_BUFFER_OFFSET + FF8_BATTLE_EFFECT_BUFFER_SIZE + 0xFFF) & ~uintptr_t(0xFFF));
            DWORD previous_protect = 0;

            if (VirtualProtect(guard, 0x1000, PAGE_NOACCESS, &previous_protect))
                ffnx_info("Battle effect buffer guard page armed at 0x%p\n", guard);
            else
                ffnx_warning("Battle effect buffer guard page could not be armed (error %u)\n", GetLastError());
        }

        if (ff8_remastered_edition)
            patch_ff8_remastered_battle_effect_layout();

        patch_ff8_battle_link_task_diagnostic();
    }
    else
    {
        ffnx_error("%s: cannot allocate extended_memory\n", __func__);
    }

    // #####################
    // field 3D model holes fix
    // #####################
    replace_call(ff8_externals.sub_530C30 + 0x46A, ff8_field_3d_models_push_rects);
    replace_call(uint32_t(ff8_externals.field_push_mch_vertices_rect_sub_533A90) + 0x4D, ff8_field_calc_triangle_condition);

    // #####################
    // World map
    // #####################
    ff8_world_init();

    // #####################
    // Menu: sound volumes, magazine and tutorial pictures
    // #####################
    ff8_menu_init();

    // #####################
    // Esc menu
    // #####################
    ff8_esc_menu_init();

    // #####################
    // kernel.bin extensions: magic, abilities, items, battle commands
    // #####################
    ff8_kernel_init();

    // #####################
    // Battle: monsters, AI, effect cameras and anim sets, menus, effects
    // #####################
    ff8_battle_init();

    // #####################
    // Field: models in sync with movies, models drawn without rounding
    // #####################
    ff8_field_init();

    // #####################
    // Game sounds
    // #####################
    ff8_sound_init();
}

struct ff8_gfx_driver *ff8_load_driver(void *_game_object)
{
    struct ff8_gfx_driver *ret = (ff8_gfx_driver *)external_calloc(1, sizeof(*ret));

    ret->init = common_init;
    ret->cleanup = common_cleanup;
    ret->lock = common_lock;
    ret->unlock = common_unlock;
    ret->flip = common_flip;
    ret->clear = ff8_clear;
    ret->clear_all = common_clear_all;
    ret->setviewport = common_setviewport;
    ret->setbg = common_setbg;
    ret->prepare_polygon_set = common_prepare_polygon_set;
    ret->load_group = common_externals.generic_load_group;
    ret->setmatrix = common_setmatrix;
    ret->unload_texture = common_unload_texture;
    ret->load_texture = common_load_texture;
    ret->field_54 = ff8gl_field_54;
    ret->field_58 = ff8gl_field_58;
    ret->field_5C = ff8gl_field_5C;
    ret->field_60 = ff8gl_field_60;
    ret->palette_changed = common_palette_changed;
    ret->write_palette = common_write_palette;
    ret->blendmode = common_blendmode;
    ret->light_polygon_set = common_light_polygon_set;
    ret->field_64 = common_field_64;
    ret->setrenderstate = common_setrenderstate;
    ret->_setrenderstate = common_setrenderstate;
    ret->__setrenderstate = common_setrenderstate;
    ret->field__84 = ff8gl_field_84;
    ret->field_88 = ff8gl_field_88;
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
