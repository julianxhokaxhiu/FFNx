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

#include "text_layer.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>

#include "../common.h"
#include "../globals.h"
#include "../log.h"
#include "../patch.h"
#include "../saveload.h"
#include "../utils.h"
#include "file.h"
#include "input.h"

// The folders of the texts: the ones of a mod for its own texts, then the ones of the language mod
constexpr uint32_t FOLDER_COUNT = 2;

static bool read_text_file(uint32_t folder, const char *name, std::string &data)
{
    char lang[16] = "", wmset_lang[4] = "", filename[MAX_PATH] = {};
    if (folder == 0)
    {
        // The language of the player, also when the files of the game are the English ones
        if (!ff8_language_paths(lang, wmset_lang))
        {
            ff8_fs_lang_string(lang);
        }
        snprintf(filename, sizeof(filename), "%s/%s/%s/text/%s", basedir, direct_mode_path.c_str(), lang, name);
    }
    else
    {
        snprintf(filename, sizeof(filename), "%s/%s/text/%s", basedir, direct_mode_path.c_str(), name);
    }
    normalize_path(filename);
    if (!fileExists(filename))
    {
        return false;
    }

    std::ifstream file(filename, std::ios::binary);
    data.assign((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (trace_all || trace_direct)
    {
        ffnx_info("Direct file using %s\n", filename);
    }

    return true;
}

bool ff8_read_text_file(const char *name, std::string &data)
{
    for (uint32_t folder = 0; folder < FOLDER_COUNT; ++folder)
    {
        if (read_text_file(folder, name, data))
        {
            return true;
        }
    }

    return false;
}

// The western fonts have codes drawing two letters. Tools do not use the same ones when they save a text again,
// so the texts are compared with these codes spelled out: "in", "e ", "ne", "to", "re", "HP"...
constexpr uint8_t FIRST_TWO_LETTERS = 0xE8;
static const uint8_t two_letters[][2] = {
    {0x67, 0x6C}, {0x63, 0x20}, {0x6C, 0x63}, {0x72, 0x6D}, {0x70, 0x63}, {0x4C, 0x54}, {0x6A, 0x20}, {0x6A, 0x6A}, {0x4B, 0x4A}, {0x6C, 0x72}, {0x67, 0x6A}, {0x6D, 0x20}, {0x63, 0x64}, {0x6D, 0x6C}, {0x20, 0x75}, {0x20, 0x70}, {0x75, 0x67}, {0x64, 0x67}, {0x49, 0x47}, {0x71, 0x20}, {0x5F, 0x70}, {0x4A, 0x49}, {0x20, 0x57}, {0x5F, 0x65},
};

constexpr uint8_t SPACE = 0x20;
constexpr uint8_t FIRST_DIGIT = 0x21;
constexpr uint8_t FIRST_CAPITAL = 0x45;
constexpr uint8_t FIRST_SMALL = 0x5F;
constexpr uint8_t LETTER_COUNT = 26;

// The Japanese font has these too
constexpr uint8_t JAPANESE_SPACE = 0x5F, JAPANESE_DIGIT = 0x53, JAPANESE_CAPITAL = 0xCE;

static bool uses_japanese_font()
{
    return game_language == GAME_LANGUAGE_JP && !JP_VERSION;
}

// A text can also have words of a list, namedic.bin, which is not the same one in each language. text/namedic.msd has the
// original words: it is needed to compare any text, so nothing is translated without it.
constexpr uint8_t WORD_CODE = 0x0E;
constexpr uint8_t FIRST_WORD = 0x20;

// The texts of a .msd, none when the file does not exist
static std::vector<std::string> read_texts(uint32_t folder, const char *name)
{
    std::string data;
    if (!read_text_file(folder, (std::string(name) + ".msd").c_str(), data))
    {
        return {};
    }

    uint32_t list_size = 0;
    if (data.size() >= sizeof(list_size))
    {
        memcpy(&list_size, data.data(), sizeof(list_size));
    }
    if (list_size == 0 || list_size % (2 * sizeof(uint32_t)) != 0 || list_size > data.size())
    {
        ffnx_warning("Text layer: %s.msd is not a list of original and translated texts.\n", name);
        return {};
    }

    std::vector<std::string> texts;
    for (uint32_t i = 0; i < list_size; i += sizeof(uint32_t))
    {
        uint32_t offset;
        memcpy(&offset, data.data() + i, sizeof(offset));
        const size_t end = offset < data.size() ? data.find('\0', offset) : std::string::npos;
        if (end == std::string::npos)
        {
            ffnx_warning("Text layer: text %u of %s.msd is outside the file.\n", uint32_t(i / sizeof(uint32_t)), name);
            return {};
        }
        texts.push_back(data.substr(offset, end - offset));
    }

    return texts;
}

static const std::vector<std::string> &original_words()
{
    static const std::vector<std::string> words = [] {
        std::vector<std::string> ret;
        if (!FF8_US_VERSION)
        {
            return ret;
        }
        for (uint32_t folder = 0; folder < FOLDER_COUNT && ret.empty(); ++folder)
        {
            const std::vector<std::string> texts = read_texts(folder, "namedic");
            for (size_t i = 0; i < texts.size(); i += 2)
            {
                ret.push_back(texts[i]);
            }
        }
        return ret;
    }();

    return words;
}

static bool has_parameter(uint8_t code)
{
    // Control code, or letter of another font page
    return (code >= 3 && code < 0x10) || (code >= 0x19 && code < 0x20);
}

static std::string spell_words(std::string_view text)
{
    std::string ret;
    for (size_t i = 0; i < text.size(); ++i)
    {
        if (!has_parameter(text[i]))
        {
            ret += text[i];
            continue;
        }
        const size_t word = i + 1 < text.size() ? size_t(uint8_t(text[i + 1])) - FIRST_WORD : SIZE_MAX;
        if (text[i] == WORD_CODE && word < original_words().size() && !original_words()[word].empty())
        {
            ret += original_words()[word];
        }
        else
        {
            ret += text.substr(i, 2);
        }
        ++i;
    }

    return ret;
}

static std::string spell_letters(std::string_view text)
{
    std::string ret;
    for (size_t i = 0; i < text.size(); ++i)
    {
        const uint8_t code = text[i];
        if (has_parameter(code))
        {
            ret += text.substr(i, 2);
            ++i;
        }
        else if (code >= FIRST_TWO_LETTERS)
        {
            ret.append((const char *)two_letters[code - FIRST_TWO_LETTERS], 2);
        }
        else
        {
            ret += text[i];
        }
    }

    return ret;
}

std::string ff8_text_layer::keep(std::string_view coded_text, bool has_links)
{
    const std::string words = spell_words(coded_text);
    if (!uses_japanese_font())
    {
        return words;
    }

    constexpr uint8_t ICON_CODE = 5, FIRST_BUTTON = 0x20, LAST_BUTTON = 0x2F, LINK_CODE = 0xB;
    const std::string text = spell_letters(words);
    std::string ret;
    for (size_t i = 0; i < text.size(); ++i)
    {
        const uint8_t code = text[i];
        if (has_parameter(code) && i + 1 < text.size())
        {
            uint8_t parameter = text[++i];
            // The Japanese mode takes the buttons of the texts for the ones of the Japanese game
            if (code == ICON_CODE && parameter >= FIRST_BUTTON && parameter <= LAST_BUTTON)
            {
                parameter = uint8_t(FIRST_BUTTON + ff8_engine_action_to_japanese(parameter - FIRST_BUTTON));
            }
            ret += char(code);
            ret += char(parameter);
            if (code == LINK_CODE && has_links && i + 1 < text.size())
            {
                ret += text[++i];
            }
            continue;
        }
        if (code >= SPACE)
        {
            ret += char(FF8_WESTERN_FONT);
        }
        ret += char(code);
    }

    return ret;
}

std::string ff8_japanese_capitals(std::string_view text)
{
    std::string ret = spell_letters(text);
    for (char &letter : ret)
    {
        const uint8_t code = letter;
        if (code >= FIRST_DIGIT && code < FIRST_DIGIT + 10)
        {
            letter = char(JAPANESE_DIGIT + code - FIRST_DIGIT);
        }
        else if (code >= FIRST_CAPITAL && code < FIRST_CAPITAL + LETTER_COUNT)
        {
            letter = char(JAPANESE_CAPITAL + code - FIRST_CAPITAL);
        }
        else if (code >= FIRST_SMALL && code < FIRST_SMALL + LETTER_COUNT)
        {
            letter = char(JAPANESE_CAPITAL + code - FIRST_SMALL);
        }
        else
        {
            letter = char(JAPANESE_SPACE);
        }
    }

    return ret;
}

std::string ff8_text_layer::keep_name(std::string_view text, size_t size)
{
    std::string ret = keep(text);
    if (ret.size() > size && uses_japanese_font())
    {
        // Too long with two bytes for each letter: the capitals and the digits of the Japanese font
        ret = ff8_japanese_capitals(spell_words(text));
    }
    ret.resize(std::min(ret.size(), size));

    return ret;
}

bool ff8_is_japanese(std::string_view texts)
{
    if (!uses_japanese_font())
    {
        return false;
    }

    // Nearly all the Japanese texts have letters of the other font pages (kanji). The others have few of the codes of the
    // western letters.
    constexpr uint8_t FIRST_PAGE = 0x19, LAST_PAGE = 0x1C, LAST_LETTER = FIRST_SMALL + LETTER_COUNT - 1;
    size_t pages = 0, letters = 0, others = 0;
    for (size_t i = 0; i < texts.size(); ++i)
    {
        const uint8_t code = texts[i];
        if (code >= FIRST_PAGE && code <= LAST_PAGE)
        {
            ++pages;
        }
        else if (code == SPACE || (code >= FIRST_CAPITAL && code <= LAST_LETTER))
        {
            ++letters;
        }
        else if (code > LAST_LETTER && code < FIRST_TWO_LETTERS)
        {
            ++others;
        }
        if (has_parameter(code))
        {
            ++i;
        }
    }

    return pages * 50 > texts.size() || others > letters;
}

static std::string comparable(std::string_view coded_text)
{
    std::string ret = spell_letters(spell_words(coded_text));
    ret.erase(ret.find_last_not_of(' ') + 1);

    return ret;
}

ff8_text_layer::ff8_text_layer(const char *name)
{
    if (!ff8_text_layer_enabled())
    {
        return;
    }

    for (uint32_t folder = 0; folder < FOLDER_COUNT; ++folder)
    {
        const std::vector<std::string> texts = read_texts(folder, name);
        ff8_text_list list;
        for (size_t i = 0; i < texts.size(); i += 2)
        {
            list.originals.push_back(comparable(texts[i]));
            list.translations.push_back(texts[i + 1]);
        }
        if (list.count() != 0)
        {
            lists_.push_back(std::move(list));
        }
    }
}

bool ff8_text_layer_enabled()
{
    return !original_words().empty();
}

const std::string *ff8_text_list::find(std::string_view text, uint32_t position) const
{
    if (position >= count() || originals[position].empty() || originals[position] != comparable(text))
    {
        return nullptr;
    }

    return &translations[position];
}

uint32_t ff8_text_layer::count() const
{
    uint32_t ret = 0;
    for (const ff8_text_list &list : lists_)
    {
        ret = std::max(ret, list.count());
    }

    return ret;
}

const std::string *ff8_text_layer::find(std::string_view text, uint32_t position) const
{
    for (const ff8_text_list &list : lists_)
    {
        if (const std::string *ret = list.find(text, position))
        {
            return ret;
        }
    }

    return nullptr;
}

std::string ff8_text_layer::text(uint32_t position) const
{
    for (const ff8_text_list &list : lists_)
    {
        if (position < list.count() && !list.translations[position].empty())
        {
            return list.translations[position];
        }
    }

    return {};
}

std::string ff8_text_layer::original(uint32_t position) const
{
    for (const ff8_text_list &list : lists_)
    {
        if (position < list.count() && !list.originals[position].empty())
        {
            return list.originals[position];
        }
    }

    return {};
}

std::string ff8_text_layer::added(uint32_t position) const
{
    for (const ff8_text_list &list : lists_)
    {
        if (position < list.count() && list.originals[position].empty() && !list.translations[position].empty())
        {
            return list.translations[position];
        }
    }

    return {};
}

// ---- New Game names ------------------------------------------------------

constexpr uint32_t NEW_GAME_EXE_NAMES = 5;
constexpr uint32_t DEFAULT_NAME_COUNT = G_FORCE_NUM + NEW_GAME_EXE_NAMES;
constexpr const char *NEW_GAME_NAMES = "new_game_names";
static void forget_loaded_names();

// The names of the original game, then the default ones of other western languages when the file has them: they can be in
// the save files.
static const std::string *find_default_name(const ff8_text_layer &names, const std::string &text, uint32_t position)
{
    for (uint32_t first = 0; first + position < names.count(); first += DEFAULT_NAME_COUNT)
    {
        if (const std::string *ret = names.find(text, first + position))
        {
            return ret;
        }
    }

    return nullptr;
}

void ff8_translate_name(uint8_t (&name)[12], uint32_t position, const ff8_text_layer &names, const char *source)
{
    const std::string *text = find_default_name(names, source, position);
    std::string value = text != nullptr ? *text : ff8_text_layer::keep_name(source, sizeof(name) - 1);
    value.resize(sizeof(name) - 1);
    memcpy(name, value.c_str(), sizeof(name));
}

// After init.out is read in the savemap
static int __cdecl new_game()
{
    int ret = ff8_externals.new_game_sub_56DA10();
    forget_loaded_names();
    ff8_text_layer names(NEW_GAME_NAMES);
    if (names.count() > 0)
    {
        for (uint32_t i = 0; i < G_FORCE_NUM; ++i)
        {
            const std::string current((const char *)ff8_externals.savemap->gfs[i].name, strnlen((const char *)ff8_externals.savemap->gfs[i].name, sizeof(ff8_externals.savemap->gfs[i].name)));
            ff8_translate_name(ff8_externals.savemap->gfs[i].name, i, names, current.c_str());
        }
    }

    return ret;
}

// The English EXE then copies these names from its own strings. The others take them from mngrp.bin.
template <uint32_t Name> static void __cdecl copy_exe_name(char *destination, const char *source)
{
    ff8_translate_name(*(uint8_t (*)[12])destination, G_FORCE_NUM + Name, ff8_text_layer(NEW_GAME_NAMES), source);
}

// ---- Names of the save data in the Japanese mode -------------------------

// The save files keep the names with the codes of the western games, to work in all the languages. The names are only
// Japanese while the game runs, unless the player wrote one with Japanese letters: all the names of the file are then
// Japanese.
using save_name = uint8_t[12];

struct saved_name
{
    save_name *name;
    uint32_t position; // In new_game_names.msd
};

static std::string name_text(const save_name &name)
{
    return std::string((const char *)name, strnlen((const char *)name, sizeof(name)));
}

static void write_name(save_name &name, std::string text)
{
    text.resize(sizeof(name) - 1);
    memcpy(name, text.c_str(), sizeof(name));
}

static const ff8_text_layer &save_names()
{
    static const ff8_text_layer names(NEW_GAME_NAMES);
    return names;
}

static bool translates_save_names()
{
    return uses_japanese_font() && save_names().count() >= DEFAULT_NAME_COUNT && save_names().count() % DEFAULT_NAME_COUNT == 0;
}

static std::vector<saved_name> header_names(savemap_ff8_header &header)
{
    return {{&header.squall_name, G_FORCE_NUM}, {&header.rinoa_name, G_FORCE_NUM + 1}, {&header.angelo_name, G_FORCE_NUM + 2}, {&header.boko_name, G_FORCE_NUM + 3}};
}

static std::vector<saved_name> savemap_names()
{
    std::vector<saved_name> ret = header_names(ff8_externals.savemap->header);
    for (uint32_t i = 0; i < G_FORCE_NUM; ++i)
    {
        ret.push_back({&ff8_externals.savemap->gfs[i].name, i});
    }
    ret.push_back({&ff8_externals.savemap->griever_name, G_FORCE_NUM + 4});

    return ret;
}

// Most of the names are the default ones
static bool are_western(const std::vector<saved_name> &names)
{
    uint32_t originals = 0, translations = 0;
    std::string all;
    for (const saved_name &saved : names)
    {
        const std::string text = name_text(*saved.name);
        originals += find_default_name(save_names(), text, saved.position) != nullptr;
        translations += text == save_names().text(saved.position);
        all += text;
    }

    return originals != translations ? originals > translations : !ff8_is_japanese(all);
}

// First default name of the language of the loaded file: the one with the most names in common
static uint32_t saved_language = 0;

static uint32_t find_saved_language(const std::vector<saved_name> &names)
{
    uint32_t ret = 0, most = 0;
    for (uint32_t first = 0; first < save_names().count(); first += DEFAULT_NAME_COUNT)
    {
        const uint32_t count = std::count_if(names.begin(), names.end(), [first](const saved_name &saved) { return name_text(*saved.name) == save_names().original(first + saved.position); });
        if (count > most)
        {
            most = count;
            ret = first;
        }
    }

    return ret;
}

// The western codes of a name, false when it has Japanese letters
static bool to_western(const std::string &text, uint32_t position, std::string &western)
{
    if (text == save_names().text(position))
    {
        western = save_names().original(saved_language + position);
        return true;
    }

    western.clear();
    for (size_t i = 0; i < text.size(); ++i)
    {
        const uint8_t code = text[i];
        if (code == FF8_WESTERN_FONT && i + 1 < text.size())
        {
            western += text[++i];
        }
        else if (code == JAPANESE_SPACE)
        {
            western += char(SPACE);
        }
        else if (code >= JAPANESE_DIGIT && code < JAPANESE_DIGIT + 10)
        {
            western += char(FIRST_DIGIT + code - JAPANESE_DIGIT);
        }
        else if (code >= JAPANESE_CAPITAL && code < JAPANESE_CAPITAL + LETTER_COUNT)
        {
            western += char(FIRST_CAPITAL + code - JAPANESE_CAPITAL);
        }
        else
        {
            return false;
        }
    }

    return true;
}

// The names of the loaded file, to write the same ones again: a long one loses its small letters in the Japanese mode.
struct loaded_name
{
    std::string western, japanese;
};
static std::vector<loaded_name> loaded_names;

static void forget_loaded_names()
{
    loaded_names.clear();
    saved_language = 0;
}

static void __cdecl load_save(const void *source, void *destination, uint32_t size)
{
    ff8_externals.load_save_sub_49A7B0(source, destination, size);
    if (!translates_save_names())
    {
        return;
    }

    const std::vector<saved_name> names = savemap_names();
    forget_loaded_names();
    if (!are_western(names))
    {
        return;
    }
    saved_language = find_saved_language(names);
    for (const saved_name &saved : names)
    {
        const std::string western = name_text(*saved.name);
        ff8_translate_name(*saved.name, saved.position, save_names(), western.c_str());
        loaded_names.push_back({western, name_text(*saved.name)});
    }
}

static int __cdecl save_image(int slot, uint8_t *image)
{
    if (!translates_save_names())
    {
        return ff8_externals.create_save_image_sub_4E2EF0(slot, image);
    }

    const std::vector<saved_name> names = savemap_names();
    std::vector<std::string> japanese(names.size()), western(names.size());
    for (size_t i = 0; i < names.size(); ++i)
    {
        japanese[i] = name_text(*names[i].name);
        if (i < loaded_names.size() && loaded_names[i].japanese == japanese[i])
        {
            western[i] = loaded_names[i].western;
        }
        else if (!to_western(japanese[i], names[i].position, western[i]))
        {
            return ff8_externals.create_save_image_sub_4E2EF0(slot, image);
        }
    }

    for (size_t i = 0; i < names.size(); ++i)
    {
        write_name(*names[i].name, western[i]);
    }
    const int ret = ff8_externals.create_save_image_sub_4E2EF0(slot, image);
    for (size_t i = 0; i < names.size(); ++i)
    {
        write_name(*names[i].name, japanese[i]);
    }

    return ret;
}

// The list of the files shows the names too
static int __cdecl draw_save_entry(uint8_t *menu, int a2, int a3, int x, int y, int entry)
{
    const auto original = (int (*)(uint8_t *, int, int, int, int, int))ff8_externals.render_save_entry_sub_4E6020;
    if (!translates_save_names())
    {
        return original(menu, a2, a3, x, y, entry);
    }

    // The menu keeps the start of the save data of each file
    constexpr uint32_t ENTRIES = 135168, ENTRY_SIZE = 128;
    uint8_t *data = *ff8_externals.menu_save_data_off_B86D30 + ENTRIES + ENTRY_SIZE * entry;
    savemap_ff8_header &header = *(savemap_ff8_header *)(data + offsetof(savemap_ff8, header));
    const savemap_ff8_header saved_header = header;
    const std::vector<saved_name> names = header_names(header);
    if (are_western(names))
    {
        for (const saved_name &saved : names)
        {
            ff8_translate_name(*saved.name, saved.position, save_names(), name_text(*saved.name).c_str());
        }
    }
    const int ret = original(menu, a2, a3, x, y, entry);
    header = saved_header;

    return ret;
}

void ff8_text_layer_init()
{
    if (!ff8_text_layer_enabled())
    {
        return;
    }

    replace_call(ff8_externals.main_menu_controller + 0x1E8E, (void *)load_save);
    replace_call(ff8_externals.main_menu_controller + 0xB20, (void *)save_image);
    replace_call(ff8_externals.main_menu_controller + 0xB81, (void *)save_image);
    replace_call(ff8_externals.main_menu_render_sub_4E5550 + 0x528, (void *)draw_save_entry);
    replace_call(ff8_externals.main_menu_render_sub_4E5550 + 0x56A, (void *)draw_save_entry);
    replace_call(ff8_externals.main_menu_controller + 0x1371, (void *)new_game);
    void *copies[NEW_GAME_EXE_NAMES] = {(void *)copy_exe_name<0>, (void *)copy_exe_name<1>, (void *)copy_exe_name<2>, (void *)copy_exe_name<3>, (void *)copy_exe_name<4>};
    for (uint32_t i = 0; i < NEW_GAME_EXE_NAMES; ++i)
    {
        replace_call(ff8_externals.main_menu_controller + 0x1385 + 0xF * i, copies[i]);
    }
}
