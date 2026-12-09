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

#include "text_files.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "../common.h"
#include "../globals.h"
#include "../log.h"
#include "../patch.h"
#include "file.h"
#include "text_layer.h"

template <typename T> static T read(std::string_view data, size_t offset)
{
    T value{};
    if (offset + sizeof(T) <= data.size())
    {
        memcpy(&value, data.data() + offset, sizeof(T));
    }

    return value;
}

template <typename T> static void write(std::string &data, size_t offset, T value)
{
    memcpy(data.data() + offset, &value, sizeof(T));
}

static std::optional<std::string_view> text_at(std::string_view data, size_t offset)
{
    const size_t end = offset < data.size() ? data.find('\0', offset) : std::string_view::npos;
    if (end == std::string_view::npos)
    {
        return std::nullopt;
    }

    return data.substr(offset, end - offset);
}

static void align(std::string &data)
{
    data.resize((data.size() + 3) / 4 * 4);
}

// Texts written once each, at the end of the data
class text_writer
{
  public:
    explicit text_writer(std::string &data) : data_(data)
    {
    }

    // Returns the offset of the text
    uint32_t add(const std::string &text)
    {
        auto [entry, added] = written_.try_emplace(text, uint32_t(data_.size()));
        if (added)
        {
            data_.append(text.c_str(), text.size() + 1);
        }

        return entry->second;
    }

  private:
    std::string &data_;
    std::map<std::string, uint32_t> written_;
};

// ---- Texts with 32-bit offsets -------------------------------------------

// .msd file: the list ends where the first text starts, which is not always the one of the first offset
static uint32_t msd_count(std::string_view data)
{
    uint32_t count = uint32_t(data.size() / sizeof(uint32_t));
    for (uint32_t i = 0; i < count; ++i)
    {
        count = std::min(count, uint32_t(read<uint32_t>(data, i * sizeof(uint32_t)) / sizeof(uint32_t)));
    }

    return count;
}

static std::string translate_msd(std::string_view data, const ff8_text_layer &layer)
{
    const uint32_t count = msd_count(data);
    if (count == 0 || ff8_is_japanese(data.substr(count * sizeof(uint32_t))))
    {
        return std::string(data);
    }

    std::string ret(count * sizeof(uint32_t), '\0');
    text_writer texts(ret);
    for (uint32_t i = 0; i < count; ++i)
    {
        // The last texts can be at the end of the file, or without their final 0
        std::string_view text = data.substr(std::min(size_t(read<uint32_t>(data, i * sizeof(uint32_t))), data.size()));
        text = text.substr(0, text.find('\0'));
        const uint32_t offset = texts.add(layer.apply(text, i));
        write(ret, i * sizeof(uint32_t), offset);
    }

    return ret;
}

// Section of wmsetus.obj: the list ends with 0
static std::string translate_world_section(std::string_view data, const ff8_text_layer &layer)
{
    std::vector<std::string> texts;
    for (uint32_t i = 0; uint32_t offset = read<uint32_t>(data, i * sizeof(uint32_t)); ++i)
    {
        const auto text = text_at(data, offset);
        if (!text)
        {
            return std::string(data);
        }
        texts.push_back(layer.apply(*text, i));
    }

    std::string ret((texts.size() + 1) * sizeof(uint32_t), '\0');
    for (size_t i = 0; i < texts.size(); ++i)
    {
        write(ret, i * sizeof(uint32_t), uint32_t(ret.size()));
        ret.append(texts[i].c_str(), texts[i].size() + 1);
        align(ret);
    }

    return ret;
}

static std::string translate_world(std::string_view data)
{
    constexpr uint32_t SECTION_COUNT = 48;
    constexpr struct
    {
        uint32_t section;
        const char *name;
    } texts[] = {{13, "worldmap"}, {31, "world_places"}};

    std::string ret(data);
    for (const auto &[section, name] : texts)
    {
        const ff8_text_layer layer(name);
        const uint32_t start = read<uint32_t>(ret, section * sizeof(uint32_t));
        const uint32_t end = read<uint32_t>(ret, (section + 1) * sizeof(uint32_t));
        if (start >= end || end > ret.size())
        {
            continue;
        }
        const std::string translated = translate_world_section(std::string_view(ret).substr(start, end - start), layer);
        ret.replace(start, end - start, translated);
        for (uint32_t i = section + 1; i < SECTION_COUNT; ++i)
        {
            write(ret, i * sizeof(uint32_t), uint32_t(read<uint32_t>(ret, i * sizeof(uint32_t)) + translated.size() - (end - start)));
        }
    }

    return ret;
}

