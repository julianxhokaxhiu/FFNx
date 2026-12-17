/****************************************************************************/
//    Copyright (C) 2009 Aali132                                            //
//    Copyright (C) 2018 quantumpencil                                      //
//    Copyright (C) 2018 Maxime Bacoux                                      //
//    Copyright (C) 2020 myst6re                                            //
//    Copyright (C) 2020 Chris Rizzitello                                   //
//    Copyright (C) 2020 John Pritchard                                     //
//    Copyright (C) 2026 Julian Xhokaxhiu                                   //
//    Copyright (C) 2023 Tang-Tang Zhou                                     //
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

#include "../ff7.h"
#include "../log.h"
#include "../achievement.h"
#include "../gamehacks.h"
#include "../patch.h"

#include <bit>
#include <cstring>

static void ff7_menu_draw_gauge_bar(int x, int y, int width, int height, uint32_t color, float depth, bool use_viewport)
{
    if (!ff7_externals.g_get_do_render_menu_6CDBF2())
        return;

    if (use_viewport)
    {
        x = std::bit_cast<int>(static_cast<uint32_t>(x) + *ff7_externals.menu_viewport_x_DC105C);
        y = std::bit_cast<int>(static_cast<uint32_t>(y) + *ff7_externals.menu_viewport_y_DC1060);
    }

    auto *gauge = *ff7_externals.menu_unknown2_graphics_object_DC0FF8;
    if (!common_externals.draw_graphics_object(2, reinterpret_cast<graphics_object *>(gauge)))
        return;

    const float left = static_cast<float>(x);
    const float right = static_cast<float>(static_cast<double>(x) + width);
    const float top = static_cast<float>(y);
    const float middle = static_cast<float>(static_cast<double>(y) + height / 2);
    const float bottom = static_cast<float>(static_cast<double>(y) + height);
    const bgra_byte fill = {
        static_cast<byte>(color),
        static_cast<byte>(color >> 8),
        static_cast<byte>(color >> 16),
        static_cast<byte>(color >> 24),
    };
    const bgra_byte grey = {0x80, 0x80, 0x80, 0x90};
    const bgra_byte black = {0x00, 0x00, 0x00, 0x90};
    const auto set_vertex = [depth](graphics_vertex &vertex, float vx, float vy, bgra_byte vertex_color) {
        vertex.position = {vx, vy, depth, 1.0f};
        vertex.color = vertex_color;
        // This float-typed field stores the native packed specular bits.
        vertex.alpha_mask = std::bit_cast<float>(0xFF000000u);
    };

    set_vertex(gauge->vertex_transform[0], left, middle, fill);
    set_vertex(gauge->vertex_transform[1], left, bottom, black);
    set_vertex(gauge->vertex_transform[2], right, middle, fill);
    set_vertex(gauge->vertex_transform[3], right, bottom, black);
    gauge->vertex_transform = reinterpret_cast<graphics_vertex *>(reinterpret_cast<byte *>(gauge->vertex_transform) + gauge->vertex_offset);
    set_vertex(gauge->vertex_transform[0], left, top, fill);
    set_vertex(gauge->vertex_transform[1], left, middle, grey);
    set_vertex(gauge->vertex_transform[2], right, top, fill);
    set_vertex(gauge->vertex_transform[3], right, middle, grey);
}

static void ff7_menu_draw_gauge_bar_2x(int x, int y, int width, int height, uint32_t color, float depth)
{
    ff7_menu_draw_gauge_bar(x, y, width, height, color, depth, false);
}

static void ff7_menu_draw_gauge_bar_1x(int x, int y, int width, int height, uint32_t color, float depth)
{
    ff7_menu_draw_gauge_bar(x, y, width, height, color, depth, true);
}

static void ff7_main_menu_draw_gauge_bar_2x(int x, int y, int width, int height, uint32_t color, float depth)
{
    ff7_menu_draw_gauge_bar_2x(x, std::bit_cast<int>(static_cast<uint32_t>(y) + 2u), width, height, color, depth);
}

