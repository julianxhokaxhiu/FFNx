#include "psx_japanese_font.h"

#include <algorithm>
#include <array>
#include <cmrc/cmrc.hpp>
#include <cstdio>
#include <span>
#include <string>
#include <zlib.h>

#include "../cfg.h"
#include "../common.h"
#include "../ff7.h"
#include "../globals.h"
#include "../log.h"
#include "../utils.h"
#include "defs.h"

CMRC_DECLARE(FFNx);

namespace ff7
{
static uint16_t read_u16(std::span<const uint8_t> data, size_t offset)
{
    return uint16_t(data[offset]) | (uint16_t(data[offset + 1]) << 8);
}

static uint32_t read_u32(std::span<const uint8_t> data, size_t offset)
{
    return uint32_t(read_u16(data, offset)) | (uint32_t(read_u16(data, offset + 2)) << 16);
}

static uint32_t decode_color(uint16_t rgb)
{
    const uint32_t r = (rgb & 31) * 255 / 31;
    const uint32_t g = ((rgb >> 5) & 31) * 255 / 31;
    const uint32_t b = ((rgb >> 10) & 31) * 255 / 31;
    return rgb ? 0xFF000000u | (r << 16) | (g << 8) | b : 0;
}

std::optional<PsxJapaneseGlyph> psx_japanese_glyph(const PsxJapaneseWindow &window, uint16_t letter)
{
    const int prefix = letter >> 8;
    if (prefix && (prefix < 0xFA || prefix > 0xFE))
        return std::nullopt;
    const int page = prefix ? prefix - 0xF9 : 0;
    const uint8_t character = uint8_t(letter);
    static constexpr int offsets[] = {0, 231, 441, 672, 882, 1092, 1302};
    if (character >= offsets[page + 1] - offsets[page])
        return std::nullopt;
    const uint8_t metric = window.spacing[offsets[page] + character];
    return PsxJapaneseGlyph{uint8_t(page), character, uint8_t(metric >> 5), uint8_t(metric & 31)};
}

static std::vector<uint32_t> decode_psx_buttons(const PsxJapaneseWindow &window)
{
    static constexpr struct
    {
        int u, v, palette;
    } sprites[] = {
        {112, 64, 160}, {96, 64, 160}, {144, 64, 160}, {128, 64, 160}, {128, 80, 112}, {96, 80, 112}, {144, 80, 112}, {112, 80, 112}, {112, 96, 112}, {96, 96, 112},
    };
    const auto &ui = window.images[0];
    const auto pixel = [&](int x, int y, int palette) {
        const uint8_t packed = ui[544 + y * 128 + x / 2];
        const int index = (packed >> (4 * (x & 1))) & 15;
        return decode_color(read_u16(ui, 20 + 2 * (palette + index)));
    };
    std::vector<uint32_t> buttons(64 * 64);
    for (size_t button = 0; button < std::size(sprites); ++button)
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
                buttons[(16 * (button / 4) + y) * 64 + 16 * (button % 4) + x] = pixel(sprites[button].u + x, sprites[button].v + y, sprites[button].palette);
    // Rotate the native right-arrow tile for the four directional prompts.
    for (int direction = 0; direction < 4; ++direction)
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
            {
                const int source_x = direction == 0 ? 7 - y : direction == 1 ? y : direction == 2 ? 7 - x : x;
                const int source_y = direction == 0 ? x : direction == 1 ? 7 - x : direction == 2 ? 7 - y : y;
                const int button = 10 + direction;
                // Center the foreground, not the drop shadow that rotates with the tile.
                const int target_x = 4 + x - (direction == 1 ? 1 : 0);
                const int target_y = 4 + y - (direction == 2 ? 1 : 0);
                buttons[(16 * (button / 4) + target_y) * 64 + 16 * (button % 4) + target_x] = pixel(128 + source_x, 8 + source_y, 0);
            }
    return buttons;
}

std::array<std::vector<uint32_t>, 6> decode_psx_japanese_font(const PsxJapaneseWindow &window)
{
    std::array<std::vector<uint32_t>, 6> pages;
    for (size_t page = 0; page < pages.size(); ++page)
    {
        const auto &image = window.images[page < 4 ? 1 : 2];
        const int source_y = page == 1 || page == 3 ? 132 : 0;
        const int rows = page == 0 || page == 2 ? 132 : 120;
        const int palette_bank = page == 2 || page == 3 || page == 5 ? 16 : 0;
        pages[page].resize(256 * 2048);
        for (int color = 0; color < 8; ++color)
            for (int y = 0; y < rows; ++y)
                for (int x = 0; x < 252; ++x)
                {
                    const uint8_t packed = image[544 + (source_y + y) * 128 + x / 2];
                    const int index = (packed >> (4 * (x & 1))) & 15;
                    const uint16_t rgb = read_u16(image, 20 + 2 * (32 * color + palette_bank + index));
                    pages[page][(color * 256 + y) * 256 + x] = decode_color(rgb);
                }
    }
    // The native face-button sprites occupy otherwise unused space in the first atlas.
    const auto buttons = decode_psx_buttons(window);
    for (int y = 0; y < 16; ++y)
        std::copy_n(buttons.data() + y * 64, 64, pages[0].data() + (7 * 256 + 224 + y) * 256);
    const auto &ui = window.images[0];
    // The FE atlas has room below its 120-pixel glyph bank for the original 8x8 UI font.
    for (int color = 0; color < 8; ++color)
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 128; ++x)
            {
                const uint8_t packed = ui[544 + (128 + y) * 128 + (128 + x) / 2];
                const int index = (packed >> (4 * (x & 1))) & 15;
                const uint16_t rgb = read_u16(ui, 20 + 2 * (16 * color + index));
                pages[5][(color * 256 + 128 + y) * 256 + x] = decode_color(rgb);
            }
    return pages;
}

