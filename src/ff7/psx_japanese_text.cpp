#include "psx_japanese_text.h"

#include "../cfg.h"
#include "../common.h"
#include "../gl.h"
#include "../globals.h"
#include "../log.h"
#include "../patch.h"
#include "../renderer.h"
#include "defs.h"
#include "psx_japanese_font.h"
#include "psx_menu.h"
#include "universal_buttons.h"

#include <algorithm>
#include <cstring>
#include <initializer_list>

struct PsxFontGraphics
{
    ff7_graphics_object *object = nullptr;
    ff7_polygon_set *polygon = nullptr;
    ff7_texture_set *original = nullptr;
    ff7_texture_set *polygon_original = nullptr;
    ff7_texture_set *texture_set = nullptr;
    uint32_t texture = UINT16_MAX;
};

static std::array<PsxFontGraphics, 6> psx_fonts;
static std::array<ff7_graphics_object *, 4> psx_window_ui;
static constexpr int small_text_vertical_inset = 2;
static void install_psx_japanese_save_menu();
static void install_psx_japanese_main_menu();
static void install_psx_japanese_battle_text();
static void install_psx_japanese_battle_square_text();
static void install_psx_japanese_reward_text();
static void install_psx_japanese_small_menus();

void unload_psx_japanese_graphics()
{
    for (auto &object : psx_window_ui)
        ff7_externals.sub_671082(&object);
    for (auto &font : psx_fonts)
    {
        if (font.original)
            font.object->hundred_data->texture_set = reinterpret_cast<texture_set *>(font.original);
        if (font.polygon_original)
            font.polygon->hundred_data->texture_set = reinterpret_cast<texture_set *>(font.polygon_original);
        ff7_externals.sub_671082(&font.object);
        if (font.texture_set)
        {
            delete font.texture_set->ogl.gl_set;
            delete[] font.texture_set->texturehandle;
            delete font.texture_set;
        }
        if (font.texture != UINT16_MAX)
        {
            if (font.texture)
                newRenderer.deleteTexture(font.texture);
            else
                bgfx::destroy(bgfx::TextureHandle{0});
        }
        font = {};
    }
}

void load_psx_japanese_graphics(struc_3 *context, char *template_path, ff7_game_obj *game_object)
{
    if (!use_psx_japanese_font())
        return;
    const auto *window = get_psx_window();
    if (!window)
        return;

    auto pages = ff7::decode_psx_japanese_font(*window);
    for (size_t page = 0; page < psx_fonts.size(); ++page)
    {
        auto &font = psx_fonts[page];
        font.object = ff7_externals._load_texture(1, 12, context, template_path, game_object->dx_sfx_something);
        font.polygon = font.object ? reinterpret_cast<ff7_polygon_set *>(font.object->polygon_set) : nullptr;
        if (!font.object || !font.object->hundred_data || !font.object->hundred_data->texture_set || !font.polygon || !font.polygon->hundred_data || !font.polygon->hundred_data->texture_set)
        {
            ffnx_error("Could not create Japanese PSX font graphics object for page %zu\n", page);
            unload_psx_japanese_graphics();
            return;
        }
        font.original = reinterpret_cast<ff7_texture_set *>(font.object->hundred_data->texture_set);
        font.polygon_original = reinterpret_cast<ff7_texture_set *>(font.polygon->hundred_data->texture_set);
        font.texture = newRenderer.createTexture(reinterpret_cast<uint8_t *>(pages[page].data()), 256, 2048, 0, RendererTextureType::BGRA, true, true, "Japanese PSX font");
        if (font.texture == UINT16_MAX)
        {
            ffnx_error("Could not upload Japanese PSX font page %zu\n", page);
            unload_psx_japanese_graphics();
            return;
        }
        const auto *header = reinterpret_cast<ff7_tex_header *>(font.polygon_original->tex_header);
        const uint32_t count = std::max(std::max(header->palettes, header->palette_index + 1), 8u);
        font.texture_set = new ff7_texture_set(*font.polygon_original);
        font.texture_set->texturehandle = new uint32_t[count];
        std::fill_n(font.texture_set->texturehandle, count, font.texture);
        font.texture_set->ogl.gl_set = font.polygon_original->ogl.gl_set ? new gl_texture_set(*font.polygon_original->ogl.gl_set) : nullptr;
        if (font.texture_set->ogl.gl_set)
            font.texture_set->ogl.gl_set->force_filter = false;
        font.texture_set->ogl.external = true;
        font.texture_set->ogl.width = 256;
        font.texture_set->ogl.height = 2048;
        font.object->hundred_data->texture_set = reinterpret_cast<texture_set *>(font.texture_set);
        font.polygon->hundred_data->texture_set = reinterpret_cast<texture_set *>(font.texture_set);
    }
    install_psx_japanese_save_menu();
    install_psx_japanese_main_menu();
    install_psx_japanese_battle_text();
    install_psx_japanese_battle_square_text();
    install_psx_japanese_reward_text();
    install_psx_japanese_small_menus();
}

void load_psx_window_ui(struc_3 *context, ff7_game_obj *game_object)
{
    if (!ff7_psx_mode)
        return;
    auto native_context = *context;
    for (size_t layer = 0; layer < psx_window_ui.size(); ++layer)
    {
        ff7_externals.engine_set_blendmode_674659(layer == 2 ? 2 : layer == 3 ? 1 : 4, &native_context);
        psx_window_ui[layer] = load_psx_window_graphics(&native_context, game_object, false, layer < 3 ? int(layer) : 0);
        if (!psx_window_ui[layer])
        {
            for (auto &object : psx_window_ui)
                ff7_externals.sub_671082(&object);
            return;
        }
    }
}

void draw_psx_window_ui(ff7_game_obj *game_object)
{
    if (!psx_window_ui[0])
        return;
    const auto blend_mode = current_state.blend_mode;
    const auto native_blend_mode = game_object->field_944->blend_mode;
    for (auto *object : psx_window_ui)
        if (object)
            ff7_externals.engine_draw_graphics_object(object, game_object);
    // Opaque native objects omit the blend-state bit and inherit the previous draw.
    game_object->field_944->blend_mode = native_blend_mode;
    gl_set_blend_func(blend_mode);
}

