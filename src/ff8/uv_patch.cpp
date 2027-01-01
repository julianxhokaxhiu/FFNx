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

#include <stdint.h>
#include <unordered_map>

#include "../globals.h"
#include "../patch.h"
#include "../log.h"

#include "uv_patch.h"
#include "vram.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

// Polygon UVs sit this far (in texels) inside their texel, see pubintro_psxvram_buffer_init_sub_45B310
constexpr double polygon_uv_inset = 1.0 / 64.0;

void ff8_get_face_tex_bounds(const nvertex *vertices, uint32_t vertexcount, const uint16_t *indices, uint32_t count, std::vector<vector4<float>> &bounds)
{
    if (std::all_of(vertices, vertices + vertexcount, [](const nvertex &vertex) { return vertex.color.w == 1.0f; }))
        return;

    bounds.resize(vertexcount);
    for (uint32_t index = 0; index < vertexcount; ++index)
        bounds[index] = {vertices[index].u, vertices[index].v, vertices[index].u, vertices[index].v};

    // The second pass brings the last corner of a quad back to its first triangle
    for (int pass = 0; pass < 2; ++pass)
    {
        for (uint32_t triangle = 0; triangle + 2 < count; triangle += 3)
        {
            vector4<float> &a = bounds[indices[triangle]];
            vector4<float> &b = bounds[indices[triangle + 1]];
            vector4<float> &c = bounds[indices[triangle + 2]];
            a = b = c = {std::min({a.x, b.x, c.x}), std::min({a.y, b.y, c.y}), std::max({a.z, b.z, c.z}), std::max({a.w, b.w, c.w})};
        }
    }

    for (uint32_t index = 0; index < vertexcount; ++index)
    {
        vector4<float> &face = bounds[index];
        if (vertices[index].color.w == 1.0f)
        {
            face = {};
            continue;
        }
        // The max UV is the exclusive end of the face: stay before it
        constexpr float margin = float(2.0 * polygon_uv_inset / 256.0);
        face.z = std::max(face.x, face.z - margin);
        face.w = std::max(face.y, face.w - margin);
    }
}

