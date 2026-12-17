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
#include <map>

#include "../cfg.h"
#include "../common.h"
#include "../globals.h"
#include "../log.h"
#include "../patch.h"
#include "../saveload.h"
#include "../utils.h"
#include "file.h"
#include "input.h"
#include "kernel.h"

FF8TextLayer ff8TextLayer;

// ---- Reading and writing the data of a file -------------------------------

namespace
{
template <typename T> T read(std::string_view data, size_t offset)
{
    T value{};
    if (offset + sizeof(T) <= data.size())
    {
        memcpy(&value, data.data() + offset, sizeof(T));
    }

    return value;
}

template <typename T> void write(std::string &data, size_t offset, T value)
{
    memcpy(data.data() + offset, &value, sizeof(T));
}

std::optional<std::string_view> text_at(std::string_view data, size_t offset)
{
    const size_t end = offset < data.size() ? data.find('\0', offset) : std::string_view::npos;
    if (end == std::string_view::npos)
    {
        return std::nullopt;
    }

    return data.substr(offset, end - offset);
}

void align(std::string &data)
{
    data.resize((data.size() + 3) / 4 * 4);
}

// Texts written once each, at the end of the data
class TextWriter
{
  public:
    explicit TextWriter(std::string &data) : data_(data)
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

uint64_t checksum(std::string_view data)
{
    uint64_t ret = 0xCBF29CE484222325; // FNV-1a
    for (const char value : data)
    {
        ret = (ret ^ uint8_t(value)) * 0x100000001B3;
    }

    return ret;
}

std::string lower_base_name(const char *filename)
{
    std::string ret(filename);
    ret.erase(0, ret.find_last_of("\\/:") + 1);
    std::transform(ret.begin(), ret.end(), ret.begin(), [](unsigned char c) { return char(tolower(c)); });

    return ret;
}

// The same path with another end
std::string with_end(const char *filename, size_t removed_size, const char *end)
{
    const std::string path(filename);

    return path.substr(0, path.size() - removed_size) + end;
}
} // namespace

// ---- Files of direct/text ---------------------------------------------------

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

// The file of the first folder that has it
static bool read_text_file(const char *name, std::string &data)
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

// ---- Codes of the texts -----------------------------------------------------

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

// A text can also have words of a list, namedic.bin, which is not the same one in each language. text/namedic.msd has the
// original words: it is needed to compare any text, so nothing is translated without it.
constexpr uint8_t WORD_CODE = 0x0E;
constexpr uint8_t FIRST_WORD = 0x20;

static bool uses_japanese_font()
{
    return game_language == GAME_LANGUAGE_JP && !JP_VERSION;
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

// A text that is not translated, with its words spelled out: it uses the original word list. In the Information menu, a link
// has two bytes after its code.
static std::string keep_text(std::string_view coded_text, bool has_links = false)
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
            ret += char(FF8TextLayer::WESTERN_FONT);
        }
        ret += char(code);
    }

    return ret;
}

// The same for a name of at most `size` bytes
static std::string keep_name(std::string_view text, size_t size)
{
    std::string ret = keep_text(text);
    if (ret.size() > size && uses_japanese_font())
    {
        // Too long with two bytes for each letter: the capitals and the digits of the Japanese font
        ret = FF8TextLayer::toJapaneseCapitals(spell_words(text));
    }
    ret.resize(std::min(ret.size(), size));

    return ret;
}

std::string FF8TextLayer::toJapaneseCapitals(std::string_view text)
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

// Whether texts of the Japanese mode are already Japanese ones
static bool is_japanese(std::string_view texts)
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

bool FF8TextLayer::isEnabled() const
{
    return !original_words().empty();
}

// ---- Translations of a file ---------------------------------------------------