static bool validate_image(std::span<const uint8_t> data, size_t index)
{
    if (data.size() < 20 || read_u32(data, 0) != 0x10 || read_u32(data, 4) != 8)
        return false;

    const uint32_t palette_size = read_u32(data, 8);
    if (palette_size != 524 || data.size() < 8 + palette_size + 12)
        return false;

    const uint16_t palette_width = index == 0 ? 16 : 32;
    const uint16_t palette_height = index == 0 ? 16 : 8;
    if (read_u16(data, 12) != 256 || read_u16(data, 14) != (index == 0 ? 480 : 496) || read_u16(data, 16) != palette_width || read_u16(data, 18) != palette_height)
        return false;

    const size_t image_offset = 8 + palette_size;
    static constexpr uint16_t image_x[] = {960, 896, 832};
    static constexpr uint16_t image_y[] = {256, 256, 388};
    static constexpr uint16_t image_height[] = {256, 252, 120};
    if (read_u16(data, image_offset + 4) != image_x[index] || read_u16(data, image_offset + 6) != image_y[index] || read_u16(data, image_offset + 8) != 64 || read_u16(data, image_offset + 10) != image_height[index])
        return false;

    // These PSX TIMs understate the image block length; LoadImage uses the rectangle instead.
    return data.size() == image_offset + 12 + 64 * image_height[index] * 2;
}

static std::optional<PsxJapaneseWindow> decode_window(std::span<const uint8_t> data, std::string &error, size_t image_count = 3)
{
    PsxJapaneseWindow result;
    size_t offset = 0;
    for (size_t section = 0; section <= image_count; ++section)
    {
        if (data.size() - offset < 6)
        {
            error = "truncated section header";
            return std::nullopt;
        }
        const uint16_t compressed_size = read_u16(data, offset);
        const uint16_t uncompressed_size = read_u16(data, offset + 2);
        const uint16_t type = read_u16(data, offset + 4);
        offset += 6;
        if (!compressed_size || !uncompressed_size || compressed_size > data.size() - offset || type != (section == image_count ? 1 : 0))
        {
            error = "invalid section size or type";
            return std::nullopt;
        }

        std::vector<uint8_t> uncompressed(uncompressed_size);
        z_stream stream = {};
        stream.next_in = const_cast<Bytef *>(data.data() + offset);
        stream.avail_in = compressed_size;
        stream.next_out = uncompressed.data();
        stream.avail_out = uncompressed_size;
        const int init_status = inflateInit2(&stream, 16 + MAX_WBITS);
        if (init_status != Z_OK)
        {
            error = "could not initialize gzip decompression";
            return std::nullopt;
        }
        const int status = inflate(&stream, Z_FINISH);
        const bool valid = status == Z_STREAM_END && stream.total_in == compressed_size && stream.total_out == uncompressed_size;
        inflateEnd(&stream);
        if (!valid)
        {
            error = "invalid gzip section";
            return std::nullopt;
        }
        offset += compressed_size;

        if (section < image_count)
        {
            if (!validate_image(uncompressed, section))
            {
                error = "invalid PSX TIM geometry or palette";
                return std::nullopt;
            }
            result.images[section] = std::move(uncompressed);
        }
        else
        {
            if (uncompressed.size() != result.spacing.size())
            {
                error = "invalid PSX glyph-spacing table";
                return std::nullopt;
            }
            std::copy(uncompressed.begin(), uncompressed.end(), result.spacing.begin());
        }
    }
    // Repacked PC archives can end directly after the final section.
    if (offset != data.size() && (data.size() - offset != 2 || read_u16(data, offset) != 0))
    {
        error = "invalid window archive terminator";
        return std::nullopt;
    }
    return result;
}

static std::optional<PsxJapaneseWindow> load_psx_japanese_window(const char *external_path, std::span<const uint8_t> embedded, std::string &error)
{
    std::vector<uint8_t> external;
    if (fileExists(external_path))
    {
        FILE *file = fopen(external_path, "rb");
        if (!file)
        {
            error = "could not open external window archive";
            return std::nullopt;
        }
        constexpr size_t max_size = 4 * (6 + UINT16_MAX) + 2;
        external.resize(max_size + 1);
        const size_t size = fread(external.data(), 1, external.size(), file);
        const bool failed = ferror(file) != 0;
        const int close_status = fclose(file);
        if (failed || close_status != 0 || size > max_size)
        {
            error = "could not read external window archive or file is too large";
            return std::nullopt;
        }
        external.resize(size);
        return decode_window(external, error);
    }
    return decode_window(embedded, error);
}
} // namespace ff7