// ---- mngrp.bin -----------------------------------------------------------

constexpr uint32_t MNGRP_SLOT_COUNT = 256;
constexpr uint32_t MENU_TEXTS_LAST = 2;                                                           // tkmnmes1 to tkmnmes3
constexpr uint32_t MENU_TEXTS_1_SIZE = 0x800;                                                     // the buffer of tkmnmes1
constexpr uint32_t SEED_TEST_FIRST = 95;                                                          // SeeD tests
constexpr uint32_t SEED_TEST_LAST = 126;                                                          //
constexpr uint32_t INFORMATION_PAGES = 127;                                                       // list of the pages of the Information menu, the pages are in the next slots
constexpr uint32_t INFORMATION_SLOT_COUNT = 6;                                                    //
constexpr uint32_t REFINE_DATA_FIRST = 188;                                                       // refine abilities
constexpr uint32_t REFINE_TEXTS_FIRST = 196;                                                      //
constexpr uint32_t REFINE_SLOT_COUNT = 5;                                                         //
constexpr uint32_t TUTORIAL_GFS[] = {177, 179};                                                   // GFs of the save data the tutorials show
constexpr uint32_t TEXT_TABLES[] = {87, 88, 89, 90, 160, 161, 162, 163, 164, 165, 166, 167, 204}; // books and tutorials

// mngrp.bin and the list of its slots mngrphd.bin, once translated
static struct
{
    bool loaded;
    std::string header;
    std::string data;
} mngrp;

// The number of texts, then their 16-bit offsets, 0 = no text. A SeeD test has its answer in a byte before each text.
// `position` is the one of the first text in the translation, it goes on from one table to the next.
static std::optional<std::string> translate_table(std::string_view data, const ff8_text_layer &layer, uint32_t &position, uint32_t prefix_size, bool can_add)
{
    const uint32_t old_count = read<uint16_t>(data, 0);
    if (data.size() < (old_count + 1) * sizeof(uint16_t))
    {
        return std::nullopt;
    }
    const uint32_t count = can_add ? std::max(old_count, layer.count()) : old_count;

    std::string ret((count + 1) * sizeof(uint16_t), '\0');
    write(ret, 0, uint16_t(count));
    text_writer texts(ret);
    for (uint32_t i = 0; i < count; ++i)
    {
        const uint32_t old_offset = i < old_count ? read<uint16_t>(data, (i + 1) * sizeof(uint16_t)) : 0;
        uint32_t offset = 0;
        if (old_offset != 0)
        {
            const auto text = text_at(data, old_offset + prefix_size);
            if (!text)
            {
                return std::nullopt;
            }
            const std::string translated = layer.apply(*text, position + i);
            if (prefix_size == 0)
            {
                offset = texts.add(translated);
            }
            else
            {
                offset = uint32_t(ret.size());
                ret += data.substr(old_offset, prefix_size);
                ret.append(translated.c_str(), translated.size() + 1);
            }
        }
        else
        {
            const std::string text = layer.added(position + i);
            if (!text.empty())
            {
                offset = texts.add(text);
            }
        }
        if (offset > 0xFFFF)
        {
            return std::nullopt;
        }
        write(ret, (i + 1) * sizeof(uint16_t), uint16_t(offset));
    }
    position += old_count;

    return ret;
}

// tkmnmes: the offsets of 17 tables after a number, 0 = no table
static std::optional<std::string> translate_tkmnmes(std::string_view data, const ff8_text_layer &layer)
{
    constexpr uint32_t TABLE_COUNT = 17;
    if (data.size() < (TABLE_COUNT + 1) * sizeof(uint16_t))
    {
        return std::nullopt;
    }

    std::string ret(data.substr(0, (TABLE_COUNT + 1) * sizeof(uint16_t)));
    uint32_t position = 0;
    for (uint32_t i = 1; i <= TABLE_COUNT; ++i)
    {
        const uint32_t offset = read<uint16_t>(data, i * sizeof(uint16_t));
        if (offset == 0)
        {
            continue;
        }
        if (offset >= data.size() || ret.size() > 0xFFFF)
        {
            return std::nullopt;
        }
        const auto table = translate_table(data.substr(offset), layer, position, 0, false);
        if (!table)
        {
            return std::nullopt;
        }
        write(ret, i * sizeof(uint16_t), uint16_t(ret.size()));
        ret += *table;
        align(ret);
    }

    return ret;
}