FF8TextLayer::Translations::Translations(const char *name)
{
    if (!ff8TextLayer.isEnabled())
    {
        return;
    }

    for (uint32_t folder = 0; folder < FOLDER_COUNT; ++folder)
    {
        const std::vector<std::string> texts = read_texts(folder, name);
        List list;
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

const std::string *FF8TextLayer::Translations::List::find(std::string_view text, uint32_t position) const
{
    if (position >= count() || originals[position].empty() || originals[position] != comparable(text))
    {
        return nullptr;
    }

    return &translations[position];
}

uint32_t FF8TextLayer::Translations::count() const
{
    uint32_t ret = 0;
    for (const List &list : lists_)
    {
        ret = std::max(ret, list.count());
    }

    return ret;
}

const std::string *FF8TextLayer::Translations::find(std::string_view text, uint32_t position) const
{
    for (const List &list : lists_)
    {
        if (const std::string *ret = list.find(text, position))
        {
            return ret;
        }
    }

    return nullptr;
}

std::string FF8TextLayer::Translations::apply(std::string_view text, uint32_t position, bool has_links) const
{
    if (text.empty())
    {
        return added(position);
    }
    const std::string *translation = find(text, position);

    return translation != nullptr ? *translation : keep_text(text, has_links);
}

std::string FF8TextLayer::Translations::text(uint32_t position) const
{
    for (const List &list : lists_)
    {
        if (position < list.count() && !list.translations[position].empty())
        {
            return list.translations[position];
        }
    }

    return {};
}

std::string FF8TextLayer::Translations::original(uint32_t position) const
{
    for (const List &list : lists_)
    {
        if (position < list.count() && !list.originals[position].empty())
        {
            return list.originals[position];
        }
    }

    return {};
}

std::string FF8TextLayer::Translations::added(uint32_t position) const
{
    for (const List &list : lists_)
    {
        if (position < list.count() && list.originals[position].empty() && !list.translations[position].empty())
        {
            return list.translations[position];
        }
    }

    return {};
}

// ---- Default names ------------------------------------------------------------

// text/new_game_names.msd: the 16 GF names, then the 5 names the EXE copies
constexpr uint32_t NEW_GAME_EXE_NAMES = 5;
constexpr uint32_t DEFAULT_NAME_COUNT = G_FORCE_NUM + NEW_GAME_EXE_NAMES;
constexpr const char *NEW_GAME_NAMES = "new_game_names";

using save_name = uint8_t[12];

// The names of the original game, then the default ones of other western languages when the file has them: they can be in
// the save files.
static const std::string *find_default_name(const FF8TextLayer::Translations &names, const std::string &text, uint32_t position)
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

static std::string name_text(const save_name &name)
{
    return std::string((const char *)name, strnlen((const char *)name, sizeof(name)));
}

static void write_name(save_name &name, std::string text)
{
    text.resize(sizeof(name) - 1);
    memcpy(name, text.c_str(), sizeof(name));
}

static void translate_name(save_name &name, uint32_t position, const FF8TextLayer::Translations &names, const std::string &source)
{
    const std::string *text = find_default_name(names, source, position);
    write_name(name, text != nullptr ? *text : keep_name(source, sizeof(name) - 1));
}

// ---- Texts with 32-bit offsets: .msd files, world map -------------------------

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

static std::string translate_msd(std::string_view data, const FF8TextLayer::Translations &translations)
{
    const uint32_t count = msd_count(data);
    if (count == 0 || is_japanese(data.substr(count * sizeof(uint32_t))))
    {
        return std::string(data);
    }

    std::string ret(count * sizeof(uint32_t), '\0');
    TextWriter texts(ret);
    for (uint32_t i = 0; i < count; ++i)
    {
        // The last texts can be at the end of the file, or without their final 0
        std::string_view text = data.substr(std::min(size_t(read<uint32_t>(data, i * sizeof(uint32_t))), data.size()));
        text = text.substr(0, text.find('\0'));
        const uint32_t offset = texts.add(translations.apply(text, i));
        write(ret, i * sizeof(uint32_t), offset);
    }

    return ret;
}

// Section of wmsetus.obj: the list ends with 0
static std::string translate_world_section(std::string_view data, const FF8TextLayer::Translations &translations)
{
    std::vector<std::string> texts;
    for (uint32_t i = 0; uint32_t offset = read<uint32_t>(data, i * sizeof(uint32_t)); ++i)
    {
        const auto text = text_at(data, offset);
        if (!text)
        {
            return std::string(data);
        }
        texts.push_back(translations.apply(*text, i));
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
        const FF8TextLayer::Translations translations(name);
        const uint32_t start = read<uint32_t>(ret, section * sizeof(uint32_t));
        const uint32_t end = read<uint32_t>(ret, (section + 1) * sizeof(uint32_t));
        if (start >= end || end > ret.size())
        {
            continue;
        }
        const std::string translated = translate_world_section(std::string_view(ret).substr(start, end - start), translations);
        ret.replace(start, end - start, translated);
        for (uint32_t i = section + 1; i < SECTION_COUNT; ++i)
        {
            write(ret, i * sizeof(uint32_t), uint32_t(read<uint32_t>(ret, i * sizeof(uint32_t)) + translated.size() - (end - start)));
        }
    }

    return ret;
}

// ---- Rooms --------------------------------------------------------------------

constexpr uint32_t WINDOW_PARAMETER_COUNT = 8;

namespace
{
// text/field/<room>.win: how the language changes the parameters of the instructions showing a text (the place of
// the window, the lines to choose). The last parameter pushed is the first one.
struct WindowChange
{
    uint16_t opcode;
    uint16_t count;
    int16_t original[WINDOW_PARAMETER_COUNT];
    int16_t translated[WINDOW_PARAMETER_COUNT];
};

// text/room/<room>.org: the checksums of the original room, when the script of the language is another one. The language
// has the whole room, which is used as long as no mod changed the original one.
struct OriginalRoom
{
    uint64_t script;
    uint64_t texts;
};
} // namespace

static bool shows_text(uint32_t opcode)
{
    constexpr uint32_t opcodes[] = {0x46, 0x47, 0x4A, 0x64, 0x65, 0x6F, 0x116}; // MES, MESW, ASK, AMES, AMESW, AASK, RAMESW

    return std::find(std::begin(opcodes), std::end(opcodes), opcode) != std::end(opcodes);
}

static void translate_windows(std::string &data, std::string_view file)
{
    constexpr uint32_t PUSH_CONSTANT = 7;
    std::vector<WindowChange> changes(file.size() / sizeof(WindowChange));
    memcpy(changes.data(), file.data(), changes.size() * sizeof(WindowChange));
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

bool FF8TextLayer::isOriginalRoom(const std::string &room, const char *textsFilename, std::string_view texts)
{
    std::string file;
    if (!read_text_file(("room/" + room + ".org").c_str(), file) || file.size() != sizeof(OriginalRoom))
    {
        return false;
    }

    const OriginalRoom original = read<OriginalRoom>(file, 0);
    std::vector<char> script(0x100000);
    const int size = readOriginalFile(with_end(textsFilename, 4, ".jsm").c_str(), script.data());

    return size > 0 && checksum(texts) == original.texts && checksum(std::string_view(script.data(), size)) == original.script;
}

std::string FF8TextLayer::translateRoomTexts(const std::string &room, const char *filename, std::string_view data)
{
    wholeRoom.clear();
    std::string ret;
    if (isOriginalRoom(room, filename, data) && read_text_file(("room/" + room + ".msd").c_str(), ret) && read_text_file(("room/" + room + ".jsm").c_str(), wholeRoomScript))
    {
        wholeRoom = room;
        return ret;
    }

    return translate_msd(data, Translations(("field/" + room).c_str()));
}

std::string FF8TextLayer::translateRoomScript(const std::string &room, std::string_view data)
{
    if (wholeRoom == room)
    {
        return wholeRoomScript;
    }

    std::string ret(data), changes;
    if (read_text_file(("field/" + room + ".win").c_str(), changes))
    {
        translate_windows(ret, changes);
    }

    return ret;
}

// ---- Menu files ---------------------------------------------------------------

// mmag.bin and mmag2.bin: the pages of the magazines and of the tutorials, whose texts are not at the same place in each
// language. The translation has the original pages, then the pages of the language.
static std::string translate_pages(const std::string &name, std::string_view data)
{
    constexpr uint32_t RECORD_SIZE = 68;
    std::string ret(data), pages;
    if (!read_text_file(name.c_str(), pages))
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
std::optional<std::string> FF8TextLayer::translateAngeloMoves(const char *filename)
{
    constexpr uint32_t RECORD_SIZE = 8, TEXT_COUNT = 2, FILE_SIZE_MAX = 0x10000;
    const std::string records_filename = with_end(filename, 4, ".bin"), texts_filename = with_end(filename, 4, ".msg");
    if (ff8_fs_is_localized_file(records_filename.c_str()) || ff8_fs_is_localized_file(texts_filename.c_str()))
    {
        return std::nullopt;
    }

    std::string records(FILE_SIZE_MAX, '\0'), source(FILE_SIZE_MAX, '\0'), translated;
    records.resize(std::max(readOriginalFile(records_filename.c_str(), records.data()), 0));
    source.resize(std::max(readOriginalFile(texts_filename.c_str(), source.data()), 0));
    const Translations translations("pet_exp");
    TextWriter texts(translated);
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
            write(records, field, uint16_t(texts.add(translations.apply(*text, i * TEXT_COUNT + j))));
        }
    }

    return lower_base_name(filename).ends_with(".bin") ? records : translated;
}

// The files the menus keep in memory
std::string FF8TextLayer::translateMenuFile(const char *filename, const std::string &data)
{
    const std::string name = lower_base_name(filename);
    if (name == "mmag.bin" || name == "mmag2.bin")
    {
        return translate_pages(name, data);
    }
    if (name == "pet_exp.bin" || name == "pet_exp.msg")
    {
        return translateAngeloMoves(filename).value_or(data);
    }

    return data;
}

// ---- mngrp.bin ----------------------------------------------------------------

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

// The number of texts, then their 16-bit offsets, 0 = no text. A SeeD test has its answer in a byte before each text.
// `position` is the one of the first text in the translation, it goes on from one table to the next.
static std::optional<std::string> translate_table(std::string_view data, const FF8TextLayer::Translations &translations, uint32_t &position, uint32_t prefix_size, bool can_add)
{
    const uint32_t old_count = read<uint16_t>(data, 0);
    if (data.size() < (old_count + 1) * sizeof(uint16_t))
    {
        return std::nullopt;
    }
    const uint32_t count = can_add ? std::max(old_count, translations.count()) : old_count;

    std::string ret((count + 1) * sizeof(uint16_t), '\0');
    write(ret, 0, uint16_t(count));
    TextWriter texts(ret);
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
            const std::string translated = translations.apply(*text, position + i);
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
            const std::string text = translations.added(position + i);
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
static std::optional<std::string> translate_tkmnmes(std::string_view data, const FF8TextLayer::Translations &translations)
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
        const auto table = translate_table(data.substr(offset), translations, position, 0, false);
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

static std::string slot_file_name(uint32_t slot)
{
    char name[16];
    snprintf(name, sizeof(name), "mngrp/%03u", slot);

    return name;
}

// The pages of the Information menu: three links, the size, the title and the text
static void translate_information(std::map<uint32_t, std::string> &slots)
{
    const FF8TextLayer::Translations translations("mngrp/information");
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
        for (const std::string &translated : {translations.apply(*title, 2 * i), translations.apply(*text, 2 * i + 1, true)})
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
static void translate_refine(std::string &records, std::string &source, const FF8TextLayer::Translations &translations)
{
    constexpr uint32_t RECORD_SIZE = 8;
    std::string new_records = records, ret;
    TextWriter texts(ret);
    for (uint32_t i = 0; (i + 1) * RECORD_SIZE <= records.size(); ++i)
    {
        const auto text = text_at(source, read<uint16_t>(records, i * RECORD_SIZE));
        const uint32_t offset = text ? texts.add(translations.apply(*text, i)) : 0x10000;
        if (offset > 0xFFFF)
        {
            return;
        }
        write(new_records, i * RECORD_SIZE, uint16_t(offset));
    }
    records = new_records;
    source = ret;
}

namespace
{
// text/mngrp/slots.org: the checksums of the original slots, when the language has really other ones: the places of the
// pictures, the steps of a tutorial. Its slots are used as long as no mod changed the original ones of the same group.
struct OriginalSlot
{
    uint32_t slot;
    uint32_t group;
    uint64_t checksum;
};
} // namespace

static std::vector<uint32_t> use_whole_slots(std::map<uint32_t, std::string> &slots)
{
    std::string file;
    read_text_file("mngrp/slots.org", file);
    std::map<uint32_t, std::map<uint32_t, std::string>> groups;
    std::vector<uint32_t> changed_groups, ret;
    for (size_t i = 0; i + sizeof(OriginalSlot) <= file.size(); i += sizeof(OriginalSlot))
    {
        const OriginalSlot original = read<OriginalSlot>(file, i);
        std::string &translated = groups[original.group][original.slot];
        if (!slots.contains(original.slot) || checksum(slots[original.slot]) != original.checksum || !read_text_file((slot_file_name(original.slot) + ".bin").c_str(), translated))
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
    const FF8TextLayer::Translations names(slot_file_name(TUTORIAL_GFS[0]).c_str());
    if (names.count() == 0 || data.size() < G_FORCE_NUM * sizeof(savemap_ff8_gf))
    {
        return;
    }

    for (uint32_t i = 0; i < G_FORCE_NUM; ++i)
    {
        auto &name = ((savemap_ff8_gf *)data.data())[i].name;
        translate_name(name, i, names, name_text(name));
    }
}

// mngrphd.bin has the offset and the size of each slot of mngrp.bin
static void translate_mngrp(std::string &header, std::string &data)
{
    std::map<uint32_t, std::string> slots;
    for (uint32_t i = 0; i < MNGRP_SLOT_COUNT; ++i)
    {
        // An odd offset is one more than the real one. The even ones are compressed slots, which the PC files do not have.
        const uint32_t offset = read<uint32_t>(header, 8 * i);
        const uint32_t size = read<uint32_t>(header, 8 * i + sizeof(uint32_t));
        if ((offset & 1) != 0 && size != 0 && offset - 1 < data.size() && size <= data.size() - (offset - 1))
        {
            slots[i] = data.substr(offset - 1, size);
        }
    }

    const std::vector<uint32_t> whole_slots = use_whole_slots(slots);
    for (auto &[slot, slot_data] : slots)
    {
        if (std::find(whole_slots.begin(), whole_slots.end(), slot) != whole_slots.end())
        {
            continue;
        }
        if (std::find(std::begin(TUTORIAL_GFS), std::end(TUTORIAL_GFS), slot) != std::end(TUTORIAL_GFS))
        {
            translate_tutorial_gfs(slot_data);
        }
        const bool menu_texts = slot <= MENU_TEXTS_LAST;
        const bool seed_test = slot >= SEED_TEST_FIRST && slot <= SEED_TEST_LAST;
        if (!menu_texts && !seed_test && std::find(std::begin(TEXT_TABLES), std::end(TEXT_TABLES), slot) == std::end(TEXT_TABLES))
        {
            continue;
        }
        const FF8TextLayer::Translations translations(slot_file_name(slot).c_str());
        uint32_t position = 0;
        const auto translated = menu_texts ? translate_tkmnmes(slot_data, translations) : translate_table(slot_data, translations, position, seed_test ? 1 : 0, !seed_test);
        if (translated && (slot != 0 || translated->size() <= MENU_TEXTS_1_SIZE))
        {
            slot_data = *translated;
        }
        else
        {
            ffnx_warning("Text layer: the slot %u of mngrp.bin is not translated.\n", slot);
        }
    }
    translate_information(slots);
    for (uint32_t i = 0; i < REFINE_SLOT_COUNT; ++i)
    {
        translate_refine(slots[REFINE_DATA_FIRST + i], slots[REFINE_TEXTS_FIRST + i], FF8TextLayer::Translations(slot_file_name(REFINE_TEXTS_FIRST + i).c_str()));
    }

    data.clear();
    for (const auto &[slot, slot_data] : slots)
    {
        write(header, 8 * slot, uint32_t(data.size() + 1));
        write(header, 8 * slot + sizeof(uint32_t), uint32_t(slot_data.size()));
        data += slot_data;
        data.resize((data.size() + 1) / 2 * 2); // the offsets stay odd
    }
}

void FF8TextLayer::loadMngrp(const char *headerFilename)
{
    if (mngrpLoaded)
    {
        return;
    }
    mngrpLoaded = true;

    const std::string filename = with_end(headerFilename, strlen("mngrphd.bin"), "mngrp.bin");
    if (ff8_fs_is_localized_file(filename.c_str()))
    {
        return;
    }

    constexpr uint32_t HEADER_SIZE = 8 * MNGRP_SLOT_COUNT, MAX_SIZE = 0x4000000;
    std::vector<char> header(0x100000);
    if (readOriginalFile(headerFilename, header.data()) != HEADER_SIZE)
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
    mngrpHeader.assign(header.data(), HEADER_SIZE);
    mngrpData.resize(size_t(size));
    readOriginalFileRange(filename.c_str(), 0, int(size), mngrpData.data());
    translate_mngrp(mngrpHeader, mngrpData);
}

// ---- Files read by the game ---------------------------------------------------

int FF8TextLayer::readOriginalFile(const char *filename, void *destination)
{
    unreplace_function(readFileReplaceId);
    const int ret = int(ff8_externals.sm_pc_read(const_cast<char *>(filename), destination));
    rereplace_function(readFileReplaceId);

    return ret;
}

int FF8TextLayer::readOriginalFileRange(const char *filename, int offset, int size, void *destination)
{
    unreplace_function(readFileRangeReplaceId);
    const int ret = ff8_externals.sm_pc_read_range_sub_52D670(filename, offset, size, destination);
    rereplace_function(readFileRangeReplaceId);

    return ret;
}

// The game reads most files whole with this function
int __cdecl FF8TextLayer::onReadFile(const char *filename, void *destination)
{
    FF8TextLayer &self = ff8TextLayer;
    const std::string name = lower_base_name(filename);
    if (name == "mngrphd.bin")
    {
        self.loadMngrp(filename);
        if (!self.mngrpHeader.empty())
        {
            memcpy(destination, self.mngrpHeader.data(), self.mngrpHeader.size());
            return int(self.mngrpHeader.size());
        }
    }

    const int size = self.readOriginalFile(filename, destination);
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
        translated = self.translateRoomTexts(stem, filename, data);
    }
    else if (name.ends_with(".jsm"))
    {
        translated = self.translateRoomScript(stem, data);
    }
    else if (name == "wmsetus.obj")
    {
        translated = translate_world(data);
    }
    else
    {
        translated = self.translateMenuFile(filename, data);
    }
    memcpy(destination, translated.data(), translated.size());

    return int(translated.size());
}

// The game reads the slots of mngrp.bin with this function
int __cdecl FF8TextLayer::onReadFileRange(const char *filename, int offset, int size, void *destination)
{
    FF8TextLayer &self = ff8TextLayer;
    if (!self.mngrpHeader.empty() && lower_base_name(filename) == "mngrp.bin")
    {
        if (offset >= 0 && size >= 0 && size_t(offset) + size <= self.mngrpData.size())
        {
            memcpy(destination, self.mngrpData.data() + offset, size);
            return 0;
        }
        ffnx_warning("Text layer: 0x%X bytes at 0x%X are outside mngrp.bin.\n", size, offset);
    }

    return self.readOriginalFileRange(filename, offset, size, destination);
}

// The game allocates a buffer of the size of the file, and reads the file again in it later
int __cdecl FF8TextLayer::onLoadMenuFile(void **destination, const char *filename)
{
    const int size = ff8_externals.open_file_menu_sub_4B9530(destination, const_cast<char *>(filename));
    if (size <= 0 || *destination == nullptr || ff8_fs_is_localized_file(filename))
    {
        return size;
    }

    const std::string translated = ff8TextLayer.translateMenuFile(filename, std::string((const char *)*destination, size));
    if (translated.size() > size_t(size))
    {
        external_free(*destination);
        *destination = external_malloc(translated.size());
    }
    memcpy(*destination, translated.data(), translated.size());

    return int(translated.size());
}

// ---- kernel.bin ---------------------------------------------------------------

namespace
{
// Data sections whose records start with offsets in a text section: the name, then the description
struct KernelTexts
{
    ff8_kernel_section data;
    ff8_kernel_section text;
    uint32_t fields;
};

constexpr KernelTexts kernel_texts[] = {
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
} // namespace

uint32_t FF8TextLayer::translateKernel(char *data, uint32_t size, uint32_t capacity)
{
    constexpr uint16_t NO_TEXT = 0xFFFF;
    const ff8_kernel_file file(data, size);
    if (!isEnabled() || !file.valid())
    {
        return size;
    }

    const Translations translations("kernel");

    const uint32_t text_start = file.header().section_offsets[uint32_t(kernel_texts[0].text)];
    if (is_japanese(std::string_view(data, size).substr(text_start)))
    {
        return size;
    }
    std::string image(data, text_start);
    std::vector<uint32_t> offsets(std::begin(file.header().section_offsets), std::end(file.header().section_offsets));
    uint32_t translated = 0, kept = 0, first = 0, original_first = 0, text_count = 0;

    for (const KernelTexts &section : kernel_texts)
    {
        text_count += uint32_t(file.bytes(section.data).size()) / ff8_kernel_record_size(section.data) * section.fields;
    }

    for (const KernelTexts &section : kernel_texts)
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
            for (const Translations::List &list : translations.lists())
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
                text = keep_text(text);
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
    for (const Translations::List &list : translations.lists())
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

// ---- Monster files ------------------------------------------------------------

// The number of parts, then the offsets of the AI, of the list of texts (16-bit offsets) and of the texts
static std::string translate_battle_scripts(const std::string &data, const FF8TextLayer::Translations &translations)
{
    const uint32_t list = read<uint32_t>(data, 8);
    const uint32_t texts_start = read<uint32_t>(data, 12);
    if (list >= texts_start || texts_start > data.size())
    {
        return data;
    }

    std::string ret = data.substr(0, texts_start), texts;
    TextWriter writer(texts);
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
        write(ret, entry, uint16_t(writer.add(translations.apply(*text, i + 1))));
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

void FF8TextLayer::translateBattleFile(const char *filename, uint8_t *data)
{
    constexpr uint32_t SECTION_COUNT = 11, HEADER_SIZE = (SECTION_COUNT + 2) * sizeof(uint32_t), MAX_SIZE = 0x100000, INFORMATION = 6, SCRIPTS = 7, NAME_SIZE = 24;
    if (!isEnabled())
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
    const Translations translations(("battle/" + name.substr(0, name.size() - 4)).c_str());
    const std::string file((const char *)data, header[SECTION_COUNT + 1]);
    std::string ret = file.substr(0, HEADER_SIZE);
    for (uint32_t i = 0; i < SECTION_COUNT; ++i)
    {
        const uint32_t start = read<uint32_t>(file, (i + 1) * sizeof(uint32_t));
        std::string section = file.substr(start, read<uint32_t>(file, (i + 2) * sizeof(uint32_t)) - start);
        if (i == INFORMATION && section.size() >= NAME_SIZE && !is_localized_section(path, i))
        {
            const std::string original = section.substr(0, strnlen(section.data(), NAME_SIZE));
            const std::string *text = translations.find(original, 0);
            std::string translated = text != nullptr ? *text : keep_name(original, NAME_SIZE - 1);
            translated.resize(NAME_SIZE);
            section.replace(0, NAME_SIZE, translated);
        }
        else if (i == SCRIPTS && !is_localized_section(path, i))
        {
            section = translate_battle_scripts(section, translations);
        }
        write(ret, (i + 1) * sizeof(uint32_t), uint32_t(ret.size()));
        ret += section;
    }
    write(ret, (SECTION_COUNT + 1) * sizeof(uint32_t), uint32_t(ret.size()));
    memcpy(data, ret.data(), ret.size());
}

// ---- EXE ----------------------------------------------------------------------

uint8_t *FF8TextLayer::translateExeTexts(const char *name, uint8_t *data, int &size)
{
    const Translations translations(name);
    if (!isEnabled() || (data == nullptr && translations.count() == 0))
    {
        return data;
    }

    std::string translated;
    if (data != nullptr)
    {
        translated = translate_msd(std::string_view((const char *)data, size), translations);
    }
    else
    {
        translated.assign(translations.count() * sizeof(uint32_t), '\0');
        TextWriter texts(translated);
        for (uint32_t i = 0; i < translations.count(); ++i)
        {
            const uint32_t offset = texts.add(translations.text(i));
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

// ---- Names of a new game and of the save files --------------------------------

// After init.out is read in the savemap
int __cdecl FF8TextLayer::onNewGame()
{
    int ret = ff8_externals.new_game_sub_56DA10();
    ff8TextLayer.forgetLoadedNames();
    const Translations names(NEW_GAME_NAMES);
    if (names.count() > 0)
    {
        for (uint32_t i = 0; i < G_FORCE_NUM; ++i)
        {
            save_name &name = ff8_externals.savemap->gfs[i].name;
            translate_name(name, i, names, name_text(name));
        }
    }

    return ret;
}

// The English EXE then copies these names from its own strings. The others take them from mngrp.bin.
template <uint32_t Name> void __cdecl FF8TextLayer::onCopyExeName(char *destination, const char *source)
{
    translate_name(*(save_name *)destination, G_FORCE_NUM + Name, Translations(NEW_GAME_NAMES), source);
}

// The save files keep the names with the codes of the western games, to work in all the languages. The names are only
// Japanese while the game runs, unless the player wrote one with Japanese letters: all the names of the file are then
// Japanese.
namespace
{
struct SavedName
{
    save_name *name;
    uint32_t position; // In new_game_names.msd
};
} // namespace

static const FF8TextLayer::Translations &save_names()
{
    static const FF8TextLayer::Translations names(NEW_GAME_NAMES);
    return names;
}

static bool translates_save_names()
{
    return uses_japanese_font() && save_names().count() >= DEFAULT_NAME_COUNT && save_names().count() % DEFAULT_NAME_COUNT == 0;
}

static std::vector<SavedName> header_names(savemap_ff8_header &header)
{
    return {{&header.squall_name, G_FORCE_NUM}, {&header.rinoa_name, G_FORCE_NUM + 1}, {&header.angelo_name, G_FORCE_NUM + 2}, {&header.boko_name, G_FORCE_NUM + 3}};
}

static std::vector<SavedName> savemap_names()
{
    std::vector<SavedName> ret = header_names(ff8_externals.savemap->header);
    for (uint32_t i = 0; i < G_FORCE_NUM; ++i)
    {
        ret.push_back({&ff8_externals.savemap->gfs[i].name, i});
    }
    ret.push_back({&ff8_externals.savemap->griever_name, G_FORCE_NUM + 4});

    return ret;
}

// Most of the names are the default ones
static bool are_western(const std::vector<SavedName> &names)
{
    uint32_t originals = 0, translations = 0;
    std::string all;
    for (const SavedName &saved : names)
    {
        const std::string text = name_text(*saved.name);
        originals += find_default_name(save_names(), text, saved.position) != nullptr;
        translations += text == save_names().text(saved.position);
        all += text;
    }

    return originals != translations ? originals > translations : !is_japanese(all);
}

// First default name of the language of the loaded file: the one with the most names in common
static uint32_t find_saved_language(const std::vector<SavedName> &names)
{
    uint32_t ret = 0, most = 0;
    for (uint32_t first = 0; first < save_names().count(); first += DEFAULT_NAME_COUNT)
    {
        const uint32_t count = std::count_if(names.begin(), names.end(), [first](const SavedName &saved) { return name_text(*saved.name) == save_names().original(first + saved.position); });
        if (count > most)
        {
            most = count;
            ret = first;
        }
    }

    return ret;
}

// The western codes of a name, false when it has Japanese letters
static bool to_western(const std::string &text, uint32_t position, uint32_t saved_language, std::string &western)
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
        if (code == FF8TextLayer::WESTERN_FONT && i + 1 < text.size())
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

void FF8TextLayer::forgetLoadedNames()
{
    loadedNames.clear();
    savedLanguage = 0;
}

void __cdecl FF8TextLayer::onLoadSave(const void *source, void *destination, uint32_t size)
{
    FF8TextLayer &self = ff8TextLayer;
    ff8_externals.load_save_sub_49A7B0(source, destination, size);
    if (!translates_save_names())
    {
        return;
    }

    const std::vector<SavedName> names = savemap_names();
    self.forgetLoadedNames();
    if (!are_western(names))
    {
        return;
    }
    self.savedLanguage = find_saved_language(names);
    for (const SavedName &saved : names)
    {
        const std::string western = name_text(*saved.name);
        translate_name(*saved.name, saved.position, save_names(), western);
        self.loadedNames.push_back({western, name_text(*saved.name)});
    }
}

// The save file keeps the western names
int __cdecl FF8TextLayer::onCreateSaveImage(int slot, uint8_t *image)
{
    FF8TextLayer &self = ff8TextLayer;
    if (!translates_save_names())
    {
        return ff8_externals.create_save_image_sub_4E2EF0(slot, image);
    }

    const std::vector<SavedName> names = savemap_names();
    std::vector<std::string> japanese(names.size()), western(names.size());
    for (size_t i = 0; i < names.size(); ++i)
    {
        japanese[i] = name_text(*names[i].name);
        if (i < self.loadedNames.size() && self.loadedNames[i].japanese == japanese[i])
        {
            western[i] = self.loadedNames[i].western;
        }
        else if (!to_western(japanese[i], names[i].position, self.savedLanguage, western[i]))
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
int __cdecl FF8TextLayer::onDrawSaveEntry(uint8_t *menu, int a2, int a3, int x, int y, int entry)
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
    const std::vector<SavedName> names = header_names(header);
    if (are_western(names))
    {
        for (const SavedName &saved : names)
        {
            translate_name(*saved.name, saved.position, save_names(), name_text(*saved.name));
        }
    }
    const int ret = original(menu, a2, a3, x, y, entry);
    header = saved_header;

    return ret;
}

// ---- Hooks --------------------------------------------------------------------

void FF8TextLayer::init()
{
    if (!isEnabled())
    {
        return;
    }

    // Names of a new game and of the save files
    replace_call(ff8_externals.main_menu_controller + 0x1E8E, (void *)onLoadSave);
    replace_call(ff8_externals.main_menu_controller + 0xB20, (void *)onCreateSaveImage);
    replace_call(ff8_externals.main_menu_controller + 0xB81, (void *)onCreateSaveImage);
    replace_call(ff8_externals.main_menu_render_sub_4E5550 + 0x528, (void *)onDrawSaveEntry);
    replace_call(ff8_externals.main_menu_render_sub_4E5550 + 0x56A, (void *)onDrawSaveEntry);
    replace_call(ff8_externals.main_menu_controller + 0x1371, (void *)onNewGame);
    void *copies[NEW_GAME_EXE_NAMES] = {(void *)onCopyExeName<0>, (void *)onCopyExeName<1>, (void *)onCopyExeName<2>, (void *)onCopyExeName<3>, (void *)onCopyExeName<4>};
    for (uint32_t i = 0; i < NEW_GAME_EXE_NAMES; ++i)
    {
        replace_call(ff8_externals.main_menu_controller + 0x1385 + 0xF * i, copies[i]);
    }

    // Rooms, world map, mngrp.bin and the other menu files
    readFileReplaceId = replace_function(uint32_t(ff8_externals.sm_pc_read), (void *)onReadFile);
    readFileRangeReplaceId = replace_function(uint32_t(ff8_externals.sm_pc_read_range_sub_52D670), (void *)onReadFileRange);
    replace_call(ff8_externals.load_file_in_memory_sub_4B96C0 + 0x2C, (void *)onLoadMenuFile);
}