static std::optional<ff7::PsxJapaneseWindow> psx_window;

ff7_graphics_object *load_psx_window_graphics(struc_3 *context, ff7_game_obj *game_object, bool text, int cursor_layer)
{
    const auto *window = get_psx_window();
    if (!window)
    {
        ffnx_error("Could not create PSX window graphics: window archive is not loaded\n");
        return nullptr;
    }

    const auto &image = window->images[text ? 1 : 0];
    auto *header = reinterpret_cast<ff7_tex_header *>(common_externals.create_tex_header());
    header->version = 1;
    header->field_C = 1;
    header->field_10 = text ? 30 : 31;
    header->v1_1 = {4, 8, 4, 8};
    header->v1_2 = {8, 32};
    header->color_key = 1;
    header->palettes = 16;
    header->palette_entries = 16;
    header->bpp = 4;
    header->reference_alpha = 255;
    auto &format = header->tex_format;
    format.width = format.height = 256;
    format.bytesperrow = 256;
    format.use_palette = 1;
    format.bitsperindex = format.bitsperpixel = 8;
    format.bytesperpixel = 1;
    format.palette_size = 256;
    format.palettes = 16;
    format.palette_data = static_cast<uint32_t *>(external_calloc(256, sizeof(uint32_t)));
    header->image_data = static_cast<uint8_t *>(external_calloc(256, 256));
    for (size_t index = 0; index < 256; ++index)
    {
        const uint16_t rgb = ff7::read_u16(image, 20 + 2 * index);
        uint32_t color = ff7::decode_color(rgb);
        // Separate PSX cursor foreground and shadow by palette, not by moving pixels.
        if (cursor_layer && bool(rgb & 0x8000) != (cursor_layer == 2))
            color = 0;
        format.palette_data[index] = color;
    }
    const size_t height = (image.size() - 544) / 128;
    for (size_t y = 0; y < height; ++y)
        for (size_t x = 0; x < 256; ++x)
            header->image_data[y * 256 + x] = (image[544 + y * 128 + x / 2] >> (4 * (x & 1))) & 15;
    auto native_context = *context;
    native_context.tex_header = header;
    auto *object = ff7_externals._load_texture(1, 12, &native_context, nullptr, game_object->dx_sfx_something);
    if (!object)
    {
        ffnx_error("Could not create PSX window graphics object\n");
        destroy_tex_header(header);
        return nullptr;
    }
    // Supplied headers are normally caller-owned; transfer this one to the engine.
    object->field_18 = 1;
    return object;
}

bool use_psx_japanese_font()
{
    return ff7_japanese_edition && ff7_psx_mode;
}

const ff7::PsxJapaneseWindow *get_psx_window()
{
    return psx_window ? &*psx_window : nullptr;
}

std::vector<uint32_t> load_psx_button_atlas()
{
    if (const auto *window = get_psx_window())
        return ff7::decode_psx_buttons(*window);

    const auto embedded = cmrc::FFNx::get_filesystem().open("misc/psx/window_ja.bin");
    const std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t *>(embedded.begin()), embedded.size());
    std::string error;
    const auto window = ff7::decode_window(bytes, error);
    if (!window)
    {
        ffnx_error("Could not load native PSX button artwork: %s\n", error.c_str());
        return {};
    }
    return ff7::decode_psx_buttons(*window);
}

void load_psx_window()
{
    psx_window.reset();
    if (!ff7_psx_mode)
        return;

    if (!ff7_japanese_edition)
    {
        std::string path = std::string(basedir) + R"(\data\kernel\WINDOW.BIN)";
        file_context context = {};
        context.mode = FF7_FMODE_READ;
        auto *file = open_file(&context, path.data());
        if (!file)
            return;
        const uint32_t size = get_filesize(file);
        constexpr uint32_t max_size = 3 * (6 + UINT16_MAX) + 2;
        if (!size || size > max_size)
        {
            ffnx_error("Could not load Western PSX window archive: invalid size\n");
            close_file(file);
            return;
        }
        std::vector<uint8_t> bytes(size);
        const bool read = read_file(size, bytes.data(), file) != 0;
        close_file(file);
        if (!read)
            return;
        std::string error;
        psx_window = ff7::decode_window(bytes, error, 2);
        if (!psx_window)
            ffnx_error("Could not load Western PSX window archive: %s\n", error.c_str());
        return;
    }

    const std::string path = std::string(basedir) + R"(\data\lang-ja\kernel\window_psx.bin)";
    const auto embedded = cmrc::FFNx::get_filesystem().open("misc/psx/window_ja.bin");
    const std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t *>(embedded.begin()), embedded.size());
    std::string error;
    psx_window = ff7::load_psx_japanese_window(path.c_str(), bytes, error);
    if (!psx_window)
        ffnx_error("Could not load Japanese PSX font (%s): %s\n", path.c_str(), error.c_str());
}