bool is_psx_window_ui(const graphics_object *object)
{
    if (!object)
        return false;
    for (const auto *layer : psx_window_ui)
        if (object == reinterpret_cast<const graphics_object *>(layer))
            return true;
    return false;
}

void reset_psx_window_ui()
{
    for (auto *object : psx_window_ui)
        if (object)
            ff7_externals.reset_field_54_graphics_object_66E62C(object);
}

static void reset_fonts()
{
    for (const auto &font : psx_fonts)
        if (font.object)
            ff7_externals.reset_field_54_graphics_object_66E62C(font.object);
}

void draw_psx_japanese_graphics(ff7_graphics_object *graphics_object, ff7_game_obj *game_object)
{
    ff7_externals.engine_draw_graphics_object(graphics_object, game_object);
    for (const auto &font : psx_fonts)
        if (font.object)
            ff7_externals.engine_draw_graphics_object(font.object, game_object);
    reset_fonts();
    universal_buttons_draw(game_object);
    universal_buttons_reset();
}

void reset_psx_japanese_graphics(ff7_graphics_object *graphics_object)
{
    ff7_externals.reset_field_54_graphics_object_66E62C(graphics_object);
    reset_fonts();
    universal_buttons_reset();
}

void draw_psx_japanese_field_graphics(ff7_graphics_object *graphics_object, ff7_game_obj *game_object)
{
    const auto [x, y, width, height] = current_state.viewport;
    // PSX dialogue clips to the window interior, including while its text scrolls.
    constexpr uint32_t inset = 3;
    if (width <= 2 * inset || height <= 2 * inset)
    {
        reset_psx_japanese_graphics(graphics_object);
        return;
    }

    ff7_externals.engine_gfx_setviewport_sub_66067A(x + inset, y + inset, width - 2 * inset, height - 2 * inset, game_object);
    draw_psx_japanese_graphics(graphics_object, game_object);
    ff7_externals.engine_gfx_setviewport_sub_66067A(x, y, width, height, game_object);
}

static bool submit_quad(ff7_graphics_object *object, float x, float y, float z, float width, float height, float u, float v, float du, float dv, byte shape, bgra_byte color = {255, 255, 255, 255})
{
    if (!object || !common_externals.draw_graphics_object(1, reinterpret_cast<graphics_object *>(object)))
        return false;
    auto *vertices = object->vertex_transform;
    vertices[0].position = {x, y, z, 1.0f};
    vertices[0].color = color;
    vertices[0].alpha_mask = -16777216;
    vertices[0].u = u;
    vertices[0].v = v;
    vertices[1] = vertices[0];
    vertices[1].position.y += height;
    vertices[1].v += dv;
    vertices[2] = vertices[0];
    vertices[2].position.x += width;
    vertices[2].u += du;
    vertices[3] = vertices[2];
    vertices[3].position.y += height;
    vertices[3].v += dv;
    *reinterpret_cast<byte *>(object->curr_total_n_shape) = shape;
    object->field_7C = shape;
    return true;
}

static ff7_graphics_object *draw_psx_window_cursor(int x, int y, float z)
{
    if (!ff7_externals.g_get_do_render_menu_6CDBF2())
        return nullptr;
    x += *ff7_externals.menu_viewport_x_DC105C;
    y += *ff7_externals.menu_viewport_y_DC1060;
    for (size_t layer = 1; layer <= 2; ++layer)
        if (!submit_quad(psx_window_ui[layer], float(x), float(y), z, 24, 16, 224.0f / 256, 8.0f / 256, 24.0f / 256, 16.0f / 256, 1))
            ffnx_warning("Could not submit PSX window cursor layer %zu\n", layer);
    return psx_window_ui[1];
}

static int draw_psx_window_sprite(int x, int y, int u, int v, int width, int height, uint32_t palette, int blend, int unused, float z)
{
    if (!ff7_externals.g_get_do_render_menu_6CDBF2())
        return 0;
    const bool native = u >= 0 && v >= 0 && width > 0 && height > 0 && ((v == 0 && height <= 8 && u >= 136 && u + width <= 220) || (u >= 144 && u + width <= 160 && v >= 32 && v + height <= 64) || (width == 16 && height == 16 && (u == 96 || u == 112) && v >= 112 && v <= 192 && (v - 112) % 16 == 0) || (u >= 128 && u + width <= 256 && v >= 128 && v + height <= 256));
    auto *object = native ? psx_window_ui[blend ? 3 : 0] : blend ? *ff7_externals.menu_win_blend_1_graphics_object_DC1054 : *ff7_externals.menu_win_blend_4_graphics_object_DC104C;
    x += *ff7_externals.menu_viewport_x_DC105C;
    y += *ff7_externals.menu_viewport_y_DC1060;
    if (!submit_quad(object, float(x), float(y), z, float(width), float(height), u / 256.0f, v / 256.0f, width / 256.0f, height / 256.0f, byte(palette)))
    {
        ffnx_warning("Could not submit PSX window sprite at (%d, %d)\n", u, v);
        return 0;
    }
    object->field_7C = palette;
    return reinterpret_cast<int>(object);
}