static std::string slot_layer_name(uint32_t slot)
{
    char name[16];
    snprintf(name, sizeof(name), "mngrp/%03u", slot);

    return name;
}

// The pages of the Information menu: three links, the size, the title and the text
static void translate_information(std::map<uint32_t, std::string> &slots)
{
    const ff8_text_layer layer("mngrp/information");
    if (!slots.contains(INFORMATION_PAGES))
    {
        return;
    }

    constexpr uint32_t PAGE_HEADER_SIZE = 4 * sizeof(uint16_t);
    std::string list = slots[INFORMATION_PAGES];
    std::string pages[INFORMATION_SLOT_COUNT];
    const uint32_t count = std::min(read<uint32_t>(list, 0), uint32_t(list.size() / sizeof(uint32_t)) - 1);
    for (uint32_t i = 0; i < count; ++i)
    {
        const size_t entry = (i + 1) * sizeof(uint32_t);
        const uint32_t offset = read<uint16_t>(list, entry);
        const uint32_t slot = read<uint16_t>(list, entry + sizeof(uint16_t));
        const std::string &source = slots[INFORMATION_PAGES + 1 + std::min(slot, INFORMATION_SLOT_COUNT - 1)];
        const auto title = text_at(source, offset + PAGE_HEADER_SIZE);
        const auto text = title ? text_at(source, offset + PAGE_HEADER_SIZE + title->size() + 1) : std::nullopt;
        if (slot >= INFORMATION_SLOT_COUNT || !text || pages[slot].size() > 0xFFFF)
        {
            ffnx_warning("Text layer: the Information pages of mngrp.bin are not translated.\n");
            return;
        }
        std::string page = source.substr(offset, PAGE_HEADER_SIZE);
        for (const std::string &translated : {layer.apply(*title, 2 * i), layer.apply(*text, 2 * i + 1, true)})
        {
            page.append(translated.c_str(), translated.size() + 1);
        }
        write(page, PAGE_HEADER_SIZE - sizeof(uint16_t), uint16_t(page.size()));
        write(list, entry, uint16_t(pages[slot].size()));
        pages[slot] += page;
        align(pages[slot]);
    }
    slots[INFORMATION_PAGES] = list;
    for (uint32_t i = 0; i < INFORMATION_SLOT_COUNT; ++i)
    {
        slots[INFORMATION_PAGES + 1 + i] = pages[i];
    }
}

// The refine abilities: records of 8 bytes, the first two are the offset of the text in another slot
static void translate_refine(std::string &records, std::string &source, const ff8_text_layer &layer)
{
    constexpr uint32_t RECORD_SIZE = 8;
    std::string new_records = records, ret;
    text_writer texts(ret);
    for (uint32_t i = 0; (i + 1) * RECORD_SIZE <= records.size(); ++i)
    {
        const auto text = text_at(source, read<uint16_t>(records, i * RECORD_SIZE));
        const uint32_t offset = text ? texts.add(layer.apply(*text, i)) : 0x10000;
        if (offset > 0xFFFF)
        {
            return;
        }
        write(new_records, i * RECORD_SIZE, uint16_t(offset));
    }
    records = new_records;
    source = ret;
}

static uint64_t checksum(std::string_view data)
{
    uint64_t ret = 0xCBF29CE484222325; // FNV-1a
    for (const char value : data)
    {
        ret = (ret ^ uint8_t(value)) * 0x100000001B3;
    }

    return ret;
}

// text/mngrp/slots.org: the checksums of the original slots, when the language has really other ones: the places of the
// pictures, the steps of a tutorial. Its slots are used as long as no mod changed the original ones of the same group.
struct original_slot
{
    uint32_t slot;
    uint32_t group;
    uint64_t checksum;
};

