/****************************************************************************/
//    Copyright (C) 2026 Julian Xhokaxhiu                                   //
//                                                                          //
//    This file is part of FFNx                                             //
//                                                                          //
//    FFNx is free software: you can redistribute it and/or modify          //
//    it under the terms of the GNU General Public License as published by  //
//    the Free Software Foundation, either version 3 of the License         //
//    or (at your option) any later version.                                //
//                                                                          //
//    FFNx is distributed in the hope that it will be useful,               //
//    but WITHOUT ANY WARRANTY; without even the implied warranty of        //
//    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         //
//    GNU General Public License for more details.                          //
/****************************************************************************/

#include "psx_mode.h"
#include "psx_menu.h"
#include "../cfg.h"
#include "../renderer.h"

namespace ff7::psx
{
FramebufferPresentation get_framebuffer_presentation()
{
    FramebufferPresentation presentation;
    if (!ff7_psx_mode)
        return presentation;

    const auto mode = getmode_cached()->driver_mode;
    if (mode == MODE_MAIN_MENU && ff7_psx_is_title_screen())
        return presentation;

    // These modes program shorter scanouts even without CRT overscan cropping.
    switch (mode)
    {
    case MODE_WORLDMAP:
        if (!enable_worldmap_external_mesh)
            presentation.sourceHeight = 224.0f / 240.0f;
        break;
    case MODE_CONDOR:
        presentation.sourceHeight = 216.0f / 240.0f;
        // PC Condor draws two lines below the equivalent PSX scanout.
        presentation.sourceY = 2.0f / 240.0f;
        break;
    }
    if (ff7_psx_crop_overscan)
    {
        switch (mode)
        {
        case MODE_FIELD:
        case MODE_BATTLE:
        case MODE_MENU:
        case MODE_MAIN_MENU:
        case MODE_HIGHWAY:
        case MODE_CHOCOBO:
        case MODE_SNOWBOARD:
        case MODE_SUBMARINE:
        case MODE_COASTER:
        case MODE_SWIRL:
        case MODE_CDCHECK:
        case MODE_GAMEOVER:
        case MODE_CREDITS:
        case MODE_INTRO:
        case MODE_ENDINGMOVIE:
            // Normalized coordinates also cover 16+16 lines of overscan at 480.
            presentation.sourceY = 8.0f / 240.0f;
            presentation.sourceHeight = 224.0f / 240.0f;
            break;
        case MODE_CONDOR:
            // Its 216-line scanout starts at the top of the 224-line CRT-visible window.
            presentation.bottomInset = 8.0f / 224.0f;
            break;
        }
    }
    return presentation;
}
} // namespace ff7::psx
