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
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The FF8 text layer, see docs/mods/text_layer.md: a language mod brings only the texts, in direct/text, and they are put over
// the game files once they are loaded, whichever mod the file comes from.
//
// All the game texts go through this class:
// - kernel.bin (translateKernel)
// - the monster files c0mNNN.dat (translateBattleFile)
// - the texts of the EXE (translateExeTexts)
// - the rooms, the world map, mngrp.bin and the other menu files (hooks on the file reads)
// - the names of a new game and of the save files (hooks on the save menu)
// - the texts of FFNx itself (Translations)
class FF8TextLayer
{
  public:
    // In a text of the Japanese mode: the next byte is a letter of the western font
    static constexpr uint8_t WESTERN_FONT = 0x1F;

    // The translations of one .msd file of direct/text: the list of a mod for its own texts, then the one of the language mod.
    // The file has two texts for each text of the game: the original one, then its translation.
    class Translations
    {
      public:
        struct List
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

        explicit Translations(const char *name);

        // Number of texts of the longest list, 0 when there is no translation.
        uint32_t count() const;

        const std::vector<List> &lists() const
        {
            return lists_;
        }

        // The translation of a text, nullptr to keep it.
        const std::string *find(std::string_view text, uint32_t position) const;

        // The text to use in the file: its translation, or the same text. In the Information menu, a link has two bytes
        // after its code.
        std::string apply(std::string_view text, uint32_t position, bool has_links = false) const;

        // The text to use when the file is the original one.
        std::string text(uint32_t position) const;

        // The original text, with the codes drawing two letters spelled out.
        std::string original(uint32_t position) const;

        // A text the language adds at a position where the original file has none, empty otherwise.
        std::string added(uint32_t position) const;

      private:
        std::vector<List> lists_;
    };

    // Installs the hooks when the language mod has the word list (text/namedic.msd). Call it once, before the kernel
    // abilities: they hook the same calls of the save menu and call these hooks.
    void init();

    bool isEnabled() const;

    // Returns the size of the translated kernel.bin, at most `capacity`.
    uint32_t translateKernel(char *data, uint32_t size, uint32_t capacity);

    // c0mNNN.dat, translated in place
    void translateBattleFile(const char *filename, uint8_t *data);

    // The texts of the EXE (see exe_data): `data` is the .msd of the mod, or nullptr. Returns new data, or `data`.
    uint8_t *translateExeTexts(const char *name, uint8_t *data, int &size);

    // The same text with the capitals and the digits of the Japanese font
    static std::string toJapaneseCapitals(std::string_view text);

  private:
    // ---- Files read by the game ----
    static int __cdecl onReadFile(const char *filename, void *destination);
    static int __cdecl onReadFileRange(const char *filename, int offset, int size, void *destination);
    static int __cdecl onLoadMenuFile(void **destination, const char *filename);

    int readOriginalFile(const char *filename, void *destination);
    int readOriginalFileRange(const char *filename, int offset, int size, void *destination);

    uint32_t readFileReplaceId = 0;
    uint32_t readFileRangeReplaceId = 0;

    // ---- Rooms ----
    std::string translateRoomTexts(const std::string &room, const char *filename, std::string_view data);
    std::string translateRoomScript(const std::string &room, std::string_view data);
    bool isOriginalRoom(const std::string &room, const char *textsFilename, std::string_view texts);

    // The last room whose texts were read and its script, when the language has the whole room
    std::string wholeRoom;
    std::string wholeRoomScript;

    // ---- Menu files ----
    std::string translateMenuFile(const char *filename, const std::string &data);
    std::optional<std::string> translateAngeloMoves(const char *filename);

    // ---- mngrp.bin ----
    void loadMngrp(const char *headerFilename);

    bool mngrpLoaded = false;
    std::string mngrpHeader; // mngrphd.bin, once translated
    std::string mngrpData;   // mngrp.bin, once translated

    // ---- Names of a new game and of the save files ----
    static int __cdecl onNewGame();
    template <uint32_t Name> static void __cdecl onCopyExeName(char *destination, const char *source);
    static void __cdecl onLoadSave(const void *source, void *destination, uint32_t size);
    static int __cdecl onCreateSaveImage(int slot, uint8_t *image);
    static int __cdecl onDrawSaveEntry(uint8_t *menu, int a2, int a3, int x, int y, int entry);

    void forgetLoadedNames();

    // The names of the loaded file, to write the same ones again: a long one loses its small letters in the Japanese mode.
    struct LoadedName
    {
        std::string western;
        std::string japanese;
    };
    std::vector<LoadedName> loadedNames;
    // First default name of the language of the loaded file
    uint32_t savedLanguage = 0;
};

extern FF8TextLayer ff8TextLayer;
