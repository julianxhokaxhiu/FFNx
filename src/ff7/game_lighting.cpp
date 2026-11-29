/****************************************************************************/
//    Copyright (C) 2026 Julian Xhokaxhiu                                   //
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

#include "defs.h"
#include "field/kawai.h"
#include "../common.h"
#include "../cfg.h"
#include "../gl.h"
#include "../log.h"
#include "../matrix.h"

void ff7_light_polygon_set(ff7_polygon_set *set, ff7_light *light)
{
    if (!set || !light)
    {
        ffnx_error("PSX CPU lighting: missing polygon set or light\n");
        return;
    }
    // Retain native group initialization and non-directional lighting callbacks.
    common_externals.generic_light_polygon_set(reinterpret_cast<polygon_set *>(set), reinterpret_cast<struct light *>(light));
    if ((light->flags & 3) != 1)
        return;
    const auto *polygon = set->polygon_data;
    const auto *pose = set->matrix_set ? set->matrix_set->matrix_view : nullptr;
    if (!polygon || !polygon->groupdata || !polygon->vertexcolordata || !set->indexed_primitives || !pose || !light->color_1 || !light->color_2 || !light->color_3)
    {
        ffnx_error("PSX CPU lighting: missing model, material or light data\n");
        return;
    }
    namespace kawai = ff7::field::kawai;
    kawai::Effect effect;
    const auto ambient = light->global_light_color_abgr_norm;
    effect.color = {std::round(ambient.r * 255), std::round(ambient.g * 255), std::round(ambient.b * 255)};
    const std::array colors = {light->color_1, light->color_2, light->color_3};
    const bool world = getmode_cached()->driver_mode == MODE_WORLDMAP;
    for (size_t i = 0; i < colors.size(); ++i)
    {
        const auto color = colors[i]->d3dcol;
        const auto direction = colors[i]->point;
        effect.light_colors[i] = {std::round(color.r * 255), std::round(color.g * 255), std::round(color.b * 255)};
        effect.light_directions[i] = world ? kawai::Vector{direction.x, direction.z, direction.y} : kawai::Vector{-direction.x, -direction.y, -direction.z};
    }
    matrix normal_pose = *pose;
    if (light->field_138)
        multiply_matrix_unary(&normal_pose, &light->normal_matrix);
    kawai::gte::Affine rotation;
    for (size_t column = 0; column < 3; ++column)
    {
        const auto axis = kawai::normalize({normal_pose.m[column][0], normal_pose.m[column][1], normal_pose.m[column][2]});
        const auto fixed = kawai::fixed_normal(axis);
        for (size_t row = 0; row < 3; ++row)
            rotation.rotation[row][column] = fixed[row];
    }
    const auto directions = kawai::gte::compose({kawai::light_directions(effect), {}}, rotation).rotation;
    std::vector<vector3<float>> normals;
    for (uint32_t group = 0; group < set->numgroups; ++group)
    {
        auto *primitive = set->indexed_primitives[group];
        if (!primitive)
            continue;
        const auto offset = polygon->groupdata[group].offvert;
        if (static_cast<uint64_t>(offset) + primitive->vertexcount > polygon->numvertcolors)
        {
            ffnx_error("PSX CPU lighting: invalid material color group\n");
            return;
        }
        if (prefer_lighting_cpu_calculations || !polygon->normaldata)
            gl_calculate_normals(&normals, primitive, set->polygon_data, nullptr);
        else
        {
            normals.resize(primitive->vertexcount);
            for (uint32_t i = 0; i < primitive->vertexcount; ++i)
            {
                if (polygon->has_normindextable && (!polygon->normindextabledata || offset + i >= polygon->numverts))
                {
                    ffnx_error("PSX CPU lighting: missing normal indices\n");
                    return;
                }
                const auto index = polygon->has_normindextable ? polygon->normindextabledata[offset + i] : offset + i;
                if (index >= polygon->numnormals)
                {
                    ffnx_error("PSX CPU lighting: invalid normal index\n");
                    return;
                }
                normals[i] = polygon->normaldata[index];
            }
        }
        for (uint32_t i = 0; i < primitive->vertexcount; ++i)
        {
            auto &color = primitive->vertices[i].color;
            const auto &normal = normals[i];
            const auto source = polygon->vertexcolordata[offset + i];
            color.color = (color.color & 0xFF000000) | (kawai::light_color(source, effect, kawai::fixed_normal({normal.x, normal.y, normal.z}), directions) & 0xFFFFFF);
            if (light->flags & 4)
            {
                color.r = color.r * light->color.r / 255;
                color.g = color.g * light->color.g / 255;
                color.b = color.b * light->color.b / 255;
            }
        }
    }
}
