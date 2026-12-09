/****************************************************************************/
//    Copyright (C) 2026 Julian Xhokaxhiu                                   //
//    Copyright (C) 2026 HobbitDur                                          //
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

#include "kernel_enemy_attack.h"
#include "kernel.h"

#include "../ff8.h"
#include "../patch.h"
#include "../globals.h"
#include "../common.h"
#include "../log.h"

#include <stddef.h>
#include <stdint.h>

// AddMoreEnemyAttack - lets kernel.bin hold more than the vanilla 384 enemy attacks.
// The native image keeps the first 384; FFNx keeps the full table and repoints the
// instructions that read it. Ability lists store the id on 16 bits, so nothing else
// changes. Battle_BuildMonsterAbilityPresentation also reads the table, but is never called.

#define VANILLA_ENEMY_ATTACK_COUNT 384
#define MAX_ENEMY_ATTACK_COUNT 0x8000
#define ENEMY_ATTACK_READ_COUNT 17
#define KERNEL_ENEMY_ATTACK_SECTION 3
#define FIELD(name) uint8_t(offsetof(ff8_kernel_enemy_attack, name))

struct enemy_attack_read
{
    uint32_t operand; // 32-bit table address in the instruction
    uint8_t field;    // record field it points at
};

static enemy_attack_read enemy_attack_reads[ENEMY_ATTACK_READ_COUNT];
static ff8_kernel_enemy_attack *enemy_attack_table = nullptr;
static int enemy_attack_capacity = 0;

// Once repointed, the reads keep the table address: it is allocated and patched once.
static bool ff8_kernel_enemy_attack_arm(int entries)
{
    uint32_t k_enemy_attacks = uint32_t(ff8_externals.kernel->enemy_attacks);

    for (const auto &read : enemy_attack_reads)
    {
        if (*(uint32_t *)read.operand != k_enemy_attacks + read.field)
        {
            ffnx_error("AddMoreEnemyAttack: enemy attack read at 0x%X does not point at the enemy attack table, extension disabled.\n", read.operand);
            return false;
        }
    }

    enemy_attack_capacity = entries;
    enemy_attack_table = (ff8_kernel_enemy_attack *)driver_calloc(enemy_attack_capacity, sizeof(ff8_kernel_enemy_attack));

    for (const auto &read : enemy_attack_reads)
        patch_code_dword(read.operand, uint32_t(enemy_attack_table) + read.field);

    return true;
}

bool ff8_kernel_enemy_attack_section_may_grow(int section)
{
    return section == KERNEL_ENEMY_ATTACK_SECTION;
}

bool ff8_kernel_enemy_attack_read(const ff8_kernel_file &file)
{
    auto attacks = file.section<ff8_kernel_section::enemy_attacks>();
    int entries = int(attacks.size());

    if (entries < VANILLA_ENEMY_ATTACK_COUNT || entries > MAX_ENEMY_ATTACK_COUNT)
    {
        ffnx_error("AddMoreEnemyAttack: kernel.bin has %d enemy attacks (expected %d to %d), extension disabled.\n", entries, VANILLA_ENEMY_ATTACK_COUNT, MAX_ENEMY_ATTACK_COUNT);
        return false;
    }

    if (enemy_attack_table == nullptr)
    {
        if (entries == VANILLA_ENEMY_ATTACK_COUNT || !enemy_attack_reads[0].operand || !ff8_kernel_enemy_attack_arm(entries))
            return false;
    }
    else if (entries > enemy_attack_capacity)
    {
        ffnx_error("AddMoreEnemyAttack: kernel.bin now has %d enemy attacks, only the first %d are used.\n", entries, enemy_attack_capacity);
        entries = enemy_attack_capacity;
    }

    memcpy_code(uint32_t(enemy_attack_table), attacks.data(), entries * sizeof(ff8_kernel_enemy_attack));
    memset_code(uint32_t(enemy_attack_table + entries), 0, (enemy_attack_capacity - entries) * sizeof(ff8_kernel_enemy_attack));

    if (trace_all)
        ffnx_trace("AddMoreEnemyAttack: %d enemy attacks.\n", entries);

    return entries > VANILLA_ENEMY_ATTACK_COUNT;
}

