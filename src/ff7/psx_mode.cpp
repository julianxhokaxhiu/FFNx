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
    // These modes program shorter scanouts even without CRT overscan cropping.
    switch (mode)
    {
    case MODE_WORLDMAP:
        if (!enable_worldmap_external_mesh)
            presentation.sourceHeight = 224.0f / 240.0f;
        break;
    case MODE_CONDOR:
        // Center the picture rather than the signal's eight-line top margin.
        presentation.sourceHeight = 208.0f / 240.0f;
        presentation.sourceY = 10.0f / 240.0f;
        presentation.topInset = 16.0f / 240.0f;
        presentation.bottomInset = 16.0f / 240.0f;
        break;
    }
    if (ff7_psx_crop_overscan)
    {
        switch (mode)
        {
        case MODE_WORLDMAP:
            break;
        case MODE_CONDOR:
            presentation.topInset = 8.0f / 224.0f;
            presentation.bottomInset = 8.0f / 224.0f;
            break;
        default:
            // Normalized coordinates also cover 16+16 lines of overscan at 480.
            presentation.sourceY = 8.0f / 240.0f;
            presentation.sourceHeight = 224.0f / 240.0f;
            break;
        }
    }
    return presentation;
}
} // namespace ff7::psx