void install_psx_window_ui(uint32_t number, uint32_t clock, uint32_t cursor, uint32_t sprite)
{
    constexpr uint32_t number_offsets[] = {0xBC, 0x149, 0x19F, 0x201, 0x263, 0x2CD, 0x2DF, 0x307, 0x38F, 0x3E5, 0x447, 0x4A9, 0x513, 0x525};
    constexpr uint32_t clock_offsets[] = {0x8F, 0x11D, 0x173, 0x1D5, 0x237, 0x2A2, 0x2B9, 0x2E1, 0x373, 0x3C9, 0x42B, 0x48D, 0x4F7, 0x50D};
    constexpr uint32_t small_offsets[] = {0x3F, 0x74, 0xD0, 0x138, 0x1A0, 0x211, 0x228, 0x2E0, 0x315, 0x371, 0x3D9, 0x441, 0x4B2, 0x4C9, 0x534, 0x581, 0x5D6, 0x637, 0x698, 0x703, 0x719};
    const uint32_t small = reinterpret_cast<uint32_t>(ff7_externals.menu_sub_6FAC38);
    const uint32_t original = reinterpret_cast<uint32_t>(ff7_externals.menu_win_blend_4_graphics_object_DC104C);
    const auto matches = [original](uint32_t base, const auto &offsets) {
        if (!base)
            return false;
        for (uint32_t offset : offsets)
            if (get_absolute_value(base, offset) != original)
                return false;
        return true;
    };
    if (!cursor || !sprite || get_absolute_value(sprite, 0x1B) != reinterpret_cast<uint32_t>(ff7_externals.menu_win_blend_1_graphics_object_DC1054) || get_absolute_value(sprite, 0x26) != original || !matches(number, number_offsets) || !matches(clock, clock_offsets) || !matches(small, small_offsets))
    {
        ffnx_error("FF7 PSX window: native glyph texture references do not match executable version %u\n", version);
        return;
    }
    const auto redirect = [](uint32_t base, const auto &offsets) {
        for (uint32_t offset : offsets)
            patch_code_uint(base + offset, reinterpret_cast<uint32_t>(&psx_window_ui[0]));
    };
    redirect(number, number_offsets);
    redirect(clock, clock_offsets);
    redirect(small, small_offsets);
    replace_function(cursor, draw_psx_window_cursor);
    replace_function(sprite, draw_psx_window_sprite);
}

static int draw_glyph(uint16_t letter, int x, int y, int color, float z, bool fixed = false, bool render = true, bool small = false)
{
    const auto *window = get_psx_window();
    if (!window)
        return x;
    const auto glyph = ff7::psx_japanese_glyph(*window, letter);
    if (!glyph)
    {
        ffnx_warning("Invalid Japanese PSX glyph: %04X\n", letter);
        return x;
    }
    const int bearing = fixed || small ? 0 : glyph->bearing;
    const int advance = small ? 8 : fixed ? 13 : glyph->advance;
    const int size = small ? 8 : 12;
    color &= 7;
    if (render && !submit_quad(psx_fonts[glyph->page].object, float(x + bearing), float(y), z, size, size, float(12 * (glyph->character % 21)) / 256, float(256 * color + 12 * (glyph->character / 21)) / 2048, 12.0f / 256, 12.0f / 2048, byte(2 * color)))
        ffnx_warning("Could not submit Japanese PSX glyph: %04X\n", letter);
    return x + bearing + advance;
}

static ff7_graphics_object *draw_small_glyph(int x, int y, byte character, byte color, float z)
{
    color &= 7;
    auto *object = psx_fonts[5].object;
    const auto draw = [&](int index, int baseline) {
        if (!submit_quad(object, float(x), float(baseline), z, 8, 8, float(8 * (index & 15)) / 256, float(256 * color + 128 + 8 * (index >> 4)) / 2048, 8.0f / 256, 8.0f / 2048, byte(2 * color)))
            ffnx_warning("Could not submit Japanese PSX small glyph: %02X\n", character);
    };
    int index = character;
    if (character < 0x29)
    {
        draw(0x31, y - 8);
        index += 0x40;
    }
    else if (byte(character - 0xB4) >= 0x1A && byte(character - 0x29) < 0xA)
    {
        draw(0x32, y - 8);
        index += 0x17;
    }
    draw(index, y);
    return object;
}

ff7_graphics_object *psx_japanese_draw_small_character(int x, int y, byte character, byte color, float z)
{
    if (!ff7_externals.g_get_do_render_menu_6CDBF2())
        return nullptr;
    x += *ff7_externals.menu_viewport_x_DC105C;
    // Center the 8-pixel glyph cell in the PC UI's 12-pixel text row.
    y += *ff7_externals.menu_viewport_y_DC1060 + small_text_vertical_inset;
    return draw_small_glyph(x, y, character, color, z);
}

int psx_japanese_draw_character(int x, int y, int color, uint16_t letter, float z)
{
    if ((letter & 0xFF) >= 0xF8 && (letter & 0xFF) <= 0xFE)
        letter = uint16_t((letter >> 8) | (letter << 8));
    if ((letter >> 8) == 0xF8)
        return x;
    const int origin = *ff7_externals.menu_viewport_x_DC105C;
    return draw_glyph(letter, x + origin, y + *ff7_externals.menu_viewport_y_DC1060, color, z, false, ff7_externals.g_get_do_render_menu_6CDBF2() != 0) - origin;
}

static uint16_t next_letter(const byte *&text)
{
    const byte first = *text++;
    if (first == 0xF8 || (first >= 0xFA && first <= 0xFE))
    {
        if (*text == 0xFF && first != 0xFD)
        {
            ffnx_warning("Truncated Japanese PSX character prefix: %02X\n", first);
            return 0xFFFF;
        }
        return uint16_t((first << 8) | *text++);
    }
    return first;
}

static int draw_native_button(int button, int x, int y, float z)
{
    if (!submit_quad(psx_fonts[0].object, float(x), float(y - 2), z, 16, 16, 16.0f * button / 256, (7 * 256.0f + 224) / 2048, 16.0f / 256, 16.0f / 2048, 14))
        ffnx_warning("Could not submit native PSX button %d\n", button);
    return x + universal_buttons_field_prompt_width();
}