bool ff8_worldmap_adjust_strip_uvs(const nvertex *drawn_vertices, uint32_t vertexcount, const uint16_t *indices, uint32_t count, FF8WorldMapStrip strip, std::vector<nvertex> &adjusted)
{
    if (strip == FF8WorldMapStrip::None)
        return false;
    if (!drawn_vertices || !indices || count % 3 != 0)
    {
        ffnx_unexpected_once("Invalid FF8 world-map strip triangle list\n");
        return false;
    }

    // Strip pieces are found on their whole-texel UVs: take the polygon table's inset back out
    const auto texel_uv = [](float uv) {
        const float texel = std::floor(uv * 256.0f);
        return uv * 256.0f - texel == float(polygon_uv_inset) ? texel / 256.0f : uv;
    };
    std::vector<nvertex> texel_vertices(drawn_vertices, drawn_vertices + vertexcount);
    for (nvertex &vertex : texel_vertices)
    {
        vertex.u = texel_uv(vertex.u);
        vertex.v = texel_uv(vertex.v);
    }
    const nvertex *vertices = texel_vertices.data();

    const float min_u = strip == FF8WorldMapStrip::Road ? 32.0f : 0.0f;
    std::vector<uint8_t> usage(vertexcount);
    for (uint32_t triangle = 0; triangle < count; triangle += 3)
    {
        bool selected = true;
        for (uint32_t corner = 0; corner < 3; ++corner)
        {
            const uint16_t index = indices[triangle + corner];
            if (index >= vertexcount)
            {
                ffnx_unexpected_once("Invalid FF8 world-map strip vertex index\n");
                return false;
            }
            const float u = vertices[index].u * 256.0f;
            const float v = vertices[index].v * 256.0f;
            // Roads and rails occupy separate tiles and use different palettes.
            selected &= u >= min_u && u <= min_u + 31.0f && v >= 0.0f && v <= 15.0f && u == std::trunc(u) && v == std::trunc(v);
        }
        for (uint32_t corner = 0; corner < 3; ++corner)
            usage[indices[triangle + corner]] |= selected ? 1 : 2;
    }

    using Position = std::array<float, 4>;
    std::map<Position, std::array<float, 2>> joins;
    for (uint32_t index = 0; index < vertexcount; ++index)
    {
        if (!(usage[index] & 1))
            continue;
        const nvertex &vertex = vertices[index];
        if (usage[index] == 3 || !std::isfinite(vertex._.x) || !std::isfinite(vertex._.y) || !std::isfinite(vertex._.z) || !std::isfinite(vertex.color.w))
        {
            ffnx_unexpected_once("Unexpected FF8 world-map strip vertex sharing or position\n");
            return false;
        }
        const float v = vertex.v * 256.0f;
        const Position position = {vertex._.x, vertex._.y, vertex._.z, vertex.color.w};
        auto join = joins.try_emplace(position, std::array<float, 2>{v, v}).first;
        join->second[0] = std::min(join->second[0], v);
        join->second[1] = std::max(join->second[1], v);
    }
    if (joins.empty())
        return false;

    adjusted.assign(drawn_vertices, drawn_vertices + vertexcount);
    for (uint32_t index = 0; index < vertexcount; ++index)
    {
        if (usage[index] != 1)
            continue;
        nvertex &vertex = adjusted[index];
        const float v = vertices[index].v * 256.0f;
        const Position position = {vertex._.x, vertex._.y, vertex._.z, vertex.color.w};
        const auto &join = joins.at(position);
        float inset = 0.0f;
        // Flipped pieces must agree under V -> 16 - V. Some authored cuts already do.
        if (v == 0.0f || v == 15.0f || (join[0] < 8.0f && join[1] > 8.0f && join[0] + join[1] == 15.0f))
            inset = 0.5f;
        vertex.u = vertices[index].u + 0.5f / 256.0f;
        vertex.v = (v + inset) / 256.0f;
    }

    if (strip == FF8WorldMapStrip::Rail)
    {
        using Endpoint = std::array<float, 6>;
        using Edge = std::array<Endpoint, 2>;
        struct RailEdge
        {
            uint32_t triangle;
            uint16_t a, b;
            uint32_t uses;
        };
        std::map<Edge, RailEdge> edges;
        std::vector<uint32_t> components(count / 3);
        for (uint32_t triangle = 0; triangle < count / 3; ++triangle)
            components[triangle] = triangle;
        for (uint32_t triangle = 0; triangle < count / 3; ++triangle)
        {
            if (usage[indices[triangle * 3]] != 1)
                continue;
            for (uint32_t corner = 0; corner < 3; ++corner)
            {
                const uint16_t a = indices[triangle * 3 + corner];
                const uint16_t b = indices[triangle * 3 + (corner + 1) % 3];
                const auto endpoint = [](const nvertex &vertex) { return Endpoint{vertex._.x, vertex._.y, vertex._.z, vertex.color.w, vertex.u, vertex.v}; };
                Edge edge = {endpoint(vertices[a]), endpoint(vertices[b])};
                if (edge[1] < edge[0])
                    std::swap(edge[0], edge[1]);
                auto [entry, inserted] = edges.try_emplace(edge, RailEdge{triangle, a, b, 1});
                if (inserted)
                    continue;
                ++entry->second.uses;
                const uint32_t from = components[triangle];
                const uint32_t to = components[entry->second.triangle];
                if (from != to)
                    for (auto &component : components)
                        if (component == from)
                            component = to;
            }
        }

        std::map<uint32_t, std::vector<std::array<uint16_t, 2>>> boundaries;
        for (const auto &[key, edge] : edges)
        {
            const nvertex &a = vertices[edge.a], &b = vertices[edge.b];
            if (edge.uses == 1 && a.v == b.v && (a.v == 0.0f || a.v == 15.0f / 256.0f))
                boundaries[components[edge.triangle]].push_back({edge.a, edge.b});
        }
        for (uint32_t triangle = 0; triangle < count / 3; ++triangle)
        {
            if (usage[indices[triangle * 3]] != 1)
                continue;
            const auto boundary = boundaries.find(components[triangle]);
            if (boundary == boundaries.end())
                continue;
            for (uint32_t corner = 0; corner < 3; ++corner)
            {
                const uint16_t index = indices[triangle * 3 + corner];
                const nvertex &vertex = vertices[index];
                if (vertex.v == 0.0f || vertex.v == 15.0f / 256.0f)
                    continue;
                std::array<std::array<float, 3>, 2> points = {};
                std::array<uint32_t, 2> matches = {};
                for (const auto &edge : boundary->second)
                {
                    const nvertex &a = vertices[edge[0]], &b = vertices[edge[1]];
                    if (a.u == b.u || vertex.u < std::min(a.u, b.u) || vertex.u > std::max(a.u, b.u))
                        continue;
                    const uint32_t side = a.v == 0.0f ? 0 : 1;
                    std::array<float, 3> point;
                    if (vertex.u == a.u)
                        point = {a._.x, a._.y, a._.z};
                    else if (vertex.u == b.u)
                        point = {b._.x, b._.y, b._.z};
                    else
                    {
                        const float t = (vertex.u - a.u) / (b.u - a.u);
                        point = {a._.x + t * (b._.x - a._.x), a._.y + t * (b._.y - a._.y), a._.z + t * (b._.z - a._.z)};
                    }
                    if (matches[side] == 0)
                    {
                        points[side] = point;
                        matches[side] = 1;
                    }
                    else if (points[side] != point)
                        matches[side] = 2;
                }
                // Junctions or incomplete strips do not define a unique cross section.
                if (matches[0] != 1 || matches[1] != 1)
                    continue;
                const float dx = points[1][0] - points[0][0], dy = points[1][1] - points[0][1], dz = points[1][2] - points[0][2];
                const float length2 = dx * dx + dy * dy + dz * dz;
                if (length2 == 0.0f)
                    continue;
                const float t = ((vertex._.x - points[0][0]) * dx + (vertex._.y - points[0][1]) * dy + (vertex._.z - points[0][2]) * dz) / length2;
                if (t <= 0.0f || t >= 1.0f)
                    continue;
                adjusted[index].v = (0.5f + 15.0f * t) / 256.0f;
            }
        }
    }
    return true;
}