static std::vector<uint32_t> use_whole_slots(std::map<uint32_t, std::string> &slots)
{
    std::string file;
    ff8_read_text_file("mngrp/slots.org", file);
    std::map<uint32_t, std::map<uint32_t, std::string>> groups;
    std::vector<uint32_t> changed_groups, ret;
    for (size_t i = 0; i + sizeof(original_slot) <= file.size(); i += sizeof(original_slot))
    {
        const original_slot original = read<original_slot>(file, i);
        std::string &translated = groups[original.group][original.slot];
        if (!slots.contains(original.slot) || checksum(slots[original.slot]) != original.checksum || !ff8_read_text_file((slot_layer_name(original.slot) + ".bin").c_str(), translated))
        {
            changed_groups.push_back(original.group);
        }
    }

    for (const auto &[group, translated] : groups)
    {
        if (std::find(changed_groups.begin(), changed_groups.end(), group) != changed_groups.end())
        {
            continue;
        }
        for (const auto &[slot, data] : translated)
        {
            slots[slot] = data;
            ret.push_back(slot);
        }
    }

    return ret;
}

static void translate_tutorial_gfs(std::string &data)
{
    const ff8_text_layer names(slot_layer_name(TUTORIAL_GFS[0]).c_str());
    if (names.count() == 0 || data.size() < G_FORCE_NUM * sizeof(savemap_ff8_gf))
    {
        return;
    }

    for (uint32_t i = 0; i < G_FORCE_NUM; ++i)
    {
        auto &name = ((savemap_ff8_gf *)data.data())[i].name;
        const std::string source((const char *)name, strnlen((const char *)name, sizeof(name)));
        ff8_translate_name(name, i, names, source.c_str());
    }
}

static void translate_mngrp()
{
    std::map<uint32_t, std::string> slots;
    for (uint32_t i = 0; i < MNGRP_SLOT_COUNT; ++i)
    {
        // An odd offset is one more than the real one. The even ones are compressed slots, which the PC files do not have.
        const uint32_t offset = read<uint32_t>(mngrp.header, 8 * i);
        const uint32_t size = read<uint32_t>(mngrp.header, 8 * i + sizeof(uint32_t));
        if ((offset & 1) != 0 && size != 0 && offset - 1 < mngrp.data.size() && size <= mngrp.data.size() - (offset - 1))
        {
            slots[i] = mngrp.data.substr(offset - 1, size);
        }
    }

    const std::vector<uint32_t> whole_slots = use_whole_slots(slots);
    for (auto &[slot, data] : slots)
    {
        if (std::find(whole_slots.begin(), whole_slots.end(), slot) != whole_slots.end())
        {
            continue;
        }
        if (std::find(std::begin(TUTORIAL_GFS), std::end(TUTORIAL_GFS), slot) != std::end(TUTORIAL_GFS))
        {
            translate_tutorial_gfs(data);
        }
        const bool menu_texts = slot <= MENU_TEXTS_LAST;
        const bool seed_test = slot >= SEED_TEST_FIRST && slot <= SEED_TEST_LAST;
        if (!menu_texts && !seed_test && std::find(std::begin(TEXT_TABLES), std::end(TEXT_TABLES), slot) == std::end(TEXT_TABLES))
        {
            continue;
        }
        const ff8_text_layer layer(slot_layer_name(slot).c_str());
        uint32_t position = 0;
        const auto translated = menu_texts ? translate_tkmnmes(data, layer) : translate_table(data, layer, position, seed_test ? 1 : 0, !seed_test);
        if (translated && (slot != 0 || translated->size() <= MENU_TEXTS_1_SIZE))
        {
            data = *translated;
        }
        else
        {
            ffnx_warning("Text layer: the slot %u of mngrp.bin is not translated.\n", slot);
        }
    }
    translate_information(slots);
    for (uint32_t i = 0; i < REFINE_SLOT_COUNT; ++i)
    {
        translate_refine(slots[REFINE_DATA_FIRST + i], slots[REFINE_TEXTS_FIRST + i], ff8_text_layer(slot_layer_name(REFINE_TEXTS_FIRST + i).c_str()));
    }

    mngrp.data.clear();
    for (const auto &[slot, data] : slots)
    {
        write(mngrp.header, 8 * slot, uint32_t(mngrp.data.size() + 1));
        write(mngrp.header, 8 * slot + sizeof(uint32_t), uint32_t(data.size()));
        mngrp.data += data;
        mngrp.data.resize((mngrp.data.size() + 1) / 2 * 2); // the offsets stay odd
    }
}

// ---- Rooms ---------------------------------------------------------------

constexpr uint32_t WINDOW_PARAMETER_COUNT = 8;

// text/field/<room>.win: how the language changes the parameters of the instructions showing a text (the place of
// the window, the lines to choose). The last parameter pushed is the first one.
struct window_change
{
    uint16_t opcode;
    uint16_t count;
    int16_t original[WINDOW_PARAMETER_COUNT];
    int16_t translated[WINDOW_PARAMETER_COUNT];
};

