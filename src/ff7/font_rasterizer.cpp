// SPDX-License-Identifier: GPL-3.0-only
#include "font_rasterizer.h"
#include <algorithm>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H

namespace ff7::menu_font
{
struct Rasterizer::Face
{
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
    face = std::move(next);
    return true;
}

std::vector<uint8_t> Rasterizer::rasterize(unsigned unicode, int side)
{
    if (!face || unicode < 0xAC00 || unicode > 0xD7A3 || side < 16 || side > 192)
        return {};

    // Baseline, em size, margins and shadow are expressed in a 64-unit FF7 font cell.
    auto scaled = [side](int units) { return (units * side + 32) / 64; };
    auto font = face->font;
    const auto index = FT_Get_Char_Index(font, unicode);
    if (!index || FT_Set_Pixel_Sizes(font, 0, scaled(55)) || FT_Load_Glyph(font, index, FT_LOAD_NO_BITMAP) || FT_Render_Glyph(font->glyph, FT_RENDER_MODE_NORMAL))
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

    std::vector<uint8_t> bgra(side * side * 4);
    for (int i = 0; i < side * side; ++i)
    {
        // Increase edge contrast around coverage 150 only at larger scales.
        int v = side >= 32 ? std::clamp((8 * coverage[i] - 3 * 150 + 2) / 5, 0, 255) : coverage[i];
        bgra[4 * i] = bgra[4 * i + 1] = bgra[4 * i + 2] = uint8_t(v);
        bgra[4 * i + 3] = uint8_t((230 * v + 127) / 255 + shadow[i] * ((231 * (255 - v) + 127) / 255));
    }
    return bgra;
}
} // namespace ff7::menu_font
