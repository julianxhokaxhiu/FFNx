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

// Puts the translated texts (see text_layer.h) over the game files that have texts, as the game reads them:
// the rooms (.msd and the windows of .jsm), wmsetus.obj, mngrp.bin, mmag.bin and mmag2.bin.
void ff8_text_files_init();

// The same for a monster file c0mNNN.dat in the battle buffer.
void ff8_translate_battle_file(const char *filename, uint8_t *data);

// The same for a .msd of the EXE texts. `data` is nullptr when no mod brings one: the texts are then the original ones.
// Returns the .msd to use, allocated once and never freed, or `data`.
uint8_t *ff8_translate_exe_texts(const char *name, uint8_t *data, int &size);