static bool shows_text(uint32_t opcode)
{
    constexpr uint32_t opcodes[] = {0x46, 0x47, 0x4A, 0x64, 0x65, 0x6F, 0x116}; // MES, MESW, ASK, AMES, AMESW, AASK, RAMESW

    return std::find(std::begin(opcodes), std::end(opcodes), opcode) != std::end(opcodes);
}

static void translate_windows(std::string &data, std::string_view file)
{
    constexpr uint32_t PUSH_CONSTANT = 7;
    std::vector<window_change> changes(file.size() / sizeof(window_change));
    memcpy(changes.data(), file.data(), changes.size() * sizeof(window_change));
    std::vector<bool> used(changes.size());
    std::vector<size_t> pushes;

    for (size_t i = read<uint16_t>(data, 6); i + sizeof(uint32_t) <= data.size(); i += sizeof(uint32_t))
    {
        const uint32_t instruction = read<uint32_t>(data, i);
        const uint32_t opcode = instruction >> 24 != 0 ? instruction >> 24 : instruction;
        if (opcode == PUSH_CONSTANT)
        {
            pushes.push_back(i);
            continue;
        }
        if (shows_text(opcode))
        {
            // The changes are in the order of the script: a script can show the same window several times
            int found = -1;
            for (size_t j = 0; j < changes.size() && (found < 0 || used[found]); ++j)
            {
                bool same = changes[j].opcode == opcode && changes[j].count <= WINDOW_PARAMETER_COUNT && changes[j].count <= pushes.size();
                for (uint32_t k = 0; same && k < changes[j].count; ++k)
                {
                    same = int16_t(read<uint32_t>(data, pushes[pushes.size() - 1 - k])) == changes[j].original[k];
                }
                if (same)
                {
                    found = int(j);
                }
            }
            if (found >= 0)
            {
                used[found] = true;
                for (uint32_t k = 0; k < changes[found].count; ++k)
                {
                    write(data, pushes[pushes.size() - 1 - k], PUSH_CONSTANT << 24 | (uint32_t(int32_t(changes[found].translated[k])) & 0xFFFFFF));
                }
            }
        }
        pushes.clear();
    }
}

// text/room/<room>.org: the checksums of the original room, when the script of the language is another one. The language
// has the whole room, which is used as long as no mod changed the original one.
struct original_room
{
    uint64_t script;
    uint64_t texts;
};

// The last room whose texts were read and its script, when the whole room of the language is used
static std::string whole_room, whole_room_script;

// ---- Files ---------------------------------------------------------------

static uint32_t read_file_replace_id, read_file_range_replace_id;

static int read_file_original(const char *filename, void *destination)
{
    unreplace_function(read_file_replace_id);
    const int ret = int(ff8_externals.sm_pc_read(const_cast<char *>(filename), destination));
    rereplace_function(read_file_replace_id);

    return ret;
}

static int read_file_range_original(const char *filename, int offset, int size, void *destination)
{
    unreplace_function(read_file_range_replace_id);
    const int ret = ff8_externals.sm_pc_read_range_sub_52D670(filename, offset, size, destination);
    rereplace_function(read_file_range_replace_id);

    return ret;
}

static std::string lower_base_name(const char *filename)
{
    std::string ret(filename);
    ret.erase(0, ret.find_last_of("\\/:") + 1);
    std::transform(ret.begin(), ret.end(), ret.begin(), [](unsigned char c) { return char(tolower(c)); });

    return ret;
}

// The same path with another end
static std::string with_end(const char *filename, size_t removed_size, const char *end)
{
    const std::string path(filename);

    return path.substr(0, path.size() - removed_size) + end;
}

static bool is_original_room(const std::string &room, const char *texts_filename, std::string_view texts)
{
    std::string file;
    if (!ff8_read_text_file(("room/" + room + ".org").c_str(), file) || file.size() != sizeof(original_room))
    {
        return false;
    }

    const original_room original = read<original_room>(file, 0);
    std::vector<char> script(0x100000);
    const int size = read_file_original(with_end(texts_filename, 4, ".jsm").c_str(), script.data());

    return size > 0 && checksum(texts) == original.texts && checksum(std::string_view(script.data(), size)) == original.script;
}