static int draw_control(byte control, int x, int y, int color, float z, bool field, bool small = false, bool line_start = true)
{
    if (control <= 0xFD)
    {
        const int next_x = field ? universal_buttons_draw_field_jp_control(control & 15, x, y, z, line_start) : universal_buttons_draw_menu_jp_control(control & 15, x, y, z, line_start);
        if (next_x != x)
            return next_x;
        if (control <= 0xF3)
        {
            static constexpr int buttons[] = {3, 0, 1, 2};
            return draw_native_button(buttons[control & 15], x, y - (small ? small_text_vertical_inset : 0), z);
        }
        // PC-only controls have no corresponding PSX sprite; retain readable labels without a mod atlas.
        static constexpr const char *labels[] = {"L1", "R1", "L2", "R2", "Start", "Up", "Right", "Down", "Select", "Left"};
        const char *label = labels[control - 0xF4];
        const size_t count = std::strlen(label);
        for (size_t i = 0; i < count; ++i)
        {
            const int character = label[i] - 32;
            if (!submit_quad(*ff7_externals.menu_font_blend_4_graphics_object_DC1048, float(x) + 16.0f * i / count, float(y + (small ? 0 : 2)), z, 16.0f / count, 8, 12.0f * (character % 21) / 256, 12.0f * (character / 21) / 256, 12.0f / 256, 12.0f / 256, byte(2 * (color & 7))))
                ffnx_warning("Could not submit native controller label %s\n", label);
        }
        return x + universal_buttons_field_prompt_width();
    }
    if (control == 0xFE)
    {
        x = draw_control(0xF4, x, y, color, z, field, small, line_start);
        if (!submit_quad(*ff7_externals.menu_font_blend_4_graphics_object_DC1048, float(x), float(y), z, 8, small ? 8 : 12, 132.0f / 256, 0, 12.0f / 256, 12.0f / 256, byte(2 * (color & 7))))
            ffnx_warning("Could not submit native controller combination separator\n");
        return draw_control(0xF5, x + 8, y, color, z, field, small, false);
    }
    x = draw_glyph(0xFA7D, x, y, color, z, false, true, small);
    return draw_glyph(0xFD33, x, y, color, z, false, true, small);
}

static int draw_text(int x, int y, byte *text, byte color, float z, int limit, bool small = false)
{
    if (!text || !ff7_externals.g_get_do_render_menu_6CDBF2())
        return x;
    const int origin = *ff7_externals.menu_viewport_x_DC105C;
    x += origin;
    const int line_x = x;
    y += *ff7_externals.menu_viewport_y_DC1060 + (small ? small_text_vertical_inset : 0);
    const byte *cursor = text;
    for (int i = 0; i < limit && *cursor != 0xFF; ++i)
    {
        const uint16_t letter = next_letter(cursor);
        if ((letter >> 8) == 0xF8)
            continue;
        if ((letter >> 8) == 0xFD && (letter & 0xFF) >= 0xF0)
        {
            x = draw_control(byte(letter), x, y, color, z, false, small, x == line_x);
            continue;
        }
        if (small && letter <= 0xFF)
        {
            draw_small_glyph(x, y, byte(letter), color, z);
            x += 8;
        }
        else
            x = draw_glyph(letter, x, y, color, z, false, true, small);
    }
    return x - origin;
}

int psx_japanese_draw_text(int x, int y, byte *text, byte color, float z)
{
    return draw_text(x, y, text, color, z, *ff7_externals.psx_japanese_menu_text_length);
}

int psx_japanese_draw_small_text(int x, int y, byte *text, byte color, float z)
{
    return draw_text(x, y, text, color, z, *ff7_externals.psx_japanese_menu_text_length, true);
}

int psx_japanese_draw_equipment_label(int x, int y, byte *text, byte color, float z)
{
    static byte weapon[] = {0x05, 0x3F, 0x4D, 0xD5, 0xFF};
    if (text && text[0] == 0x05 && text[1] == 0x4D && text[2] == 0xD5 && text[3] == 0xFF)
        text = weapon;
    return psx_japanese_draw_small_text(x, y, text, color, z);
}

static int text_width(byte *text, int limit, bool small = false)
{
    const auto *window = get_psx_window();
    if (!text || !window)
        return 0;
    const byte *cursor = text;
    int width = 0;
    for (int i = 0; i < limit && *cursor != 0xFF; ++i)
    {
        const uint16_t letter = next_letter(cursor);
        if ((letter >> 8) == 0xF8)
            continue;
        if ((letter >> 8) == 0xFD && (letter & 0xFF) >= 0xF0)
        {
            if ((letter & 0xFF) == 0xFF)
            {
                for (uint16_t part : {uint16_t(0xFA7D), uint16_t(0xFD33)})
                {
                    const auto glyph = ff7::psx_japanese_glyph(*window, part);
                    width += small ? 8 : glyph->bearing + glyph->advance;
                }
            }
            else
                width += (letter & 0xFF) == 0xFE ? universal_buttons_jp_control_width(4, width == 0) + 8 + universal_buttons_jp_control_width(5, false) : universal_buttons_jp_control_width(letter & 15, width == 0);
            continue;
        }
        if (small && letter <= 0xFF)
        {
            width += 8;
            continue;
        }
        const auto glyph = ff7::psx_japanese_glyph(*window, letter);
        if (glyph)
        {
            width += small ? 8 : glyph->bearing + glyph->advance;
        }
        else
            ffnx_warning("Invalid Japanese PSX width glyph: %04X\n", letter);
    }
    return width;
}

int psx_japanese_small_text_width(byte *text)
{
    if (!text)
    {
        ffnx_warning("Could not measure null Japanese PSX small-font text\n");
        return 0;
    }
    return text_width(text, *ff7_externals.psx_japanese_menu_text_length, true);
}

int psx_japanese_battle_text_width(byte *text)
{
    return text_width(text, 256);
}

