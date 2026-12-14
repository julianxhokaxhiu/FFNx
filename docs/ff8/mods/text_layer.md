# FF8 text layer

FF8 keeps most texts in the same files as other data: the spell and item names are in `kernel.bin` with the spell and
item data, the battle texts are in the monster files with the AI, the room scripts choose where each text window is.
A mod that changes such a file brings its texts too, so without this feature it would need one version of the file per
language.

With a text layer, a language mod only brings the texts. FFNx puts them over each file once it is loaded, whichever mod
the file comes from. The game must be the English one. FFNx only looks for the texts when `namedic.msd` exists (see below).

**A text is translated only while it is still the original one.** A mod keeps the texts it changed or added.

## Files

The files are in `direct/text/`, or in `direct/<language>/text/` (see [Direct mode](../../mods/direct_mode.md)).

The `.msd` files are normal ones: a list of 32-bit offsets from the start of the file, then the texts, each ending with
a 0 byte. They have **two texts for each text of the original file**: the original one, then its translation. Write
the original text twice to keep it.

| File | Game file | Texts, in this order |
|---|---|---|
| `kernel.msd` | `kernel.bin` | For each data section that has texts, for each record, its name then its description (empty where the original has none) |
| `new_game_names.msd` | `init.out` and the EXE | The 16 GF names, then Squall, Rinoa, Angelo, Boko and Griever. At most 11 bytes each. The same 21 names can follow with the default names of other western games as originals, for the save files (Japanese only) |
| `battle_scans.msd`, `card_names.msd`, `card_texts.msd`, `card_locations.msd`, `draw_point.msd` | The EXE, or the same file of [EXE data](exe_data.md) when a mod brings it | As in EXE data |
| `esc_menu.msd` | Texts of FFNx | The rows of the Esc menu: "Return to game", "Restart game", "Exit game" |
| `sound_menu.msd` | Texts of FFNx | The name then the help of "Sound effects", "Music", "Voice", "Ambient", "Movie" and "Sound" (Config menu) |
| `worldmap.msd`, `world_places.msd` | `wmsetus.obj` | Sections 13 (messages) and 31 (place names) |
| `pet_exp.msd` | `pet_exp.bin` and `pet_exp.msg` | For each move of Angelo, its name then its description |
| `battle/c0mNNN.msd` | `c0mNNN.dat` | The name of the monster, then its battle texts |
| `field/<room>.msd` | `<room>.msd` | As in the room |
| `mngrp/000.msd` to `002.msd` | `mngrp.bin` slots 0 to 2 | The texts of each table, one table after the other |
| `mngrp/087.msd` to `090.msd`, `160.msd` to `167.msd`, `204.msd` | `mngrp.bin`, same slot | As in the slot. Texts past the original ones are added |
| `mngrp/095.msd` to `126.msd` | `mngrp.bin`, same slot (SeeD tests) | As in the slot, without the byte of the answer |
| `mngrp/196.msd` to `200.msd` | `mngrp.bin`, same slot (refine texts) | One for each record of slots 188 to 192 |
| `mngrp/177.msd` | `mngrp.bin` slots 177 and 179 (save data the tutorials show) | The 16 GF names. At most 11 bytes each |
| `mngrp/information.msd` | `mngrp.bin` slots 127 to 133 | For each page, its title then its text |
| `namedic.msd` | `namedic.bin` | The words. Always needed, see [The word list](#the-word-list) |

The original texts are compared with the words of the list and the codes that draw two letters spelled out, and without
the spaces at the end, so a file saved again by a tool still matches.

A text is only compared with the original one at the same position.

## The word list

FF8 does not write all its texts in full: some words are only a number, and the game takes the word in the list of
`namedic.bin`. The rooms, `kernel.bin`, the world map and `areames.dc1` (names of the places) do this. The description of the
Potion is stored as "[word 19] HP by 200".

**The list is not a translation from one language to another.** Each language has the words its own texts use the most, so the
same number is another word:

| | Word 19 | "[word 19] HP by 200" |
|---|---|---|
| English | Restores | Restores HP by 200 |
| French | Associer Magie à | Associer Magie à HP by 200 |

So a text can only be read with the list of the language it was written in. With a language mod, the game has texts of two
languages, and needs two lists:

| Texts | Written in | List | Used by |
|---|---|---|---|
| The translations | The language of the player | `namedic.bin`, which the language mod brings as a whole file | The game |
| The texts of the mods that are not translated | English | The original texts of `namedic.msd` | FFNx, which writes the words in full in these texts |

This is why `namedic.msd` has the English words in all the languages: the mods are written in English, whatever the language of
the player is. It has two texts for each word like the other files, but FFNx only reads the English one. Without `namedic.msd`,
FFNx does not translate anything.

A gameplay mod has nothing to do for this, and must not bring a `namedic.bin`: it would replace the one the translations need.

## Translation of a mod

The language mod has its files in `direct/text/`, and sets `game_language`. A mod can translate the texts it changed or added
in `direct/<language>/text/`, with the same files: its text then the translation, and two empty texts for each one it did not
change. FFNx uses the `.msd` of both folders, the one of the mod first. The other files are only taken from one folder.

`<language>` is the one of `game_language`: `eng`, `fre`, `ger`, `spa`, `ita` or `jp`.

The texts a mod added are after the original ones. For `kernel.msd`, the list is the one of its own `kernel.bin`.

## FF8 Remastered

On FF8 Remastered, use the texts of the same language as `game_language`. The files of the game and the ones in
`direct/<language>/` are already in this language, so only the files the mods have in `direct/` are translated.

## Places of the texts

Some languages also move the text windows. The same rule applies: only what is still the original one changes.

- `field/<room>.win`: the windows of a room script. Records of 36 bytes, little-endian: the opcode (uint16) of the
  instruction showing the text (MES, MESW, ASK, AMES, AMESW, AASK or RAMESW), the number of its parameters (uint16, at most
  8), the original parameters (8 × int16, the last one pushed first) and the new ones (8 × int16). Several records for the
  same window are used in the order of the script.
- `mmag.bin` and `mmag2.bin`: the pages of the magazines and tutorials. All the original pages, then all the new ones.

## Rooms with another script

In a few rooms the script of a language is really another one (for example a text cut in two windows). The language mod can
bring the whole room in `room/<room>.jsm` and `room/<room>.msd`, with `room/<room>.org`: the 64-bit FNV-1a checksums of the
original `.jsm` and `.msd`. The whole room is used when both files are the original ones. When a mod changed one of
them, the texts and windows above are used instead.

Some slots of `mngrp.bin` work the same way: the places of the pictures of the magazines and tutorials (slot 7), and the
steps of the Japanese tutorials. `mngrp/slots.org` is the list of these slots, 16 bytes for each: the number of the slot
(uint32), its group (uint32) and the checksum of the original slot (uint64). `mngrp/NNN.bin` are the slots of the language.
The ones of a group are used when all the slots of this group are the original ones.

## Japanese

Set `game_language = 6`. The language mod also brings the Japanese fonts. The files above have the codes of the Japanese
font, where the texts of the western games would show other letters. So a text that is not translated has the code `0x1F`
before each of its letters, and FFNx draws these letters with the western font. The texts a mod changed or added get it by
themselves. Write it in the translations where the Japanese game has no text.

- The western font is `menu/hires/sysfld00.TEX` and `sysfld01.TEX`. The Japanese files of FF8 Remastered do not have them, so the
  language mod brings the ones of the English game in `direct/`. Without them, FFNx uses the capitals of the Japanese font.
- A name that gets too long (11 bytes in the save data, 23 for a monster) is written with the capitals of the Japanese font.
- The save files keep the names with the codes of the western games, so a save works in all the languages. FFNx translates
  the default names when it loads the file, and shows the others with the western letters. When the player writes a name with
  Japanese letters, all the names of the file are Japanese, and the western games show them wrong.
- The Japanese game numbers the Menu, Confirm and Cancel buttons otherwise. The scripts of `room/` and `mngrp/` must have the
  numbers of the western games. In the texts, the numbers are the Japanese ones.
- A `.msd` file or a `kernel.bin` that is already Japanese is not changed.
- The menus draw the English sheet of icons: do not bring the `icon.TEX` of the Japanese game. FFNx needs the places of the
  small Japanese letters, so `icon.sp1` must have the first 256 icons of the English file, then the ones of the Japanese file.
- Do not bring the `mtmag.bin` of the Japanese game: it does not have the icon pages the English menu shows.
