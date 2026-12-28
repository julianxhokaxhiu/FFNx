// SPDX-License-Identifier: GPL-3.0-only
#include "font_rasterizer.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H

namespace ff7::menu_font
{
struct Rasterizer::Face
{
    const uint8_t *bytes = nullptr;
    size_t size = 0;
    unsigned weight = 0;
    std::map<uint32_t, uint8_t> profiles;
    FT_Library library = nullptr;
    FT_Face font = nullptr;

    ~Face()
    {
        if (font)
            FT_Done_Face(font);
        if (library)
            FT_Done_FreeType(library);
    }
};

Rasterizer::Rasterizer() = default;
Rasterizer::~Rasterizer() = default;

bool Rasterizer::open(const unsigned char *bytes, size_t size, int weight)
{
    face.reset();
    auto next = std::make_unique<Face>();
    if (!bytes || !size || size > 32 * 1024 * 1024 || weight < 1 || weight > 1000)
        return false;
    if (FT_Init_FreeType(&next->library) || FT_New_Memory_Face(next->library, bytes, static_cast<FT_Long>(size), 0, &next->font))
        return false;
    auto font = next->font;
    if (!FT_IS_SCALABLE(font) || FT_Select_Charmap(font, FT_ENCODING_UNICODE))
        return false;

    if (FT_HAS_MULTIPLE_MASTERS(font))
    {
        FT_MM_Var *variation = nullptr;
        if (FT_Get_MM_Var(font, &variation))
            return false;
        std::vector<FT_Fixed> coordinates(variation->num_axis);
        for (unsigned i = 0; i < variation->num_axis; ++i)
        {
            const auto &axis = variation->axis[i];
            coordinates[i] = axis.tag == FT_MAKE_TAG('w', 'g', 'h', 't') ? std::clamp(FT_Fixed(weight * 65536), axis.minimum, axis.maximum) : axis.def;
        }
        FT_Error error = FT_Set_Var_Design_Coordinates(font, variation->num_axis, coordinates.data());
        FT_Done_MM_Var(next->library, variation);
        if (error)
            return false;
    }
    next->bytes = bytes;
    next->size = size;
    next->weight = unsigned(weight);
    face = std::move(next);
    return true;
}

namespace
{
// KFP1 uses little-endian integers. The two tags detect mismatched assets
// and accidental corruption. They are not authentication checks.
uint32_t tag(const uint8_t *bytes, size_t length)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < length; ++i)
        hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}

uint32_t read16(const uint8_t *p)
{
    return p[0] | (uint32_t(p[1]) << 8);
}

uint32_t read32(const uint8_t *p)
{
    return read16(p) | (read16(p + 2) << 16);
}

constexpr int edgeBias[] = {0, 0, 16, -16, 32, -32, 48, 16, 32, 48, 64, -48};
} // namespace

bool Rasterizer::setProfileTable(const uint8_t *data, size_t size)
{
    if (!face || !data || size < 16 || std::memcmp(data, "KFP1", 4) != 0)
        return false;
    const size_t count = read16(data + 10);
    if (size != 16 + 4 * count || read16(data + 8) != face->weight || read32(data + 4) != tag(face->bytes, face->size) || read32(data + 12) != tag(data + 16, size - 16))
        return false;

    // Validate the entire table before replacing the previous selection.
    std::map<uint32_t, uint8_t> profiles;
    for (size_t i = 0; i < count; ++i)
    {
        const uint8_t *entry = data + 16 + 4 * i;
        const uint32_t code = read16(entry), side = entry[2], profile = entry[3];
        const uint32_t key = (side << 16) | code;
        if (code < 0xAC00 || code > 0xD7A3 || side < 16 || side > 192 || !profile || profile >= std::size(edgeBias) || (!profiles.empty() && profiles.rbegin()->first >= key))
            return false;
        profiles.emplace_hint(profiles.end(), key, uint8_t(profile));
    }
    face->profiles.swap(profiles);
    return true;
}