static void install_psx_japanese_small_menus()
{
    static bool installed = false;
    if (installed)
        return;
    const uint32_t small_text = get_relative_call(ff7_externals.menu_sub_7212FB, 0xA42);
    const uint32_t binding_renderer = (uint32_t)universal_buttons_draw_config_binding;
    const uint32_t binding_call = ff7_externals.menu_sub_6CDE72 + 0x4A1;
    const uint32_t materia_weapon_label_call = ff7_externals.menu_sub_70CF0B + 0x3EC;
    const struct
    {
        uint32_t base;
        std::initializer_list<uint32_t> text_offsets;
        std::initializer_list<uint32_t> width_offsets;
    } groups[] = {
        {ff7_externals.menu_config_sub_6C3197, {0x4BE, 0x503, 0x52A, 0x563, 0x5B0, 0x5FE, 0x64F, 0x6BB, 0x6F6, 0x75C, 0x781, 0x8A7, 0x8D1}},
        {ff7_externals.menu_draw_party_member_stats, {0x807, 0x840}},
        {ff7_externals.menu_sub_6CA346, {0xDC8, 0xE10, 0x10D1, 0x10F5}},
        {ff7_externals.menu_sub_6CDE72, {0x361, 0x4A1}, {0x41B}},
        {ff7_externals.menu_sub_700090, {0x484, 0x4A6, 0x4C8}},
        {ff7_externals.menu_sub_701B4C, {0x38B}, {0x380}},
        {ff7_externals.menu_sub_703176, {0x216, 0x375, 0x390}},
        {ff7_externals.menu_sub_703DF1, {0x453, 0x46F, 0x48E, 0x4AD, 0x4CC, 0x681, 0x6A0, 0x6C2}},
        {ff7_externals.menu_sub_704612, {0x4A1, 0x4C3, 0x4E5}},
        {ff7_externals.menu_sub_704D34, {0x442, 0x5C6}},
        {ff7_externals.draw_status_limit_level_stats, {0x4B5, 0x4CD}, {0x4F7}},
        {ff7_externals.menu_sub_7059FB, {0x223}},
        {ff7_externals.menu_sub_707891, {0x61D}},
        {ff7_externals.menu_sub_7086BE, {0x251}},
        {ff7_externals.menu_sub_709FD8, {0xB09}},
        {ff7_externals.menu_sub_70B092, {0xDAF, 0xDCA, 0xDE5, 0xDFD, 0xE18, 0xE33, 0x100A, 0x1083, 0x10FD, 0x1174, 0x11ED, 0x1267, 0x12E8, 0x130D}},
        {ff7_externals.menu_sub_70BA7E, {0xC96}},
        {ff7_externals.menu_sub_70CF0B, {0x3EC, 0x407, 0x422, 0x449}},
        {ff7_externals.menu_sub_70ECF4, {0xDF2, 0xE14}},
        {ff7_externals.menu_sub_715105, {0xD85, 0xF02}},
        {ff7_externals.menu_sub_719E90, {0x726, 0x748}},
        {ff7_externals.menu_shop_loop, {0x1D8E, 0x1DAF, 0x1DD0, 0x1DFC, 0x1E1D, 0x1E3D, 0x1FBE, 0x1FEB, 0x22DE, 0x230D, 0x233D, 0x287E, 0x289B, 0x28B8, 0x28D8, 0x28F8, 0x2918}},
        {ff7_externals.menu_sub_71E415, {0xD4F, 0xD6A, 0xD85, 0xD9D, 0xDB8, 0xDD3, 0xE8B, 0xECD, 0xF5D, 0xFAA, 0x1023, 0x109D, 0x1114, 0x118D, 0x1207, 0x1288, 0x12AD}},
        {ff7_externals.menu_sub_71EE01, {0xC36}},
        {ff7_externals.menu_sub_720775, {0x51E, 0x562, 0x584}, {0x44A}},
        {ff7_externals.menu_sub_7212FB, {0xA42, 0xA75, 0x69D}},
        {ff7_externals.menu_sub_6FEDB0, {0x7EA}},
    };
    uint32_t call_count = 0;
    for (const auto &group : groups)
    {
        bool valid = true;
        for (uint32_t offset : group.text_offsets)
        {
            const uint32_t call = group.base + offset;
            if (*(byte *)call != 0xE8 || (get_relative_call(call, 0) != ff7_externals.psx_japanese_menu_text && get_relative_call(call, 0) != small_text && !(call == binding_call && get_relative_call(call, 0) == binding_renderer) && !ff7_psx_menu_handles_small_text(call)))
            {
                ffnx_warning("Could not adapt modified Japanese PSX small-menu text at %08X\n", call);
                valid = false;
                break;
            }
        }
        for (uint32_t offset : group.width_offsets)
            if (*(byte *)(group.base + offset) != 0xE8 || get_relative_call(group.base, offset) != ff7_externals.psx_japanese_menu_width)
            {
                ffnx_warning("Could not adapt modified Japanese PSX small-menu width at %08X\n", group.base + offset);
                valid = false;
                break;
            }
        if (!valid)
            continue;
        for (uint32_t offset : group.text_offsets)
        {
            const uint32_t call = group.base + offset;
            if (ff7_psx_menu_handles_small_text(call))
            {
                ++call_count;
                continue;
            }
            if (call == binding_call && get_relative_call(call, 0) == binding_renderer)
                continue;
            replace_call_function(call, call == materia_weapon_label_call ? psx_japanese_draw_equipment_label : psx_japanese_draw_small_text);
            ++call_count;
        }
        for (uint32_t offset : group.width_offsets)
            replace_call_function(group.base + offset, psx_japanese_small_text_width);
    }
    installed = true;
}

static int psx_japanese_save_column_width(byte *)
{
    // The PC label loop adds nine pixels; its cursor uses 43-pixel columns.
    return 43 - 9;
}

