/****************************************************************************/
//    Copyright (C) 2026 Julian Xhokaxhiu                                   //
//    Copyright (C) 2027 HobbitDur                                          //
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

// The game gives the polygons of its battle models a depth made for the PSX painter's algorithm and whole coordinates.
// Both are corrected here for party members, monsters and weapons only: effects and stages place their polygons in the
// ordering table by hand, regardless of their distance.

#include "model_polygons.h"

#include "../../globals.h"
#include "../../patch.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

constexpr int max_nodes = 0x4000;

// Element of the ordering tables, cleared by the game each time it is filled
struct ssigpu_node
{
    uint32_t *packet;
    int distances[4];
    uint8_t flags;
    uint8_t is_battle_model; // Padding of the game
    uint8_t next_high_byte;
};
static_assert(sizeof(ssigpu_node) == 0x18);

// What the game rounds off: eighths of a PSX pixel, distance unit
struct vertex_remainder
{
    float x, y, distance;
};

struct node_remainder
{
    vertex_remainder vertices[4];
};

static bool is_drawing_entity;
static std::vector<vertex_remainder> model_remainders;
static std::vector<node_remainder> node_remainders;
static float *drawn_vertices;
static uint32_t project_vertices, insert_triangle, insert_quad;

static ssigpu_node *next_node()
{
    return *reinterpret_cast<ssigpu_node **>(ff8_externals.ssigpu_next_node);
}

static const ssigpu_node *current_node()
{
    return *reinterpret_cast<ssigpu_node **>(ff8_externals.ssigpu_current_node);
}

static node_remainder &remainder_of(const ssigpu_node *node)
{
    return node_remainders[node - reinterpret_cast<const ssigpu_node *>(ff8_externals.ssigpu_nodes)];
}

static uint32_t draw_entity_model(uint32_t *model, int descriptor, int ordering_table, int depth_shift, uint32_t packets)
{
    is_drawing_entity = true;
    const uint32_t ret = reinterpret_cast<uint32_t (*)(uint32_t *, int, int, int, uint32_t)>(ff8_externals.sub_5099D0)(model, descriptor, ordering_table, depth_shift, packets);
    is_drawing_entity = false;
    return ret;
}

// Part of a screen coordinate lost by the game. Widescreen moves the vertices afterwards: only the fraction counts then.
static float screen_remainder(double exact, int projected)
{
    const double difference = exact - projected;
    return float(std::abs(difference) < 1.0 ? difference : exact - std::nearbyint(exact));
}

static int16_t project_model_vertices(int16_t *descriptor, int16_t **vertices, uint32_t **projected_vertices)
{
    const int16_t *const source = *vertices;
    const uint32_t *const projected = *projected_vertices;
    const int16_t ret = reinterpret_cast<int16_t (*)(int16_t *, int16_t **, uint32_t **)>(project_vertices)(descriptor, vertices, projected_vertices);
    if (!is_drawing_entity)
        return ret;

    const int first = int(projected - reinterpret_cast<uint32_t **>(descriptor)[1]) / 2;
    const int count = std::max<int>(source[0], 0);
    if (int(model_remainders.size()) < first + count)
        model_remainders.resize(first + count);

    const float *const rotation = ff8_externals.flt_1CA9234;
    const int *const translation = ff8_externals.dword_1CA9290;
    const double zoom = *ff8_externals.camera_zoom_dword_1CA92E4;
    for (int i = 0; i < count; ++i)
    {
        const int16_t *const v = source + 1 + 3 * i;
        const double x = translation[0] + double(rotation[0]) * v[2] + double(rotation[1]) * v[1] + double(rotation[2]) * v[0];
        const double y = translation[1] + double(rotation[3]) * v[2] + double(rotation[4]) * v[1] + double(rotation[5]) * v[0];
        const double z = translation[2] + double(rotation[6]) * v[2] + double(rotation[7]) * v[1] + double(rotation[8]) * v[0];
        vertex_remainder &remainder = model_remainders[first + i];
        remainder = {};
        // Too near: the game drops the polygons of this vertex
        if (z <= zoom / 2.0)
            continue;
        remainder.x = screen_remainder(8.0 * (ff8_externals.word_1CA92DE[0] + x * zoom / z), int16_t(projected[2 * i]));
        remainder.y = screen_remainder(8.0 * (ff8_externals.word_1CA92DE[2] + y * zoom / z), int16_t(projected[2 * i] >> 16));
        remainder.distance = float(z - std::nearbyint(z));
    }
    return ret;
}