void ff8_kernel_enemy_attack_init()
{
    // Offsets that differ per build: the getEnemyAttackName call in computeCommandAction,
    // the attack flags read in MonsterAI and the second group of reads in Battle_applyDamage.
    uint32_t name_call, monster_ai_read, damage_read;
    switch (version)
    {
    case VERSION_FF8_12_FR:
    case VERSION_FF8_12_FR_NV:
        name_call = 0xE32;
        monster_ai_read = 0x21A7;
        damage_read = 0xF94;
        break;
    case VERSION_FF8_12_DE:
    case VERSION_FF8_12_DE_NV:
        name_call = 0xE39;
        monster_ai_read = 0x21A2;
        damage_read = 0xFCB;
        break;
    case VERSION_FF8_12_SP:
    case VERSION_FF8_12_SP_NV:
        name_call = 0xE5C;
        monster_ai_read = 0x21D1;
        damage_read = 0xF9E;
        break;
    case VERSION_FF8_12_IT:
    case VERSION_FF8_12_IT_NV:
        name_call = 0xE86;
        monster_ai_read = 0x21BD;
        damage_read = 0xFB4;
        break;
    case VERSION_FF8_12_JP:
    case VERSION_FF8_12_JP_NV:
        name_call = 0xE1B;
        monster_ai_read = 0x2179;
        damage_read = 0xF93;
        break;
    default: // US (incl. Eidos)
        name_call = 0xE57;
        monster_ai_read = 0x219D;
        damage_read = 0x102F;
        break;
    }

    uint32_t command_action = ff8_externals.battle_sub_48D200;
    uint32_t apply_damage = ff8_externals.battle_sub_48FE20;
    uint32_t monster_ai = ff8_externals.battle_ai_opcode_sub_487DF0;
    uint32_t name_getter = get_relative_call(command_action, name_call);                                 // getEnemyAttackName
    uint32_t cover_target = get_relative_call(get_relative_call(ff8_externals.sub_485610, 0x339), 0xB1); // computeCoverTargetSelection

    const enemy_attack_read reads[ENEMY_ATTACK_READ_COUNT] = {
        {name_getter + 0x11, FIELD(offset_attack_name)},                     // getEnemyAttackName
        {command_action + name_call - 0x8, FIELD(hit_count_and_name_flag)},  // computeCommandAction
        {command_action + name_call + 0x10, FIELD(hit_count_and_name_flag)}, // computeCommandAction
        {command_action + name_call + 0x17, FIELD(attack_animation_id)},     // computeCommandAction
        {command_action + name_call + 0x2A, FIELD(camera_change)},           // computeCommandAction
        {monster_ai + monster_ai_read, FIELD(attack_flags)},                 // MonsterAI
        {cover_target + 0x4D, FIELD(attack_flags)},                          // computeCoverTargetSelection
        {apply_damage + 0x48D, FIELD(attack_element)},                       // Battle_applyDamage
        {apply_damage + 0x498, FIELD(status_attack_accuracy)},               // Battle_applyDamage
        {apply_damage + 0x4A4, FIELD(status1)},                              // Battle_applyDamage
        {apply_damage + 0x4B0, FIELD(status2)},                              // Battle_applyDamage
        {apply_damage + 0x4BB, FIELD(hit_rate)},                             // Battle_applyDamage
        {apply_damage + 0x4C6, FIELD(attack_crit_bonus)},                    // Battle_applyDamage
        {apply_damage + damage_read, FIELD(attack_flags)},                   // Battle_applyDamage
        {apply_damage + damage_read + 0x1B, FIELD(target_hit_animation)},    // Battle_applyDamage
        {apply_damage + damage_read + 0x29, FIELD(attack_power)},            // Battle_applyDamage
        {apply_damage + damage_read + 0x31, FIELD(attack_type)},             // Battle_applyDamage
    };
    memcpy_code(uint32_t(enemy_attack_reads), reads, sizeof(reads));
}