static void install_psx_japanese_save_menu()
{
    static bool installed = false;
    if (installed)
        return;
    const uint32_t menu = ff7_externals.menu_sub_6FEDB0;
    const uint32_t title = ff7_externals.menu_sub_7212FB;
    const uint32_t small_text = get_relative_call(title, 0xA42);
    const uint32_t card = get_relative_call(menu, 0x9EC);
    if (small_text == ff7_externals.psx_japanese_menu_text || get_relative_call(small_text, 0x78) != (uint32_t)ff7_externals.menu_sub_6FAC38 || *(byte *)(small_text + 0x8E) != 8 || *(uint16_t *)(menu + 0x74E) != 0xD26B || *(byte *)(menu + 0x750) != 43 || get_relative_call(menu, 0x7EA) != ff7_externals.psx_japanese_menu_text || get_relative_call(menu, 0x7FE) != ff7_externals.psx_japanese_menu_width || get_relative_call(card, 0xD1) != ff7_externals.psx_japanese_menu_width)
    {
        ffnx_warning("Could not adapt the modified Japanese PSX save-slot layout\n");
        return;
    }
    if (*(uint16_t *)(title + 0x60A) != 0xD26B || *(byte *)(title + 0x60C) != 43 || get_relative_call(title, 0x69D) != ff7_externals.psx_japanese_menu_text || get_relative_call(title, 0x6B1) != ff7_externals.psx_japanese_menu_width)
    {
        ffnx_warning("Could not adapt the modified Japanese PSX title-load selector\n");
        return;
    }
    const byte clock_number_y = *(byte *)(card + 0x127);
    const byte clock_separator_y = *(byte *)(card + 0xF8);
    if (get_relative_call(card, 0x101) != (uint32_t)ff7_externals.menu_sub_6FAC38 || *(uint32_t *)(card + 0xEF) != 0xD5 || *(byte *)(card + 0x156) != clock_number_y || !((clock_number_y == 8 && clock_separator_y == 9) || (clock_number_y == 7 && clock_separator_y == 6)))
    {
        ffnx_warning("Could not align the modified Japanese PSX save-clock separator\n");
        return;
    }
    for (uint32_t offset : {0x1A5u, 0x1E9u, 0x20Bu})
    {
        if (get_relative_call(card, offset) != ff7_externals.psx_japanese_menu_text)
        {
            ffnx_warning("Could not adapt the modified Japanese PSX save-detail text\n");
            return;
        }
    }
    replace_call_function(menu + 0x7EA, reinterpret_cast<void *>(small_text));
    replace_call_function(title + 0x69D, reinterpret_cast<void *>(small_text));
    replace_call_function(menu + 0x7FE, psx_japanese_save_column_width);
    replace_call_function(title + 0x6B1, psx_japanese_save_column_width);
    replace_call_function(card + 0xD1, psx_japanese_small_text_width);
    for (uint32_t offset : {0x1A5u, 0x1E9u, 0x20Bu})
        replace_call_function(card + offset, reinterpret_cast<void *>(small_text));
    // SAVEMENU draws the colon one pixel below the digits, before font insets.
    patch_code_byte(card + 0xF8, clock_number_y + 1 - small_text_vertical_inset);
    installed = true;
}

static void install_psx_japanese_main_menu()
{
    static bool installed = false;
    if (installed)
        return;
    const uint32_t menu = ff7_externals.timer_menu_sub;
    const uint32_t small_text = get_relative_call(ff7_externals.menu_sub_7212FB, 0xA42);
    const uint32_t text_calls[] = {menu + 0xDC8, menu + 0xE10, menu + 0x10D1, menu + 0x10F5};
    const uint32_t limit_label_x = get_absolute_value(menu, 0x10F0);
    const uint32_t limit_number_x = limit_label_x + 7 * 8 + 8;
    if (small_text == ff7_externals.psx_japanese_menu_text || get_relative_call(small_text, 0x78) != (uint32_t)ff7_externals.menu_sub_6FAC38 || *(byte *)(small_text + 0x8E) != 8 || *(byte *)(menu + 0x10EF) != 0x05 || *(byte *)(menu + 0x1131) != 0x05 || (get_absolute_value(menu, 0x1132) != 217 && get_absolute_value(menu, 0x1132) != limit_number_x))
    {
        ffnx_warning("Could not adapt the modified Japanese PSX main-menu labels\n");
        return;
    }
    for (uint32_t call : text_calls)
        if (get_relative_call(call, 0) != ff7_externals.psx_japanese_menu_text)
        {
            ffnx_warning("Could not adapt Japanese PSX main-menu label call at %08X\n", call);
            return;
        }
    for (uint32_t call : text_calls)
        replace_call_function(call, reinterpret_cast<void *>(small_text));
    // Seven 8-pixel glyphs, followed by the PSX's 8-pixel gap.
    patch_code_dword(menu + 0x1132, limit_number_x);
    const uint32_t clock_separators[] = {menu + 0xD27, menu + 0xD77};
    bool clock_valid = true;
    for (uint32_t call : clock_separators)
    {
        const uint32_t expected_target = call == menu + 0xD77 ? (uint32_t)ff7_menu_sub_6FAC38 : (uint32_t)ff7_externals.menu_sub_6FAC38;
        if (*(byte *)call != 0xE8 || get_relative_call(call, 0) != expected_target || *(byte *)(call - 0x13) != 0x68 || *(uint32_t *)(call - 0x12) != 0xD5 || *(byte *)(call - 0xB) != 0x83 || *(byte *)(call - 9) != 9)
        {
            ffnx_warning("Could not align the modified Japanese PSX clock separator at %08X\n", call);
            clock_valid = false;
            break;
        }
    }
    // Japanese PSX uses one colon, one pixel below the numeric sprites.
    if (clock_valid)
    {
        patch_code_byte(clock_separators[0] - 9, 9 - small_text_vertical_inset);
        memset_code(clock_separators[1], 0x90, 5);
    }
    installed = true;
}

static int draw_small_menu_character(int x, int y, int color, uint16_t letter, float z)
{
    if (letter > 0xFF)
    {
        ffnx_warning("Invalid multibyte glyph in Japanese PSX small-font text: %04X\n", letter);
        return x;
    }
    psx_japanese_draw_small_character(x, y, byte(letter), byte(color), z);
    return x + 8;
}