static std::string translate_room_texts(const std::string &room, const char *filename, std::string_view data)
{
    whole_room.clear();
    std::string ret;
    if (is_original_room(room, filename, data) && ff8_read_text_file(("room/" + room + ".msd").c_str(), ret) && ff8_read_text_file(("room/" + room + ".jsm").c_str(), whole_room_script))
    {
        whole_room = room;
        return ret;
    }

    return translate_msd(data, ff8_text_layer(("field/" + room).c_str()));
}

static std::string translate_room_script(const std::string &room, std::string_view data)
{
    if (whole_room == room)
    {
        return whole_room_script;
    }

    std::string ret(data), changes;
    if (ff8_read_text_file(("field/" + room + ".win").c_str(), changes))
    {
        translate_windows(ret, changes);
    }

    return ret;
}

// mmag.bin and mmag2.bin: the pages of the magazines and of the tutorials, whose texts are not at the same place in each
// language. The translation has the original pages, then the pages of the language.
static std::string translate_pages(const std::string &name, std::string_view data)
{
    constexpr uint32_t RECORD_SIZE = 68;
    std::string ret(data), pages;
    if (!ff8_read_text_file(name.c_str(), pages))
    {
        return ret;
    }

    const size_t half = pages.size() / 2;
    for (size_t i = 0; i + RECORD_SIZE <= std::min(data.size(), half); i += RECORD_SIZE)
    {
        if (data.compare(i, RECORD_SIZE, pages, i, RECORD_SIZE) == 0)
        {
            ret.replace(i, RECORD_SIZE, pages, half + i, RECORD_SIZE);
        }
    }

    return ret;
}

// pet_exp.bin: for each move of Angelo, the offsets of its name and of its description in pet_exp.msg, then the points to learn
// it. Returns the new content of one of the two files.
static std::optional<std::string> translate_angelo_moves(const char *filename)
{
    constexpr uint32_t RECORD_SIZE = 8, TEXT_COUNT = 2, FILE_SIZE_MAX = 0x10000;
    const std::string records_filename = with_end(filename, 4, ".bin"), texts_filename = with_end(filename, 4, ".msg");
    if (ff8_fs_is_localized_file(records_filename.c_str()) || ff8_fs_is_localized_file(texts_filename.c_str()))
    {
        return std::nullopt;
    }

    std::string records(FILE_SIZE_MAX, '\0'), source(FILE_SIZE_MAX, '\0'), translated;
    records.resize(std::max(read_file_original(records_filename.c_str(), records.data()), 0));
    source.resize(std::max(read_file_original(texts_filename.c_str(), source.data()), 0));
    const ff8_text_layer layer("pet_exp");
    text_writer texts(translated);
    for (uint32_t i = 0; i < records.size() / RECORD_SIZE; ++i)
    {
        for (uint32_t j = 0; j < TEXT_COUNT; ++j)
        {
            const size_t field = i * RECORD_SIZE + j * sizeof(uint16_t);
            const auto text = text_at(source, read<uint16_t>(records, field));
            if (!text)
            {
                return std::nullopt;
            }
            write(records, field, uint16_t(texts.add(layer.apply(*text, i * TEXT_COUNT + j))));
        }
    }

    return lower_base_name(filename).ends_with(".bin") ? records : translated;
}

// The files the menus keep in memory
static std::string translate_menu_file(const char *filename, const std::string &data)
{
    const std::string name = lower_base_name(filename);
    if (name == "mmag.bin" || name == "mmag2.bin")
    {
        return translate_pages(name, data);
    }
    if (name == "pet_exp.bin" || name == "pet_exp.msg")
    {
        return translate_angelo_moves(filename).value_or(data);
    }

    return data;
}

static void load_mngrp(const char *header_filename)
{
    if (mngrp.loaded)
    {
        return;
    }
    mngrp.loaded = true;

    const std::string filename = with_end(header_filename, strlen("mngrphd.bin"), "mngrp.bin");
    if (ff8_fs_is_localized_file(filename.c_str()))
    {
        return;
    }

    constexpr uint32_t HEADER_SIZE = 8 * MNGRP_SLOT_COUNT, MAX_SIZE = 0x4000000;
    std::vector<char> header(0x100000);
    if (read_file_original(header_filename, header.data()) != HEADER_SIZE)
    {
        return;
    }
    uint64_t size = 0;
    for (uint32_t i = 0; i < MNGRP_SLOT_COUNT; ++i)
    {
        const std::string_view entry(header.data() + 8 * i, 8);
        const uint32_t offset = read<uint32_t>(entry, 0);
        if (offset != 0xFFFFFFFF)
        {
            size = std::max(size, uint64_t(offset & ~1u) + read<uint32_t>(entry, sizeof(uint32_t)));
        }
    }
    if (size > MAX_SIZE)
    {
        ffnx_warning("Text layer: mngrphd.bin is damaged, mngrp.bin is not translated.\n");
        return;
    }
    mngrp.header.assign(header.data(), HEADER_SIZE);
    mngrp.data.resize(size_t(size));
    read_file_range_original(filename.c_str(), 0, int(size), mngrp.data.data());
    translate_mngrp();
}

