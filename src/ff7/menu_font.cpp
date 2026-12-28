// SPDX-License-Identifier: GPL-3.0-only
#include "../renderer.h"
#include "../log.h"
#include "menu_font.h"
#include "font_rasterizer.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <fstream>
#include <map>

namespace ff7::menu_font
{
namespace
{
constexpr int columns = 8;
constexpr int cells = columns * columns;
constexpr int slots = 6 * 256;

struct Atlas
{
    uint16_t texture = 0;
    std::array<int, cells> right{};
};

struct Cache
{
    int side = 0;
    std::map<int, Atlas> pages;

    void release()
    {
        for (auto &[page, atlas] : pages)
            if (atlas.texture)
                newRenderer.deleteTexture(atlas.texture);
        pages.clear();
    }
};

struct MenuFont
{
    std::vector<uint8_t> bytes;
    Rasterizer rasterizer;
    std::array<int, slots> mapping{};
    std::vector<unsigned> codes;
    Cache sizes[2];

    // Build only the pages that a menu actually uses. Aliases share a single tile.
    Atlas &get(int kind, int side, int page)
    {
        auto &cache = sizes[kind];
        if (cache.side != side)
        {
            cache.release();
            cache.side = side;
        }
        auto [it, inserted] = cache.pages.try_emplace(page);
        Atlas &atlas = it->second;
        if (!inserted)
            return atlas;

        const int stride = side + 2; // transparent gutter on every edge
        const int width = columns * stride;
        std::vector<uint8_t> image(width * width * 4);
        for (int cell = 0; cell < cells && page * cells + cell < int(codes.size()); ++cell)
        {
            auto tile = rasterizer.rasterize(codes[page * cells + cell], side);
            if (tile.empty())
                continue;
            for (int y = 0; y < side; ++y)
            {
                const int offset = (cell / columns * stride + 1 + y) * width + cell % columns * stride + 1;
                std::copy_n(tile.data() + y * side * 4, side * 4, image.data() + offset * 4);
                for (int x = side; x > atlas.right[cell]; --x)
                    if (tile[4 * (y * side + x) - 1])
                        atlas.right[cell] = x;
            }
        }
        const auto id = newRenderer.createTexture(image.data(), width, width);
        if (id && id < UINT16_MAX)
            atlas.texture = uint16_t(id);
        return atlas;
    }
};

std::unique_ptr<MenuFont> current;

bool validFilename(const std::string &name)
{
    return !name.empty() && name != "." && name != ".." && name.find_first_of("/\\:") == std::string::npos && name.find('\0') == std::string::npos;
}

bool loadProfiles(Rasterizer &rasterizer, const std::string &directory, const std::string &name)
{
    if (!validFilename(name))
        return false;
    std::ifstream input(directory + name, std::ios::binary | std::ios::ate);
    const std::streamoff size = input.tellg();
    // KFP1 has a 16-byte header and a 16-bit count of four-byte records.
    if (size < 16 || size > 16 + 4 * UINT16_MAX)
        return false;
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    return input.seekg(0).read(reinterpret_cast<char *>(bytes.data()), size) && rasterizer.setProfileTable(bytes.data(), bytes.size());
}

int slot(std::string_view key)
{
    unsigned code = 0;
    auto result = std::from_chars(key.data(), key.data() + key.size(), code, 16);
    if (result.ec != std::errc{} || result.ptr != key.data() + key.size())
        return -1;
    if (key.size() == 2 && code < 0xF8)
        return int(code);
    if (key.size() == 4 && code >= 0xFA00 && code <= 0xFEFF && (code & 255) != 255 && !(code >= 0xFDF0 && code <= 0xFDFD))
        return int(code - 0xF900);
    return -1;
}

// Handle a single intact quad or one of the independent triangles emitted
// by the deferred sorter. Never infer text order from the order of draws.
uint16_t replaceGlyph(int page, nvertex *v, unsigned length, int scale)
{
    float x = v[0]._.x, y = v[0]._.y, right = x, bottom = y;
    float u = v[0].u, t = v[0].v, uEnd = u, tEnd = t;
    for (unsigned i = 1; i < length; ++i)
    {
        x = std::min(x, v[i]._.x);
        y = std::min(y, v[i]._.y);
        right = std::max(right, v[i]._.x);
        bottom = std::max(bottom, v[i]._.y);
        u = std::min(u, v[i].u);
        t = std::min(t, v[i].v);
        uEnd = std::max(uEnd, v[i].u);
        tEnd = std::max(tEnd, v[i].v);
    }

    const float height = bottom - y;
    const float fraction = (uEnd - u) * 16;
    if (!(height == 16 || height == 20) || !(u >= 0 && uEnd <= 1 && t >= 0 && tEnd <= 1 && fraction > 0 && fraction <= 1))
        return 0;
    if (tEnd - t != 1.0f / 16 || std::floor(16 * u) != 16 * u || std::floor(16 * t) != 16 * t || std::abs(right - x - height * fraction) > 0.01f)
        return 0;

    const int id = current->mapping[page * 256 + int(16 * t) * 16 + int(16 * u)] - 1;
    if (id < 0)
        return 0;

    const int side = int(height) * scale;
    const int cell = id % cells;
    auto &atlas = current->get(height == 20, side, id / cells);
    // The JP executable can draw less than one cell. Keep its original glyph
    // if even the replacement's shadow would be cut off at that width.
    if (!atlas.texture || !atlas.right[cell] || atlas.right[cell] > fraction * side)
        return 0;

    const int stride = side + 2;
    const float dx = std::round(x * scale) / scale - x;
    const float dy = std::round(y * scale) / scale - y;
    for (unsigned i = 0; i < length; ++i)
    {
        v[i]._.x += dx;
        v[i]._.y += dy;
        v[i].u = (cell % columns * stride + 1 + (v[i].u - u) * 16 * side) / (columns * stride);
        v[i].v = (cell / columns * stride + 1 + (v[i].v - t) * 16 * side) / (columns * stride);
    }
    return atlas.texture;
}
} // namespace

bool active()
{
    return current != nullptr;
}

void clear()
{
    if (current)
    {
        for (auto &cache : current->sizes)
            cache.release();
        current.reset();
    }
}

void configure(const toml::table *config, const std::string &directory)
{
    clear();
    if (!config)
        return;

    auto file = (*config)["file"].value_or(std::string{});
    auto weight = (*config)["weight"].value<int>();
    auto glyphs = (*config)["glyphs"].as_table();
    if ((config->contains("weight") && !weight) || !validFilename(file) || !glyphs || glyphs->empty() || glyphs->size() > slots)
    {
        ffnx_warning("Invalid menu_font settings in FFNx.multibyte.toml\n");
        return;
    }

    auto font = std::make_unique<MenuFont>();
    for (const auto &[key, value] : *glyphs)
    {
        int index = slot(key.str());
        auto code = value.value<int>();
        if (index < 0 || font->mapping[index] || !code || *code < 0xAC00 || *code > 0xD7A3)
        {
            ffnx_warning("Invalid menu_font glyph mapping in FFNx.multibyte.toml\n");
            return;
        }
        auto it = std::find(font->codes.begin(), font->codes.end(), unsigned(*code));
        font->mapping[index] = int(it - font->codes.begin()) + 1;
        if (it == font->codes.end())
            font->codes.push_back(*code);
    }

    std::ifstream input(directory + file, std::ios::binary | std::ios::ate);
    const std::streamoff size = input.tellg();
    if (size <= 0 || size > 32 * 1024 * 1024)
    {
        ffnx_warning("Missing or invalid FF7 menu font: %s\n", file.c_str());
        return;
    }
    font->bytes.resize(size_t(size));
    if (!input.seekg(0).read(reinterpret_cast<char *>(font->bytes.data()), std::streamsize(size)) || !font->rasterizer.open(font->bytes.data(), font->bytes.size(), weight.value_or(600)))
    {
        ffnx_warning("Could not open FF7 menu font: %s\n", file.c_str());
        return;
    }
    if (config->contains("profiles"))
    {
        const auto profiles = (*config)["profiles"].value<std::string>();
        if (!profiles || !loadProfiles(font->rasterizer, directory, *profiles))
            ffnx_warning("Ignoring invalid or mismatched FF7 menu font profiles\n");
    }
    current = std::move(font);
}

bool draw(const char *name, nvertex *vertices, uint32_t vertexCount, uint16_t *indices, uint32_t count, uint16_t texture, bool filter)
{
    if (!current || !texture || texture == UINT16_MAX || !vertices || !indices || !vertexCount || vertexCount > UINT16_MAX || !count)
        return false;
    if (!name || _strnicmp(name, "menu/jafont_", 12) || name[12] < '1' || name[12] > '6' || name[13])
        return false;

    const int scale = newRenderer.getScalingFactor();
    if (scale < 1 || scale > 9)
        return false;

    const bool flat = vertexCount == count && count % 3 == 0;
    if (!flat && (vertexCount % 4 || count != vertexCount / 4 * 6))
        return false;
    const unsigned nv = flat ? 3 : 4;
    const unsigned ni = flat ? 3 : 6;
    for (unsigned i = 0; i < count; ++i)
        if (indices[i] / nv != i / ni)
            return false;

    std::vector<nvertex> copy(vertices, vertices + vertexCount);
    std::vector<uint16_t> textures(vertexCount / nv);
    bool replaced = false;
    for (unsigned i = 0; i < textures.size(); ++i)
    {
        uint16_t id = replaceGlyph(name[12] - '1', &copy[i * nv], nv, scale);
        replaced |= id != 0;
        textures[i] = id ? id : texture;
    }
    if (!replaced)
        return false;

    // Preserve submission order, vertex colors, depth and the current scissor.
    // Rebase each run so mixed original/replacement batches stay linear in size.
    newRenderer.setGameLightData(nullptr);
    std::vector<uint16_t> local(count);
    for (unsigned first = 0; first < textures.size();)
    {
        unsigned end = first + 1;
        while (end < textures.size() && textures[end] == textures[first])
            ++end;
        for (unsigned i = first * ni; i < end * ni; ++i)
            local[i] = uint16_t(indices[i] - first * nv);
        newRenderer.useTexture(textures[first]);
        newRenderer.doTextureFiltering(textures[first] == texture && filter);
        newRenderer.bindVertexBuffer(&copy[first * nv], nullptr, (end - first) * nv);
        newRenderer.bindIndexBuffer(&local[first * ni], (end - first) * ni);
        newRenderer.setPrimitiveType(RendererPrimitiveType::PT_TRIANGLES);
        newRenderer.draw();
        first = end;
    }
    newRenderer.useTexture(texture);
    newRenderer.doTextureFiltering(filter);
    return true;
}
} // namespace ff7::menu_font