static void install_psx_japanese_battle_text()
{
    static bool installed = false;
    if (installed)
        return;
    const uint32_t commands = ff7_externals.menu_sub_6DE3DB;
    const uint32_t small_text = get_relative_call(ff7_externals.menu_sub_7212FB, 0xA42);
    const uint32_t text_calls[] = {commands + 0x6C2, commands + 0x706, commands + 0x76B, ff7_externals.display_battle_menu_6D797C + 0x354, ff7_externals.display_battle_menu_6D797C + 0x3D4};
    const uint32_t character_calls[] = {commands + 0x625};
    if (small_text == ff7_externals.psx_japanese_menu_text || get_relative_call(small_text, 0x78) != (uint32_t)ff7_externals.menu_sub_6FAC38 || *(byte *)(small_text + 0x8E) != 8 || get_relative_call(commands, 0x79F) != ff7_externals.psx_japanese_menu_width)
    {
        ffnx_warning("Could not adapt the modified Japanese PSX battle font routing\n");
        return;
    }
    for (uint32_t call : text_calls)
        if (get_relative_call(call, 0) != ff7_externals.psx_japanese_menu_text)
        {
            ffnx_warning("Could not adapt Japanese PSX battle text call at %08X\n", call);
            return;
        }
    for (uint32_t call : character_calls)
        if (get_relative_call(call, 0) != ff7_externals.psx_japanese_menu_character)
        {
            ffnx_warning("Could not adapt Japanese PSX battle glyph call at %08X\n", call);
            return;
        }
    for (uint32_t call : text_calls)
        replace_call_function(call, reinterpret_cast<void *>(small_text));
    for (uint32_t call : character_calls)
        replace_call_function(call, draw_small_menu_character);
    replace_call_function(commands + 0x79F, psx_japanese_small_text_width);
    installed = true;
}

static void install_psx_japanese_battle_square_text()
{
    static bool installed = false;
    if (installed)
        return;
    const uint32_t call = ff7_externals.menu_sub_6E384F + 0x500;
    constexpr byte position[] = {0x68, 186, 0, 0, 0, 0x68, 176, 0, 0, 0};
    if (*(byte *)call != 0xE8 || get_relative_call(call, 0) != ff7_externals.psx_japanese_menu_text || std::memcmp(reinterpret_cast<const void *>(call - sizeof(position)), position, sizeof(position)) != 0)
    {
        ffnx_warning("Could not adapt Japanese PSX Battle Square points label\n");
        return;
    }
    patch_code_uint(call - 4, 208);
    replace_call_function(call, psx_japanese_draw_small_text);
    installed = true;
}

static void install_psx_japanese_reward_text()
{
    static bool installed = false;
    if (installed)
        return;
    if (*(byte *)(ff7_externals.menu_battle_end_sub_6C9543 + 0x77) != 0xE8)
    {
        ffnx_warning("Could not locate Japanese PSX reward rendering\n");
        return;
    }
    const uint32_t result = get_relative_call(ff7_externals.menu_battle_end_sub_6C9543, 0x77);
    if (*(byte *)(result + 0x6B4) != 0xE8)
    {
        ffnx_warning("Could not locate Japanese PSX native reward rendering\n");
        return;
    }
    const uint32_t native_result = get_relative_call(result, 0x6B4);
    if (*(byte *)(native_result + 0x455) != 0xE8)
    {
        ffnx_warning("Could not locate Japanese PSX LEVEL UP rendering\n");
        return;
    }
    const uint32_t level_up = get_relative_call(native_result, 0x455);
    const uint32_t level_up_call = level_up + 0x1D;
    const uint32_t small_text = get_relative_call(ff7_externals.menu_sub_7212FB, 0xA42);
    const uint32_t text_calls[] = {native_result + 0x81B, native_result + 0x848};
    if (small_text == ff7_externals.psx_japanese_menu_text || get_relative_call(small_text, 0x78) != (uint32_t)ff7_externals.menu_sub_6FAC38 || *(byte *)(small_text + 0x8E) != 8)
    {
        ffnx_warning("Could not adapt the modified Japanese PSX reward font routing\n");
        return;
    }
    for (uint32_t call : text_calls)
        if (get_relative_call(call, 0) != ff7_externals.psx_japanese_menu_text)
        {
            ffnx_warning("Could not adapt Japanese PSX reward label call at %08X\n", call);
            return;
        }
    if (*(byte *)level_up_call != 0xE8 || get_relative_call(level_up_call, 0) != ff7_externals.psx_japanese_menu_text || *(byte *)(level_up + 0x14) != 7 || *(byte *)(level_up + 0x1B) != 7 || *(uint16_t *)(level_up + 0x25) != 0x166A || *(uint16_t *)(level_up + 0x27) != 0x406A || *(uint16_t *)(native_result + 0x44F) != 0xC183 || *(byte *)(native_result + 0x451) != 32 || *(uint16_t *)(native_result + 0x453) != 0x1D6A)
    {
        ffnx_warning("Could not adapt the modified Japanese PSX LEVEL UP label\n");
        return;
    }
    for (uint32_t call : text_calls)
        replace_call_function(call, reinterpret_cast<void *>(small_text));
    // The small-text renderer adds two pixels to the native text baseline.
    patch_code_byte(level_up + 0x14, 4);
    patch_code_byte(level_up + 0x1B, 8);
    patch_code_byte(level_up + 0x26, 20);
    patch_code_byte(level_up + 0x28, 80);
    patch_code_byte(native_result + 0x451, 30);
    patch_code_byte(native_result + 0x454, 36);
    replace_call_function(level_up_call, psx_japanese_draw_small_text);
    installed = true;
}

int psx_japanese_text_width(byte *text)
{
    return text_width(text, *ff7_externals.psx_japanese_menu_text_length);
}