template <int vertex_count> static uint32_t insert_model_polygon(int *bucket, uint32_t *packet, int distance0, int distance1, int distance2, int distance3)
{
    ssigpu_node *const node = next_node();
    const uint32_t ret = reinterpret_cast<uint32_t (*)(int *, uint32_t *, int, int, int, int)>(vertex_count == 3 ? insert_triangle : insert_quad)(bucket, packet, distance0, distance1, distance2, distance3);
    // The list can be full
    if (is_drawing_entity && next_node() != node)
    {
        node->is_battle_model = 1;
        const uint16_t *const indices = *ff8_externals.battle_model_polygon_cursor;
        for (int i = 0; i < vertex_count; ++i)
            remainder_of(node).vertices[i] = model_remainders[indices[i] & 0xFFF];
    }
    return ret;
}

// Most of the depth of a battle polygon comes from its ordering table bucket, the one of its nearest vertex: a long polygon
// hides a smaller one in front of it, and comes and goes as both change bucket (X-ATM092's mouth). Each vertex gets the
// share of the bucket of its own distance instead.
template <int vertex_count> static float *set_polygon_depth(float *vertices)
{
    float *const ret = reinterpret_cast<float *(*)(float *)>(vertex_count == 3 ? ff8_externals.sub_461220 : ff8_externals.sub_461460)(vertices);
    const ssigpu_node *const node = current_node();
    if (!node->is_battle_model)
        return ret;

    const float bucket_weight = *ff8_externals.ssigpu_bucket_depth_weight;
    const float vertex_scale = (1.0f - bucket_weight) / 65536.0f;
    // Depth range of the battle ordering table, which has 4386 buckets of 16 distance units
    const float bucket_scale = bucket_weight * 0.9985f / (2.0f * 4386.0f * 16.0f);
    const int bucket_start = *std::min_element(node->distances, node->distances + vertex_count) & ~15;
    for (int i = 0; i < vertex_count; ++i)
    {
        const float remainder = remainder_of(node).vertices[i].distance;
        const float distance = node->distances[i] + remainder;
        vertices[8 * i + 2] += vertex_scale * remainder + bucket_scale * (distance - bucket_start);
        vertices[8 * i + 3] = 1.0f / distance;
    }
    drawn_vertices = vertices;
    return ret;
}

template <int vertex_count> static uint32_t draw_textured_polygon(uint32_t *packet)
{
    drawn_vertices = nullptr;
    const uint32_t ret = reinterpret_cast<uint32_t (*)(uint32_t *)>(vertex_count == 3 ? ff8_externals.sub_4617F0 : ff8_externals.sub_461A90)(packet);
    if (drawn_vertices)
    {
        const node_remainder &remainder = remainder_of(current_node());
        for (int i = 0; i < vertex_count; ++i)
        {
            drawn_vertices[8 * i] += remainder.vertices[i].x * ff8_externals.ssigpu_packet_scale[0];
            drawn_vertices[8 * i + 1] += remainder.vertices[i].y * ff8_externals.ssigpu_packet_scale[1];
        }
    }
    return ret;
}

void ff8_battle_model_polygons_init()
{
    node_remainders.resize(max_nodes);

    // The model of the entity, then its weapon
    replace_call(ff8_externals.battle_render_entity_sub_502D40 + 0x11B, draw_entity_model);
    replace_call(ff8_externals.battle_render_entity_sub_502D40 + 0x16E, draw_entity_model);
    project_vertices = get_relative_call(ff8_externals.sub_5099D0, 0xCD);
    replace_call(ff8_externals.sub_5099D0 + 0xCD, project_model_vertices);
    insert_triangle = get_relative_call(ff8_externals.sub_50FDF0, 0x21C);
    replace_call(ff8_externals.sub_50FDF0 + 0x21C, insert_model_polygon<3>);
    insert_quad = get_relative_call(ff8_externals.sub_50FDF0, 0x4A5);
    replace_call(ff8_externals.sub_50FDF0 + 0x4A5, insert_model_polygon<4>);

    // Textured triangles and quads (FT3, FT4), the only polygons of these models
    replace_call(ff8_externals.sub_4617F0 + 0x5E, set_polygon_depth<3>);
    replace_call(ff8_externals.sub_461A90 + 0x5F, set_polygon_depth<4>);
    for (uint32_t *callbacks : {ff8_externals.ssigpu_callbacks_1, ff8_externals.ssigpu_callbacks_3})
    {
        for (uint32_t instruction = 0x24; instruction <= 0x2F; ++instruction)
        {
            if (callbacks[instruction] == ff8_externals.sub_4617F0)
                callbacks[instruction] = uint32_t(draw_textured_polygon<3>);
            else if (callbacks[instruction] == ff8_externals.sub_461A90)
                callbacks[instruction] = uint32_t(draw_textured_polygon<4>);
        }
    }
}