std::vector<uint8_t> Rasterizer::rasterize(unsigned unicode, int side)
{
    if (!face || unicode < 0xAC00 || unicode > 0xD7A3 || side < 16 || side > 192)
        return {};

    // Baseline, em size, margins and shadow are expressed in a 64-unit FF7 font cell.
    auto scaled = [side](int units) { return (units * side + 32) / 64; };
    auto font = face->font;
    const auto entry = face->profiles.find((unsigned(side) << 16) | unicode);
    const int profile = entry == face->profiles.end() ? 0 : entry->second;
    const int flags = FT_LOAD_NO_BITMAP | (profile == 1 ? FT_LOAD_NO_HINTING : FT_LOAD_DEFAULT);
    const auto index = FT_Get_Char_Index(font, unicode);
    if (!index || FT_Set_Pixel_Sizes(font, 0, scaled(55)) || FT_Load_Glyph(font, index, flags) || FT_Render_Glyph(font->glyph, FT_RENDER_MODE_NORMAL))
        return {};

    const auto &bitmap = font->glyph->bitmap;
    if (!bitmap.buffer || bitmap.pixel_mode != FT_PIXEL_MODE_GRAY || bitmap.pitch <= 0 || bitmap.width > unsigned(side) || bitmap.rows > unsigned(side))
        return {};

    int left = bitmap.width, solid = bitmap.width, right = 0;
    for (int y = 0; y < int(bitmap.rows); ++y)
        for (int x = 0; x < int(bitmap.width); ++x)
        {
            int v = bitmap.buffer[y * bitmap.pitch + x];
            if (v)
            {
                left = std::min(left, x);
                right = std::max(right, x + 1);
            }
            // Account for both the intensity and the coverage of the left edge.
            if (v * v >= 180 * 255)
                solid = std::min(solid, x);
        }
    if (left >= right || solid == int(bitmap.width))
        return {};

    const int dx = std::max(std::max(1, scaled(1)) - left, scaled(2) - solid);
    const int dy = scaled(50) - font->glyph->bitmap_top;
    const int radius = std::max(1, scaled(5));
    if (dy < 0 || right + dx > side || dy + int(bitmap.rows) > side)
        return {};

    std::vector<uint8_t> coverage(side * side), shadow(side * side);
    for (int y = 0; y < int(bitmap.rows); ++y)
        std::copy_n(bitmap.buffer + y * bitmap.pitch + left, right - left, coverage.data() + (dy + y) * side + dx + left);

    // Reject faint fringes before casting the lower-right shadow. This keeps
    // the counters of small Hangul syllables from filling with dark pixels.
    constexpr int kernel[] = {-12, -7, -9, 4, 128, 3, -8, -4, -12};
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x)
        {
            int v = coverage[y * side + x];
            if (v <= 65)
                continue;
            int sum = 0;
            for (int j = -1; j <= 1; ++j)
                for (int i = -1; i <= 1; ++i)
                    if (unsigned(y + j) < unsigned(side) && unsigned(x + i) < unsigned(side))
                        sum += kernel[4 + j * 3 + i] * coverage[(y + j) * side + x + i];

            if (v < 185 && sum < 10100)
                continue;
            if (x + radius >= side || y + radius >= side)
                return {};
            for (int j = 1; j <= radius; ++j)
                std::fill_n(shadow.data() + (y + j) * side + x + 1, radius, uint8_t{1});
        }

    // Apply a pack's optional edge adjustment after building the shadow.
    // A change in edge brightness must not shift the baseline or advance.
    auto intensity = [&](int i) { return side >= 32 ? std::clamp((8 * coverage[i] - 3 * 150 + 2) / 5, 0, 255) : int(coverage[i]); };
    auto alpha = [&](int i, int v) { return (230 * v + 127) / 255 + shadow[i] * ((231 * (255 - v) + 127) / 255); };
    const int bias = edgeBias[profile];
    std::vector<uint8_t> bgra(side * side * 4);
    for (int i = 0; i < side * side; ++i)
    {
        const int original = intensity(i);
        int v = original;
        if (bias && v && v < 255)
        {
            const int delta = (std::abs(bias) * v * (255 - v) + 8128) / 16256;
            v = std::clamp(v + (bias < 0 ? -delta : delta), 0, 255);
        }
        // Profiles 7-10 can brighten the interior, but must preserve the
        // left and right edges of this scanline at both coverage levels.
        if (profile >= 7 && v > original)
        {
            const int start = i / side * side;
            for (int level : {96, 150})
            {
                const int cut = level * 255 - 127;
                if (original * alpha(i, original) >= cut || v * alpha(i, v) < cut)
                    continue;
                auto visible = [&](int j) {
                    const int value = intensity(j);
                    return value * alpha(j, value) >= cut;
                };
                int leftEdge = i - 1, rightEdge = i + 1;
                while (leftEdge >= start && !visible(leftEdge))
                    --leftEdge;
                while (rightEdge < start + side && !visible(rightEdge))
                    ++rightEdge;
                if (leftEdge < start || rightEdge >= start + side)
                {
                    v = original;
                    break;
                }
            }
        }
        bgra[4 * i] = bgra[4 * i + 1] = bgra[4 * i + 2] = uint8_t(v);
        bgra[4 * i + 3] = uint8_t(alpha(i, v));
    }
    return bgra;
}
} // namespace ff7::menu_font
