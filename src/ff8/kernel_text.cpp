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

#include "kernel_text.h"

#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "../cfg.h"
#include "../log.h"
#include "kernel.h"
#include "text_layer.h"

// Data sections whose records start with offsets in a text section: the name, then the description
struct kernel_texts
{
    ff8_kernel_section data;
    ff8_kernel_section text;
    uint32_t fields;
};

static constexpr kernel_texts sections[] = {
    {ff8_kernel_section::battle_commands, ff8_kernel_section::battle_command_text, 2},
    {ff8_kernel_section::magic, ff8_kernel_section::magic_text, 2},
    {ff8_kernel_section::junctionable_gfs, ff8_kernel_section::junctionable_gf_text, 2},
    {ff8_kernel_section::enemy_attacks, ff8_kernel_section::enemy_attack_text, 1},
    {ff8_kernel_section::weapons, ff8_kernel_section::weapon_text, 1},
    {ff8_kernel_section::renzokuken_finishers, ff8_kernel_section::renzokuken_text, 2},
    {ff8_kernel_section::characters, ff8_kernel_section::character_names, 1},
    {ff8_kernel_section::battle_items, ff8_kernel_section::battle_item_text, 2},
    {ff8_kernel_section::non_battle_items, ff8_kernel_section::non_battle_item_text, 2},
    {ff8_kernel_section::non_junctionable_gfs, ff8_kernel_section::non_junctionable_gf_text, 1},
    {ff8_kernel_section::junction_abilities, ff8_kernel_section::junction_ability_text, 2},
    {ff8_kernel_section::command_abilities, ff8_kernel_section::command_ability_text, 2},
    {ff8_kernel_section::stat_percentage_abilities, ff8_kernel_section::stat_percentage_text, 2},
    {ff8_kernel_section::character_abilities, ff8_kernel_section::character_ability_text, 2},
    {ff8_kernel_section::party_abilities, ff8_kernel_section::party_ability_text, 2},
    {ff8_kernel_section::gf_abilities, ff8_kernel_section::gf_ability_text, 2},
    {ff8_kernel_section::menu_abilities, ff8_kernel_section::menu_ability_text, 2},
    {ff8_kernel_section::temporary_character_limits, ff8_kernel_section::temporary_character_limit_text, 2},
    {ff8_kernel_section::blue_magic, ff8_kernel_section::blue_magic_text, 2},
    {ff8_kernel_section::shot, ff8_kernel_section::shot_text, 2},
    {ff8_kernel_section::duel, ff8_kernel_section::duel_text, 2},
    {ff8_kernel_section::rinoa_limits_part1, ff8_kernel_section::rinoa_limit_part1_text, 2},
    {ff8_kernel_section::rinoa_limits_part2, ff8_kernel_section::rinoa_limit_part2_text, 1},
    {ff8_kernel_section::devour, ff8_kernel_section::devour_text, 1},
    {ff8_kernel_section::misc_text_offsets, ff8_kernel_section::misc_text, 1},
};
constexpr uint16_t NO_TEXT = 0xFFFF;

uint32_t ff8_kernel_translate(char *data, uint32_t size, uint32_t capacity)
{
    const ff8_kernel_file file(data, size);
    if (!ff8_text_layer_enabled() || !file.valid())
    {
        return size;
    }

    const ff8_text_layer layer("kernel");

    const uint32_t text_start = file.header().section_offsets[uint32_t(sections[0].text)];
    if (ff8_is_japanese(std::string_view(data, size).substr(text_start)))
    {
        return size;
    }
    std::string image(data, text_start);
    std::vector<uint32_t> offsets(std::begin(file.header().section_offsets), std::end(file.header().section_offsets));
    uint32_t translated = 0, kept = 0, first = 0, original_first = 0, text_count = 0;

    for (const kernel_texts &section : sections)
    {
        text_count += uint32_t(file.bytes(section.data).size()) / ff8_kernel_record_size(section.data) * section.fields;
    }

    for (const kernel_texts &section : sections)
    {
        const uint32_t index = uint32_t(section.data);
        const uint32_t record_size = ff8_kernel_record_size(section.data);
        const uint32_t records = uint32_t(file.bytes(section.data).size()) / record_size;
        const uint32_t original_count = (ff8_kernel_vanilla_offsets[index + 1] - ff8_kernel_vanilla_offsets[index]) / record_size * section.fields;
        const auto old_texts = file.bytes(section.text);
        std::string texts;
        std::map<std::string, uint16_t> written;

        for (uint32_t i = 0; i < records * section.fields; ++i)
        {
            char *field = image.data() + offsets[index] + i / section.fields * record_size + i % section.fields * sizeof(uint16_t);
            uint16_t offset;
            memcpy(&offset, field, sizeof(offset));
            if (offset == NO_TEXT)
            {
                continue;
            }
            const void *end = offset < old_texts.size() ? memchr(old_texts.data() + offset, 0, old_texts.size() - offset) : nullptr;
            if (end == nullptr)
            {
                ffnx_warning("Text layer: kernel.bin section %u has a text outside its section, the file is not translated.\n", index + 1);
                return size;
            }
            std::string text(old_texts.data() + offset, (const char *)end);
            const std::string *translation = nullptr;
            for (const ff8_text_list &list : layer.lists())
            {
                // The list of a mod that adds records has the texts of its own kernel.bin, not the original ones
                if (translation == nullptr && list.count() == text_count)
                {
                    translation = list.find(text, first + i);
                }
                else if (translation == nullptr && i < original_count)
                {
                    translation = list.find(text, original_first + i);
                }
            }
            if (translation != nullptr)
            {
                text = *translation;
                ++translated;
            }
            else if (!text.empty())
            {
                text = ff8_text_layer::keep(text);
                ++kept;
            }
            auto [entry, added] = written.try_emplace(text, uint16_t(texts.size()));
            if (added)
            {
                texts.append(text.c_str(), text.size() + 1);
            }
            if (texts.size() >= NO_TEXT)
            {
                ffnx_warning("Text layer: the texts of kernel.bin section %u are too long, the file is not translated.\n", index + 1);
                return size;
            }
            memcpy(field, &entry->second, sizeof(entry->second));
        }
        texts.resize((texts.size() + 3) / 4 * 4);
        offsets[uint32_t(section.text)] = uint32_t(image.size());
        image += texts;
        first += records * section.fields;
        original_first += original_count;
    }
    if (image.size() > capacity)
    {
        ffnx_warning("Text layer: the translated kernel.bin is too big.\n");
        return size;
    }
    for (const ff8_text_list &list : layer.lists())
    {
        if (list.count() != text_count && list.count() != original_first)
        {
            ffnx_warning("Text layer: a kernel translation has %u texts, expected %u.\n", list.count(), original_first);
        }
    }

    memcpy(image.data() + sizeof(file.header().section_count), offsets.data(), offsets.size() * sizeof(uint32_t));
    memcpy(data, image.data(), image.size());
    if (trace_all || trace_direct)
    {
        ffnx_info("Text layer: %u kernel.bin texts translated, %u kept.\n", translated, kept);
    }

    return uint32_t(image.size());
}
