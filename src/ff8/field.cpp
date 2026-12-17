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

// Field: models in sync with movies, models drawn without rounding, gauge bar limit

#include "field.h"

#include "../globals.h"
#include "../patch.h"
#include "field/movie.h"
#include "field/precise_models.h"

#define FIELD_GAUGE_BAR_COUNT 2
// Returned by an opcode to go to the next instruction
#define FIELD_OPCODE_CONTINUE 2

// The game over field removes bars 0, 1 and 2, but there are only 2 bars: removing the third one changes the pointer to
// the vibration data stored after them, and the game can then crash when it frees that data on exit
static int ff8_field_opcode_killbar(ff8_field_state_common *field)
{
    uint32_t bar_id = ((uint32_t *)field->stack_data)[field->stack_current_position];

    if (bar_id >= FIELD_GAUGE_BAR_COUNT)
    {
        field->stack_current_position--;

        return FIELD_OPCODE_CONTINUE;
    }

    return ff8_externals.opcode_killbar(field);
}

void ff8_field_init()
{
    // Field scripts and models in sync with movies above 15 FPS
    ff8_field_movie_init();
    // Field models projected without rounding their camera space position
    ff8_field_precise_models_init();
    // Removing a gauge bar that does not exist
    patch_code_dword((uint32_t)&common_externals.execute_opcode_table[0x13D], (uint32_t)&ff8_field_opcode_killbar);
}
