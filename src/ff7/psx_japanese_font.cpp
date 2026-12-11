#include "psx_japanese_font.h"

#include <algorithm>
#include <array>
#include <cmrc/cmrc.hpp>
#include <cstdio>
#include <span>
#include <string>
#include <zlib.h>

#include "../cfg.h"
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
    if (data.size() - offset != 2 || read_u16(data, offset) != 0)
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

static std::optional<ff7::PsxJapaneseWindow> psx_japanese_window;

void restore_psx_menu_font(ff7_tex_header *header)
{
    if (!ff7_psx_mode)
        return;

    const bool window_font = _stricmp(header->file.pc_name, "menu/btl_win_h") == 0;
    const bool western_font = !ff7_japanese_edition && !ff7_multibyte_font;
    if (!window_font && (!western_font || _stricmp(header->file.pc_name, "menu/usfont_l")))
        return;

    const auto &format = header->tex_format;
    if (!header->image_data || !format.use_palette || format.width != 256 || format.height != 256 || format.bytesperpixel != 1 || format.palette_size != 256 || header->palettes != 16 || header->palette_entries != 16)
    {
        ffnx_error("Could not restore PSX menu font: incompatible font texture\n");
        return;
    }

    const auto *window = get_psx_japanese_window();
    if (!ff7_japanese_edition)
    {
        static const auto western_window = []() -> std::optional<ff7::PsxJapaneseWindow> {
            std::string path = std::string(basedir) + R"(\data\kernel\WINDOW.BIN)";
            file_context context = {};
            context.mode = FF7_FMODE_READ;
            auto *file = open_file(&context, path.data());
            if (!file)
                return std::nullopt;

            const uint32_t size = get_filesize(file);
            constexpr uint32_t max_size = 3 * (6 + UINT16_MAX) + 2;
            if (!size || size > max_size)
            {
                ffnx_error("Could not restore Western PSX font: invalid window archive size\n");
                close_file(file);
                return std::nullopt;
            }
            std::vector<uint8_t> bytes(size);
            const bool read = read_file(size, bytes.data(), file) != 0;
            close_file(file);
            if (!read)
                return std::nullopt;

            std::string error;
            auto decoded = ff7::decode_window(bytes, error, 2);
            if (!decoded)
                ffnx_error("Could not restore Western PSX font: %s\n", error.c_str());
            return decoded;
        }();
        window = western_window ? &*western_window : nullptr;
    }
    if (!window)
    {
        if (ff7_japanese_edition)
            ffnx_error("Could not restore PSX menu font: Japanese window archive is not loaded\n");
        return;
    }

    const auto restore = [header](const std::vector<uint8_t> &image, size_t x, size_t y, size_t width, size_t height) {
        for (size_t row = y; row < y + height; ++row)
            for (size_t column = x; column < x + width; ++column)
                header->image_data[row * 256 + column] = (image[544 + row * 128 + column / 2] >> (4 * (column & 1))) & 15;
    };
    if (window_font)
    {
        std::array<uint8_t, 24 * (13 + 4)> cursor;
        size_t offset = 0;
        for (size_t y = 8; y < 21; ++y, offset += 24)
            std::copy_n(header->image_data + y * 256 + 224, 24, cursor.data() + offset);
        for (size_t y = 76; y < 80; ++y, offset += 24)
            std::copy_n(header->image_data + y * 256 + 26, 24, cursor.data() + offset);
        if (md5_hash(cursor.data(), cursor.size()) == "45fe8a7d19ce52fdcee70f37f04583df")
        {
            // The PC draws the hand and its shadow separately, overlapping at row 12.
            const auto &image = window->images[0];
            for (size_t y = 0; y < 16; ++y)
                for (size_t x = 0; x < 24; ++x)
                {
                    const size_t u = 224 + x, v = 8 + y;
                    const uint8_t index = (image[544 + v * 128 + u / 2] >> (4 * (u & 1))) & 15;
                    if (y < 13)
                        header->image_data[(8 + y) * 256 + 224 + x] = index == 13 ? 0 : index;
                    if (y >= 12)
                        header->image_data[(76 + y - 12) * 256 + 26 + x] = index == 13 ? 15 : 0;
                }
        }
        else if (trace_all || trace_loaders)
            ffnx_trace("FF7 PSX cursor: preserving custom menu/btl_win_h cursor artwork.\n");

        // Numeric sprites use a separate ten-cell strip, not the text font.
        restore(window->images[0], 136, 0, 80, 8);
        restore(window->images[0], 144, 32, 16, 32);
        if (western_font)
            restore(window->images[0], 128, 128, 128, 128);
    }
    else
    {
        std::fill_n(header->image_data, 256 * 256, 0);
        restore(window->images[1], 0, 0, 256, 252);
    }
}

bool use_psx_japanese_font()
{
    return ff7_japanese_edition && ff7_psx_mode;
}

const ff7::PsxJapaneseWindow *get_psx_japanese_window()
{
    return psx_japanese_window ? &*psx_japanese_window : nullptr;
}

std::vector<uint32_t> load_psx_button_atlas()
{
    if (const auto *window = get_psx_japanese_window())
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

void load_psx_japanese_window()
{
    psx_japanese_window.reset();
    if (!use_psx_japanese_font())
        return;

    const std::string path = std::string(basedir) + R"(\data\lang-ja\kernel\window_psx.bin)";
    const auto embedded = cmrc::FFNx::get_filesystem().open("misc/psx/window_ja.bin");
    const std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t *>(embedded.begin()), embedded.size());
    std::string error;
    psx_japanese_window = ff7::load_psx_japanese_window(path.c_str(), bytes, error);
    if (!psx_japanese_window)
        ffnx_error("Could not load Japanese PSX font (%s): %s\n", path.c_str(), error.c_str());
}