static int __cdecl read_file(const char *filename, void *destination)
{
    const std::string name = lower_base_name(filename);
    if (name == "mngrphd.bin")
    {
        load_mngrp(filename);
        if (!mngrp.header.empty())
        {
            memcpy(destination, mngrp.header.data(), mngrp.header.size());
            return int(mngrp.header.size());
        }
    }

    const int size = read_file_original(filename, destination);
    if (size <= 0 || name.size() < 5 || ff8_fs_is_localized_file(filename))
    {
        return size;
    }

    const std::string data((const char *)destination, size);
    std::string stem = name.substr(0, name.size() - 4);
    if (ff8_remastered_edition)
    {
        // The rooms have one file for each language: bgroom_1_en.msd
        char suffix[8] = "_";
        concat_lang_str(suffix);
        if (stem.ends_with(suffix))
        {
            stem.erase(stem.size() - strlen(suffix));
        }
    }
    std::string translated;
    if (name.ends_with(".msd"))
    {
        translated = translate_room_texts(stem, filename, data);
    }
    else if (name.ends_with(".jsm"))
    {
        translated = translate_room_script(stem, data);
    }
    else if (name == "wmsetus.obj")
    {
        translated = translate_world(data);
    }
    else
    {
        translated = translate_menu_file(filename, data);
    }
    memcpy(destination, translated.data(), translated.size());

    return int(translated.size());
}

static int __cdecl read_file_range(const char *filename, int offset, int size, void *destination)
{
    if (!mngrp.header.empty() && lower_base_name(filename) == "mngrp.bin")
    {
        if (offset >= 0 && size >= 0 && size_t(offset) + size <= mngrp.data.size())
        {
            memcpy(destination, mngrp.data.data() + offset, size);
            return 0;
        }
        ffnx_warning("Text layer: 0x%X bytes at 0x%X are outside mngrp.bin.\n", size, offset);
    }

    return read_file_range_original(filename, offset, size, destination);
}

// The game allocates a buffer of the size of the file, and reads the file again in it later
static int __cdecl load_file(void **destination, const char *filename)
{
    const int size = ff8_externals.open_file_menu_sub_4B9530(destination, const_cast<char *>(filename));
    if (size <= 0 || *destination == nullptr || ff8_fs_is_localized_file(filename))
    {
        return size;
    }

    const std::string translated = translate_menu_file(filename, std::string((const char *)*destination, size));
    if (translated.size() > size_t(size))
    {
        external_free(*destination);
        *destination = external_malloc(translated.size());
    }
    memcpy(*destination, translated.data(), translated.size());

    return int(translated.size());
}

void ff8_text_files_init()
{
    if (!ff8_text_layer_enabled())
    {
        return;
    }

    read_file_replace_id = replace_function(uint32_t(ff8_externals.sm_pc_read), (void *)read_file);
    read_file_range_replace_id = replace_function(uint32_t(ff8_externals.sm_pc_read_range_sub_52D670), (void *)read_file_range);
    replace_call(ff8_externals.load_file_in_memory_sub_4B96C0 + 0x2C, (void *)load_file);
}

// ---- Battle --------------------------------------------------------------

// The number of parts, then the offsets of the AI, of the list of texts (16-bit offsets) and of the texts
static std::string translate_battle_scripts(const std::string &data, const ff8_text_layer &layer)
{
    const uint32_t list = read<uint32_t>(data, 8);
    const uint32_t texts_start = read<uint32_t>(data, 12);
    if (list >= texts_start || texts_start > data.size())
    {
        return data;
    }

    std::string ret = data.substr(0, texts_start), texts;
    text_writer writer(texts);
    for (uint32_t i = 0; list + (i + 1) * sizeof(uint16_t) <= texts_start; ++i)
    {
        const size_t entry = list + i * sizeof(uint16_t);
        const uint32_t offset = read<uint16_t>(data, entry);
        if (i > 0 && offset == 0)
        {
            continue; // the first text again, or the end of the list filling 4 bytes
        }
        const auto text = text_at(data, texts_start + offset);
        if (!text)
        {
            return data;
        }
        write(ret, entry, uint16_t(writer.add(layer.apply(*text, i + 1))));
    }
    align(texts);

    return ret + texts;
}