struct MapBlockPolygon
{
    uint8_t vi[3];
    uint8_t ni[3];
    TexCoord pos[3];
    uint8_t texi, groundType;
    uint16_t flags;
};

int current_polygon = -1;
uint8_t *current_block_data_start = nullptr;
float *maybe_hundred_bak = nullptr;
float psx_floats512[512] = {};

struct WorldMapRailUV
{
    bool valid = false;
    std::array<std::array<float, 2>, 3> corners = {};
};

struct WorldMapPacketUV
{
    uint8_t lost_bits = 0;
    bool recover_precision = false;
    WorldMapRailUV rail;
};

static std::unordered_map<const SsigpuExecutionInstructionTriangle52 *, WorldMapPacketUV> worldmap_packet_uvs;
static std::unordered_map<const SsigpuExecutionInstructionTriangle52 *, WorldMapPacketUV> worldmap_previous_packet_uvs;
static std::vector<WorldMapRailUV> worldmap_block_rail_uvs;
static int *worldmap_normals;
static const uint32_t *worldmap_colors;
using WorldMapBlockFilter = int (*)(uint8_t *, int, void *);
static std::array<WorldMapBlockFilter, 5> worldmap_block_filters;
static std::array<uint32_t, 5> worldmap_block_filter_hooks;
static bool worldmap_recover_precision = false;

static std::vector<WorldMapRailUV> worldmap_source_rail_uvs(const uint8_t *block)
{
    const uint32_t polygon_count = block[0], vertex_count = block[1];
    const auto *polygons = reinterpret_cast<const MapBlockPolygon *>(block + 4);
    const auto *positions = reinterpret_cast<const int16_t *>(block + 4 + polygon_count * sizeof(MapBlockPolygon));
    std::vector<WorldMapRailUV> result(polygon_count);
    std::map<uint8_t, std::vector<uint32_t>> materials;
    for (uint32_t polygon = 0; polygon < polygon_count; ++polygon)
    {
        const auto &source = polygons[polygon];
        if (!(source.flags & 0x20))
            continue;
        bool selected = true;
        for (uint32_t corner = 0; corner < 3; ++corner)
            selected &= source.pos[corner].u <= 31 && source.pos[corner].v <= 15;
        if (selected)
            materials[source.texi].push_back(polygon);
    }
    for (const auto &[material, selected] : materials)
    {
        std::vector<nvertex> vertices;
        std::vector<uint16_t> indices;
        for (const uint32_t polygon : selected)
        {
            const auto &source = polygons[polygon];
            for (uint32_t corner = 0; corner < 3; ++corner)
            {
                if (source.vi[corner] >= vertex_count)
                {
                    ffnx_unexpected_once("Invalid FF8 world-map source strip vertex index\n");
                    return result;
                }
                const int16_t *position = positions + 4 * source.vi[corner];
                nvertex vertex = {};
                vertex._ = {float(position[0]), float(position[1]), float(position[2])};
                vertex.color.w = 1.0f;
                vertex.u = source.pos[corner].u / 256.0f;
                vertex.v = source.pos[corner].v / 256.0f;
                indices.push_back(static_cast<uint16_t>(vertices.size()));
                vertices.push_back(vertex);
            }
        }
        std::vector<nvertex> adjusted;
        if (!ff8_worldmap_adjust_strip_uvs(vertices.data(), static_cast<uint32_t>(vertices.size()), indices.data(), static_cast<uint32_t>(indices.size()), FF8WorldMapStrip::Rail, adjusted))
            continue;
        for (uint32_t polygon = 0; polygon < selected.size(); ++polygon)
        {
            auto &uv = result[selected[polygon]];
            uv.valid = true;
            for (uint32_t corner = 0; corner < 3; ++corner)
                uv.corners[corner] = {adjusted[polygon * 3 + corner].u, adjusted[polygon * 3 + corner].v};
        }
    }
    return result;
}