int16_t psx_japanese_draw_field(int16_t x, int16_t y, int16_t right, byte *text, float z)
{
    const int origin = *ff7_externals.menu_viewport_x_DC105C + *ff7_externals.field_current_window_pos_x_DC3CB4;
    x += *ff7_externals.menu_viewport_x_DC105C;
    y += *ff7_externals.menu_viewport_y_DC1060;
    if (!text || !get_psx_window())
        return y;
    for (int count = 0; count < 1024 && *ff7_externals.field_remaining_character_length_DC3CCC && *text != 0xFF && *text != 0xE8 && *text != 0xE9; ++count)
    {
        if (*text == 0xE7)
        {
            ++text;
            x = origin + 8;
            y += 16;
            ++*ff7_externals.field_text_line_row_DC3CB8;
            ++*ff7_externals.field_text_box_curr_n_characters_DC3CB0;
            continue;
        }
        if (text[0] == 0xFE && text[1] >= 0xD2)
        {
            const byte control = text[1];
            text += 2;
            *ff7_externals.field_text_box_curr_n_characters_DC3CB0 += 2;
            if (control < 0xDA)
                *ff7_externals.word_91F028 = control - 0xD2;
            else if (control == 0xDA)
                *ff7_externals.word_DC3CC0 ^= 1;
            else if (control == 0xDB)
                *ff7_externals.word_DC3CC4 ^= 1;
            else if (control == 0xE9)
                *ff7_externals.dword_DC3CD4 ^= 1;
            continue;
        }
        int color = *ff7_externals.word_91F028;
        if (*ff7_externals.word_DC3CC4)
            color = ((*ff7_externals.word_DC3CC8 >> 2) - count) & 7;
        else if (*ff7_externals.word_DC3CC0 && !((*ff7_externals.word_DC3CC8 >> 2) & 1))
            color = 0;
        int button, bytes;
        if (universal_buttons_parse_field_prompt(text, &button, &bytes))
        {
            const int next_x = universal_buttons_draw_field_prompt(button, x, y, z, x == origin + 8);
            x = next_x != x ? next_x : draw_native_button(*text - 0xF6, x, y, z);
            text += bytes;
            *ff7_externals.field_text_box_curr_n_characters_DC3CB0 += bytes;
            *ff7_externals.field_do_draw_text_boxes_DC3CE8 = 1;
        }
        else
        {
            if (*ff7_externals.word_DC3CC0 && !*ff7_externals.word_DC3CC4 && !((*ff7_externals.word_DC3CC8 >> 2) & 1) && !*ff7_externals.word_91F028)
                break;
            const byte *cursor = text;
            const uint16_t letter = next_letter(cursor);
            if ((letter >> 8) == 0xFD && (letter & 0xFF) >= 0xF0)
            {
                x = draw_control(byte(letter), x, y, color, z, true, false, x == origin + 8);
                *ff7_externals.field_do_draw_text_boxes_DC3CE8 = 1;
            }
            else
            {
                const auto glyph = ff7::psx_japanese_glyph(*get_psx_window(), letter);
                const int advance = glyph ? glyph->bearing + glyph->advance : 0;
                if (x - origin + advance > right)
                {
                    x = origin + 8;
                    y += 16;
                    ++*ff7_externals.field_text_line_row_DC3CB8;
                }
                x = int16_t(draw_glyph(letter, x, y, color, z, *ff7_externals.dword_DC3CD4 != 0));
            }
            *ff7_externals.field_text_box_curr_n_characters_DC3CB0 += int(cursor - text);
            text = const_cast<byte *>(cursor);
        }
        --*ff7_externals.field_remaining_character_length_DC3CCC;
        *ff7_externals.field_do_draw_character_DC3CEC = 1;
    }
    return y;
}

void psx_japanese_battle_title(byte *text, int16_t box_index, int x, int y)
{
    if (!ff7_externals.g_get_do_render_menu_6CDBF2() || *ff7_externals.g_is_battle_paused)
        return;
    const auto &box = (*ff7_externals.battle_menu_data_DC3630)[box_index];
    draw_text(x + (box.menu_width - text_width(text, 256)) / 2, y + 6, text, 7, 0.01f, 256);
    x += *ff7_externals.menu_viewport_x_DC105C;
    y += *ff7_externals.menu_viewport_y_DC1060;
    auto *graphics = *ff7_externals.battle_graphics_data_ptr_9ADFD8;
    struct Border
    {
        float x, y, w, h, u, v, du, dv;
    };
    const float w = box.menu_width, h = box.menu_height;
    // btl_win_b packs these border tiles separately, not as a contiguous nine-slice.
    const Border borders[] = {
        {0, 0, 4, 4, 0, 232, 4, 4}, {w - 4, 0, 4, 4, 12, 232, 4, 4}, {0, h - 4, 4, 4, 16, 228, 4, 4}, {w - 4, h - 4, 4, 4, 28, 228, 4, 4}, {4, 0, w - 8, 4, 0, 224, 8, 4}, {4, h - 4, w - 8, 4, 16, 236, 8, 4}, {0, 4, 4, h - 8, 0, 236, 4, 8}, {w - 4, 4, 4, h - 8, 28, 240, 4, 8},
    };
    for (const auto &border : borders)
        submit_quad(graphics->btl_win_b_graphics_object, x + border.x, y + border.y, 0.0101f, border.w, border.h, border.u / 256, border.v / 256, border.du / 256, border.dv / 256, 0, {255, 255, 255, 128});
    const byte *cursor = text;
    for (int i = 0; cursor && i < 256 && *cursor != 0xFF; ++i)
        if ((next_letter(cursor) >> 8) == 0xF8)
        {
            submit_quad(graphics->graphics_data_other_array[0], float(x + 3), float(y + 3), 0.0101f, w - 6, h - 6, 0, 0, 0, 0, 0, {0, 0, 112, 144});
            break;
        }
    if (submit_quad(graphics->box_color_graphics_object, float(x + 3), float(y + 3), 0.0101f, w - 6, h - 6, 0, 0, 0, 0, 0))
    {
        auto *vertices = graphics->box_color_graphics_object->vertex_transform;
        vertices[0].color = *ff7_externals.dword_91EFC8;
        vertices[1].color = *ff7_externals.dword_91EFCC;
        vertices[2].color = *ff7_externals.dword_91EFD0;
        vertices[3].color = *ff7_externals.dword_91EFD4;
    }
}