// A mod can bring a section of the file only, in <name>.chunk.N
static bool is_localized_section(const std::string &path, uint32_t section)
{
    if (!ff8_remastered_edition)
    {
        return false;
    }

    const std::string chunk = path + ".chunk." + std::to_string(section + 1);

    return ff8_fs_is_localized_file(ff8_fs_direct_file_exists(chunk.c_str()) ? chunk.c_str() : path.c_str());
}

void ff8_translate_battle_file(const char *filename, uint8_t *data)
{
    constexpr uint32_t SECTION_COUNT = 11, HEADER_SIZE = (SECTION_COUNT + 2) * sizeof(uint32_t), MAX_SIZE = 0x100000, INFORMATION = 6, SCRIPTS = 7, NAME_SIZE = 24;
    if (!ff8_text_layer_enabled())
    {
        return;
    }

    const std::string name = lower_base_name(filename);
    const uint32_t *header = (const uint32_t *)data; // The number of sections, their offsets and the size of the file
    if (!name.starts_with("c0m") || !name.ends_with(".dat") || header[0] != SECTION_COUNT)
    {
        return;
    }
    if (header[1] < HEADER_SIZE || !std::is_sorted(header + 1, header + SECTION_COUNT + 2) || header[SECTION_COUNT + 1] > MAX_SIZE)
    {
        ffnx_warning("Text layer: %s is damaged, it is not translated.\n", name.c_str());
        return;
    }
    const std::string path = std::string("c:") + ff8_externals.archive_path_prefix_battle + name;
    const ff8_text_layer layer(("battle/" + name.substr(0, name.size() - 4)).c_str());
    const std::string file((const char *)data, header[SECTION_COUNT + 1]);
    std::string ret = file.substr(0, HEADER_SIZE);
    for (uint32_t i = 0; i < SECTION_COUNT; ++i)
    {
        const uint32_t start = read<uint32_t>(file, (i + 1) * sizeof(uint32_t));
        std::string section = file.substr(start, read<uint32_t>(file, (i + 2) * sizeof(uint32_t)) - start);
        if (i == INFORMATION && section.size() >= NAME_SIZE && !is_localized_section(path, i))
        {
            const std::string original = section.substr(0, strnlen(section.data(), NAME_SIZE));
            const std::string *text = layer.find(original, 0);
            std::string translated = text != nullptr ? *text : ff8_text_layer::keep_name(original, NAME_SIZE - 1);
            translated.resize(NAME_SIZE);
            section.replace(0, NAME_SIZE, translated);
        }
        else if (i == SCRIPTS && !is_localized_section(path, i))
        {
            section = translate_battle_scripts(section, layer);
        }
        write(ret, (i + 1) * sizeof(uint32_t), uint32_t(ret.size()));
        ret += section;
    }
    write(ret, (SECTION_COUNT + 1) * sizeof(uint32_t), uint32_t(ret.size()));
    memcpy(data, ret.data(), ret.size());
}

// ---- EXE -----------------------------------------------------------------

uint8_t *ff8_translate_exe_texts(const char *name, uint8_t *data, int &size)
{
    const ff8_text_layer layer(name);
    if (!ff8_text_layer_enabled() || (data == nullptr && layer.count() == 0))
    {
        return data;
    }

    std::string translated;
    if (data != nullptr)
    {
        translated = translate_msd(std::string_view((const char *)data, size), layer);
    }
    else
    {
        translated.assign(layer.count() * sizeof(uint32_t), '\0');
        text_writer texts(translated);
        for (uint32_t i = 0; i < layer.count(); ++i)
        {
            const uint32_t offset = texts.add(layer.text(i));
            write(translated, i * sizeof(uint32_t), offset);
        }
    }

    uint8_t *ret = (uint8_t *)driver_malloc(uint32_t(translated.size())); // Allocated once, never freed
    if (ret == nullptr)
    {
        return data;
    }
    memcpy(ret, translated.data(), translated.size());
    size = int(translated.size());

    return ret;
}