template <size_t filter> static int worldmap_filter_block(uint8_t *block, int ordering_table, void *out)
{
    uint8_t *saved_block = current_block_data_start;
    const int saved_polygon = current_polygon;
    const bool saved_precision = worldmap_recover_precision;
    auto saved_uvs = std::move(worldmap_block_rail_uvs);
    current_block_data_start = block;
    current_polygon = -1;
    worldmap_recover_precision = filter < 2;
    worldmap_block_rail_uvs = worldmap_source_rail_uvs(block);
    unreplace_function(worldmap_block_filter_hooks[filter]);
    const int result = worldmap_block_filters[filter](block, ordering_table, out);
    rereplace_function(worldmap_block_filter_hooks[filter]);
    worldmap_block_rail_uvs = std::move(saved_uvs);
    worldmap_recover_precision = saved_precision;
    current_polygon = saved_polygon;
    current_block_data_start = saved_block;
    return result;
}

static int *worldmap_set_normals(const int *a, const int *b, int *c, const MapBlockPolygon *polygon)
{
    if (current_block_data_start)
    {
        const uintptr_t begin = reinterpret_cast<uintptr_t>(current_block_data_start + 4);
        const uintptr_t address = reinterpret_cast<uintptr_t>(polygon);
        current_polygon = -1;
        if (address >= begin && address < begin + current_block_data_start[0] * sizeof(MapBlockPolygon) && (address - begin) % sizeof(MapBlockPolygon) == 0)
            current_polygon = static_cast<int>((address - begin) / sizeof(MapBlockPolygon));
        else
            ffnx_unexpected_once("Missing FF8 world-map source polygon at normal submission\n");
    }
    const int *sources[] = {a, b, c};
    for (uint32_t corner = 0; corner < 3; ++corner)
    {
        const int x = sources[corner][0], y = sources[corner][1];
        worldmap_normals[2 * corner] = x;
        worldmap_normals[2 * corner + 1] = y;
    }
    return c;
}

// All five native terrain loops keep the source polygon in EDI at sub_45DFE0.
// The shim adds that provenance without changing the native three-argument ABI.
static __declspec(naked) void worldmap_set_normals_hook()
{
    __asm
    {
		push edi
		push dword ptr [esp + 16]
		push dword ptr [esp + 16]
		push dword ptr [esp + 16]
		call worldmap_set_normals
		add esp, 16
		ret
    }
}

static bool worldmap_rail_packet(const SsigpuExecutionInstructionTriangle52 &packet)
{
    if ((packet.tex_header & 0x19F) != 0x1D || (packet.tex_pos_x6_y9 & 0x7FFF) != (240 << 6))
        return false;
    const TexturePacker::TiledTex tiled(13 * 64, 256, 64, 256, Tim::Bpp4, 0, 240);
    for (const auto &texture : texturePacker.matchTextures(tiled))
    {
        const auto &image = texture.texture();
        if (texture.name().starts_with("world/dat/wmset/section39/") && image.x() <= tiled.x() && image.x() + image.w() >= tiled.x() + 8 && image.y() <= tiled.y() && image.y() + image.h() >= tiled.y() + 16)
            return true;
    }
    return false;
}

