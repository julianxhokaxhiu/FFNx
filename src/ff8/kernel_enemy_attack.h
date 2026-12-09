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

class ff8_kernel_file;

void ff8_kernel_enemy_attack_init();
// Reads the enemy attack section. Returns true when kernel.bin has more than
// the vanilla 384 enemy attacks; the game then reads them from FFNx's table.
bool ff8_kernel_enemy_attack_read(const ff8_kernel_file &file);
bool ff8_kernel_enemy_attack_section_may_grow(int section);
