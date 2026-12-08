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

#pragma once

#include <stdint.h>
#include <string>
#include <string_view>
#include <vector>

// Reads <direct_mode_path>/<lang>/text/<name>, or else <direct_mode_path>/text/<name>. False if neither exists.
bool ff8_read_text_file(const char *name, std::string &data);

// Whether a language mod brings translated texts: text/namedic.msd exists and the game is the English one. Nothing changes
// otherwise.
bool ff8_text_layer_enabled();

// The Japanese mode (game_language) has a font without small Latin letters, and its codes are not the western ones. There, a
// text that is not translated has this code before each letter, to draw it with the western font (see fonts.cpp).
constexpr uint8_t FF8_WESTERN_FONT = 0x1F;

// A western text with the capitals and the digits of the Japanese font.
std::string ff8_japanese_capitals(std::string_view text);

// Whether the texts of a file are already Japanese ones, in the Japanese mode: a mod can bring its own.
bool ff8_is_japanese(std::string_view texts);

// The original texts of a game file and their translations, from a text/<name>.msd: a .msd with two texts for each text of
// the game file, the original one then its translation.
struct ff8_text_list
{
    std::vector<std::string> originals;
    std::vector<std::string> translations;

    uint32_t count() const
    {
        return uint32_t(originals.size());
    }

    // The translation of a text, nullptr when it is not the original one.
    const std::string *find(std::string_view text, uint32_t position) const;
};

// Translated texts put over the texts of a game file once it is loaded, so one language mod works with any version of
// the file another mod brings. A mod can have the translation of its own texts in direct/<lang>/text, used before the one of
// the language mod in direct/text.
//
// A text is translated only while it is still the original one: a mod keeps the texts it changed or added.
class ff8_text_layer
{
  public:
    explicit ff8_text_layer(const char *name);

    // Number of texts of the longest list, 0 when there is no translation.
    uint32_t count() const;

    // The list of the mod, then the one of the language mod, when they exist.
    const std::vector<ff8_text_list> &lists() const
    {
        return lists_;
    }

    // A text that is not translated, with its words spelled out: it uses the original word list. In the Information menu,
    // a link has two bytes after its code.
    static std::string keep(std::string_view text, bool has_links = false);

    // The same for a name of at most `size` bytes.
    static std::string keep_name(std::string_view text, size_t size);

    // The translation of a text, nullptr to keep it.
    const std::string *find(std::string_view text, uint32_t position) const;

    // The text to use in the file: its translation, or the same text.
    std::string apply(std::string_view text, uint32_t position, bool has_links = false) const
    {
        if (text.empty())
        {
            return added(position);
        }
        const std::string *translation = find(text, position);
        return translation != nullptr ? *translation : keep(text, has_links);
    }

    // The text to use when the file is the original one.
    std::string text(uint32_t position) const;

    // The original text, with the codes drawing two letters spelled out.
    std::string original(uint32_t position) const;

    // A text the language adds at a position where the original file has none, empty otherwise.
    std::string added(uint32_t position) const;

  private:
    std::vector<ff8_text_list> lists_;
};

// Writes the translation of a name of the save data, or the same name.
void ff8_translate_name(uint8_t (&name)[12], uint32_t position, const ff8_text_layer &names, const char *source);

// Default names of a New Game: the GFs (init.out), then Squall, Rinoa, Angelo, Boko and Griever (EXE). In the Japanese mode,
// also the names of the save files.
void ff8_text_layer_init();