static void worldmap_record_packet_uv(SsigpuExecutionInstructionTriangle52 *a1)
{
    if (current_block_data_start == nullptr || current_polygon < 0)
    {
        worldmap_packet_uvs.erase(a1);
        worldmap_previous_packet_uvs.erase(a1);
    }
    else
    {
        MapBlockPolygon *polygon = (MapBlockPolygon *)(current_block_data_start + 4 + current_polygon * sizeof(MapBlockPolygon));
        // Packet padding is also present in unrelated GT3 draws and may contain stale data.
        auto &uv = worldmap_packet_uvs[a1];
        uv.lost_bits = ((polygon->pos[0].u & 1) << 0) | ((polygon->pos[0].v & 1) << 1) | ((polygon->pos[1].u & 1) << 2) | ((polygon->pos[1].v & 1) << 3) | ((polygon->pos[2].u & 1) << 4) | ((polygon->pos[2].v & 1) << 5);
        uv.recover_precision = worldmap_recover_precision && (polygon->flags & 0x60) == 0;
        uv.rail = worldmap_block_rail_uvs[current_polygon];
    }
}

SsigpuExecutionInstructionTriangle52 *enrich_tex_coords_sub_45E3A0(SsigpuExecutionInstructionTriangle52 *a1)
{
    uint32_t *packet = reinterpret_cast<uint32_t *>(a1);
    packet[1] = worldmap_colors[0];
    packet[4] = worldmap_colors[1];
    packet[7] = worldmap_colors[2];
    worldmap_record_packet_uv(a1);
    return a1;
}

ff8_graphics_object *ssigpu_callback_sub_461E00(SsigpuExecutionInstructionTriangle52 *a1)
{
    // The fallback terrain loop draws through sub_45B3B0 before its color-copy call.
    if (getmode_cached()->driver_mode == MODE_WORLDMAP && current_block_data_start && current_polygon >= 0)
        worldmap_record_packet_uv(a1);

    maybe_hundred_bak = nullptr;
    ff8_graphics_object *ret = ((ff8_graphics_object * (*)(SsigpuExecutionInstructionTriangle52 *)) ff8_externals.sub_461E00)(a1);
    float *vertices = maybe_hundred_bak;
    maybe_hundred_bak = nullptr;

    if (getmode_cached()->driver_mode != MODE_WORLDMAP)
        return ret;

    const WorldMapPacketUV *uv = nullptr;
    if (const auto current = worldmap_packet_uvs.find(a1); current != worldmap_packet_uvs.end())
        uv = &current->second;
    else if (const auto previous = worldmap_previous_packet_uvs.find(a1); previous != worldmap_previous_packet_uvs.end())
        uv = &previous->second;
    if (uv != nullptr && !(*(int *)ff8_externals.dword_1CA8848) && vertices != nullptr && uv->recover_precision)
    {
        const uint8_t lost_bits = uv->lost_bits;
        vertices[6] = psx_floats512[uint32_t(a1->tex_coord_a.u) * 2 + ((lost_bits >> 0) & 1)];
        vertices[7] = psx_floats512[uint32_t(a1->tex_coord_a.v) * 2 + ((lost_bits >> 1) & 1)];
        vertices[14] = psx_floats512[uint32_t(a1->tex_coord_b.u) * 2 + ((lost_bits >> 2) & 1)];
        vertices[15] = psx_floats512[uint32_t(a1->tex_coord_b.v) * 2 + ((lost_bits >> 3) & 1)];
        vertices[22] = psx_floats512[uint32_t(a1->tex_coord_c.u) * 2 + ((lost_bits >> 4) & 1)];
        vertices[23] = psx_floats512[uint32_t(a1->tex_coord_c.v) * 2 + ((lost_bits >> 5) & 1)];
    }
    if (uv != nullptr && !(*(int *)ff8_externals.dword_1CA8848) && vertices != nullptr && uv->rail.valid && worldmap_rail_packet(*a1))
    {
        for (uint32_t corner = 0; corner < 3; ++corner)
        {
            vertices[8 * corner + 6] = uv->rail.corners[corner][0];
            vertices[8 * corner + 7] = uv->rail.corners[corner][1];
        }
    }

    return ret;
}

float *ssigpu_sub_461220(float *maybe_hundred)
{
    maybe_hundred_bak = maybe_hundred;

    return ((float *(*)(float *))ff8_externals.sub_461220)(maybe_hundred);
}

