/****************************************************************************/
//    Copyright (C) 2009 Aali132                                            //
//    Copyright (C) 2018 quantumpencil                                      //
//    Copyright (C) 2018 Maxime Bacoux                                      //
//    Copyright (C) 2020 Chris Rizzitello                                   //
//    Copyright (C) 2020 John Pritchard                                     //
//    Copyright (C) 2023 myst6re                                            //
//    Copyright (C) 2026 Julian Xhokaxhiu                                   //
//    Copyright (C) 2023 Tang-Tang Zhou                                     //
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

#include <cstdint>
#include <vector>

struct nvertex;
template <typename T> struct vector4;

enum class FF8WorldMapStrip
{
    None,
    Road,
    Rail
};

void uv_patch_init();
// Rail positions must be unprojected source geometry; roads retain their draw-time texel adjustment.
bool ff8_worldmap_adjust_strip_uvs(const nvertex *vertices, uint32_t vertexcount, const uint16_t *indices, uint32_t count, FF8WorldMapStrip strip, std::vector<nvertex> &adjusted);
// Min and max UV of the 3D face each vertex belongs to; left empty when there is none (2D draws have no depth).
void ff8_get_face_tex_bounds(const nvertex *vertices, uint32_t vertexcount, const uint16_t *indices, uint32_t count, std::vector<vector4<float>> &bounds);