static void ff7_main_menu_draw_gauge_bar_1x(int x, int y, int width, int height, uint32_t color, float depth)
{
    ff7_menu_draw_gauge_bar_1x(x, std::bit_cast<int>(static_cast<uint32_t>(y) + 1u), width, height, color, depth);
}

void ff7_init_menu_gauge_hooks()
{
    const uint32_t routines[] = {ff7_externals.menu_draw_gauge_bar_2x, ff7_externals.menu_draw_gauge_bar_1x};
    const uint8_t prologue[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x30};
    const struct
    {
        uint32_t address;
        uint32_t routine;
    } main_menu_calls[] = {
        {ff7_externals.timer_menu_sub + 0x921, routines[0]},
        {ff7_externals.timer_menu_sub + 0xA12, routines[0]},
        {ff7_externals.timer_menu_sub + 0xF5E, routines[1]},
        {ff7_externals.timer_menu_sub + 0x104F, routines[1]},
    };

    for (const uint32_t routine : routines)
    {
        if (std::memcmp(reinterpret_cast<const void *>(routine), prologue, sizeof(prologue)) != 0)
        {
            ffnx_error("%s: Unexpected gauge routine at 0x%X; gauge hooks not installed.\n", __func__, routine);
            return;
        }
    }

    for (const auto &call : main_menu_calls)
    {
        if (*reinterpret_cast<const uint8_t *>(call.address) != 0xE8 || get_relative_call(call.address, 0) != call.routine)
        {
            ffnx_error("%s: Unexpected main-menu gauge call at 0x%X; gauge hooks not installed.\n", __func__, call.address);
            return;
        }
    }

    replace_function(ff7_externals.menu_draw_gauge_bar_2x, ff7_menu_draw_gauge_bar_2x);
    replace_function(ff7_externals.menu_draw_gauge_bar_1x, ff7_menu_draw_gauge_bar_1x);
    // PSX fills start one pixel inside the frame; only the PC main-menu callers omit this inset.
    replace_call(main_menu_calls[0].address, ff7_main_menu_draw_gauge_bar_2x);
    replace_call(main_menu_calls[1].address, ff7_main_menu_draw_gauge_bar_2x);
    replace_call(main_menu_calls[2].address, ff7_main_menu_draw_gauge_bar_1x);
    replace_call(main_menu_calls[3].address, ff7_main_menu_draw_gauge_bar_1x);
}

void ff7_menu_battle_end_sub_6C9543()
{
    ((void (*)())ff7_externals.menu_battle_end_sub_6C9543)();

    if (*ff7_externals.menu_battle_end_mode == 0)
    {
        if (trace_all || trace_achievement)
            ffnx_trace("%s - trying to unlock achievement for battle won and weapons\n", __func__);
        g_FF7SteamAchievements->unlockBattleWonAchievement(*ff7_externals.battle_formation_id);
    }

    if (*ff7_externals.menu_battle_end_mode == 1)
    {
        if (trace_all || trace_achievement)
            ffnx_trace("%s - trying to unlock achievement for first limit, cait sith, character level, and master materia\n", __func__);

        g_FF7SteamAchievements->unlockCaitSithLastLimitBreakAchievement(ff7_externals.savemap->chars);
        g_FF7SteamAchievements->unlockCharacterLevelAchievement(ff7_externals.savemap->chars);
        g_FF7SteamAchievements->unlockMasterMateriaAchievement(ff7_externals.savemap->chars);
    }
    if (*ff7_externals.menu_battle_end_mode == 3)
    {
        if (trace_all || trace_achievement)
            ffnx_trace("%s - trying to unlock achievement for gil\n", __func__);
        g_FF7SteamAchievements->unlockGilAchievement(ff7_externals.savemap->gil);
    }
}

int ff7_get_materia_gil(uint32_t materia)
{
    int materiaGil = ((int (*)(uint32_t))ff7_externals.get_materia_gil)(materia);

    if (trace_all || trace_achievement)
        ffnx_trace("%s - trying to unlock achievement for gil\n", __func__);

    g_FF7SteamAchievements->unlockGilAchievement(ff7_externals.savemap->gil + materiaGil);
    return materiaGil;
}