static int worldmap_build_packets()
{
    // Generation replays the preceding ordering table before building the next one.
    // Paused frames instead replay the latest bank without entering this function.
    worldmap_previous_packet_uvs.clear();
    worldmap_packet_uvs.swap(worldmap_previous_packet_uvs);
    maybe_hundred_bak = nullptr;
    return reinterpret_cast<int (*)()>(ff8_externals.worldmap_with_fog_sub_53FAC0)();
}

int pubintro_psxvram_buffer_init_sub_45B310()
{
    if (trace_all)
        ffnx_trace("%s\n", __func__);

    int ret = ((int (*)())ff8_externals.sub_45B310)();

    // Texel 255 is inside a 256-wide page, not its exclusive outer boundary.
    // Each UV sits inside its texel: exactly on the edge, nearest sampling can take the previous texel.
    for (int i = 0; i < 256; ++i)
    {
        ff8_externals.psx_floats1[i] = float((double(i) + polygon_uv_inset) / 256.0);
    }

    for (int i = 0; i < 512; ++i)
    {
        psx_floats512[i] = float(double(i) / 512.0);
    }

    return ret;
}

void uv_patch_init()
{
    /* We hook a lot of stuff here to bring back full precision in texture UVs
	 * - We need the UVs directly from the game data. To obtain this,
	 *   we get the current block data and the current polygon from the game.
	 * - The game stores the UVs divided by 2, so we remember the forgotten bits
	 *   by packet address for both live generations, including running and paused replays.
	 * - And when the game uses the UVs from the SSIGPU instruction, we alter
	 *   the computation of U and V using the forgotten bits.
	 */

    const uint32_t set_normals = get_relative_call(ff8_externals.worldmap_fog_filter_polygons_in_block_1, FF8_US_VERSION ? 0x3FB : 0x40F);
    worldmap_normals = reinterpret_cast<int *>(get_absolute_value(set_normals, 0xF));
    worldmap_colors = reinterpret_cast<const uint32_t *>(get_absolute_value(ff8_externals.sub_45E3A0, 0x6));
    worldmap_block_filters = {reinterpret_cast<WorldMapBlockFilter>(ff8_externals.worldmap_fog_filter_polygons_in_block_1), reinterpret_cast<WorldMapBlockFilter>(ff8_externals.worldmap_fog_filter_polygons_in_block_2), reinterpret_cast<WorldMapBlockFilter>(get_relative_call(ff8_externals.sub_53C750, FF8_US_VERSION ? 0x424 : 0x432)), reinterpret_cast<WorldMapBlockFilter>(ff8_externals.worldmap_no_fog_filter_polygons_in_block), reinterpret_cast<WorldMapBlockFilter>(ff8_externals.worldmap_fog_filter_polygons_fallback)};
    worldmap_block_filter_hooks[0] = replace_function(reinterpret_cast<uint32_t>(worldmap_block_filters[0]), worldmap_filter_block<0>);
    worldmap_block_filter_hooks[1] = replace_function(reinterpret_cast<uint32_t>(worldmap_block_filters[1]), worldmap_filter_block<1>);
    worldmap_block_filter_hooks[2] = replace_function(reinterpret_cast<uint32_t>(worldmap_block_filters[2]), worldmap_filter_block<2>);
    worldmap_block_filter_hooks[3] = replace_function(reinterpret_cast<uint32_t>(worldmap_block_filters[3]), worldmap_filter_block<3>);
    worldmap_block_filter_hooks[4] = replace_function(reinterpret_cast<uint32_t>(worldmap_block_filters[4]), worldmap_filter_block<4>);
    replace_function(set_normals, worldmap_set_normals_hook);
    replace_function(ff8_externals.sub_45E3A0, enrich_tex_coords_sub_45E3A0);
    replace_call(ff8_externals.sub_461E00 + 0x50, ssigpu_sub_461220);
    for (uint32_t *callbacks : {ff8_externals.ssigpu_callbacks_1, ff8_externals.ssigpu_callbacks_3})
    {
        for (uint32_t instruction = 0x34; instruction <= 0x37; ++instruction)
            if (callbacks[instruction] == ff8_externals.sub_461E00)
                callbacks[instruction] = uint32_t(ssigpu_callback_sub_461E00);
    }

    replace_call(ff8_externals.worldmap_main_loop + (FF8_US_VERSION ? 0x134 : 0x137), worldmap_build_packets);
    replace_call(ff8_externals.pubintro_init + 0x91, pubintro_psxvram_buffer_init_sub_45B310);
}