// called when selling an item
void ff7_opcode_increase_gil_call(int gilObtained)
{
    if (ff7_externals.savemap->gil + gilObtained < ff7_externals.savemap->gil)
        ff7_externals.savemap->gil = -1;
    else
        ff7_externals.savemap->gil = ff7_externals.savemap->gil + gilObtained;

    if (trace_all || trace_achievement)
        ffnx_trace("%s - trying to unlock achievement for gil\n", __func__);

    g_FF7SteamAchievements->unlockGilAchievement(ff7_externals.savemap->gil);
};

byte ff7_menu_sub_6CBCF3(uint32_t materia_id)
{
    byte returnValue = ((byte (*)(uint32_t))ff7_externals.menu_sub_6CBCF3)(materia_id);

    if (trace_all || trace_achievement)
        ffnx_trace("%s - trying to unlock achievement for getting materia\n", __func__);

    g_FF7SteamAchievements->unlockGotMateriaAchievement(materia_id);

    return returnValue;
}

void ff7_menu_sub_6CC17F(uint32_t materia)
{
    ((void (*)(uint32_t))ff7_externals.menu_sub_6CC17F)(materia);

    if (trace_all || trace_achievement)
        ffnx_trace("%s - trying to unlock achievement for getting materia\n", __func__);

    g_FF7SteamAchievements->unlockGotMateriaAchievement(materia & 0xFF);
}

uint32_t ff7_menu_decrease_item_quantity(uint32_t item_used)
{
    uint32_t item_id;
    uint32_t prevIndex;
    uint32_t item_quantity;
    WORD local_c;
    int index = 0;

    WORD *party_item_slots = ff7_externals.savemap->items;
    item_id = item_used & 0x1FF;
    item_quantity = (item_used & 0xFFFF) >> 9;
    prevIndex = item_id;

    while (!(((WORD)party_item_slots[index] != -1) && (prevIndex = (WORD)party_item_slots[index] & 0x1ff, item_id == prevIndex)))
    {
        if (index >= 320)
            return prevIndex & 0xFFFF0000 | 0xFFFF;

        prevIndex = index;
        index = index + 1;
    }
    if (item_quantity < (party_item_slots[index] >> 9))
    {
        local_c = (WORD)(item_used | (item_quantity << 9));
        item_id = ((party_item_slots[index] >> 9) - item_quantity) * 512 | item_id;
        party_item_slots[index] = (WORD)item_id;
    }
    else
    {
        local_c = party_item_slots[index];
        item_id = 0;
        party_item_slots[index] = 0xFFFF;
    }
    g_FF7SteamAchievements->unlockLastLimitBreakAchievement(item_used & 0x1FF);
    return item_id & 0xFFFF0000 | (uint32_t)local_c;
}

void dispatchAttackCommand()
{
    char *character = (char *)ff7_externals.menu_objects + 0x2CBC;                  // Character attacking
    char *attack = (char *)ff7_externals.gamepad_status + 0xCA8 + (*character * 6); // Their equipped attack
    *ff7_externals.issued_command_id = *attack;
    *ff7_externals.issued_action_target_type = 0;
    *ff7_externals.issued_action_target_index = 4;
    ((void (*)())ff7_externals.dispatch_chosen_battle_action)();
}

void ff7_battle_menu_sub_6DB0EE()
{
    ((void (*)())ff7_externals.battle_sub_6DB0EE)();
    if (gamehacks.isAutoAttack() && (*ff7_externals.battle_menu_state >= 0 && *ff7_externals.battle_menu_state < 19))
    {
        dispatchAttackCommand();
    }
}

void ff7_set_battle_menu_state_data_at_full_atb(short param_1, short param_2, short menu_state)
{
    if (gamehacks.isAutoAttack())
    {
        dispatchAttackCommand();
    }
    else
    {
        ((void (*)(short, short, short))ff7_externals.set_battle_menu_state_data)(param_1, param_2, menu_state);
    }
}