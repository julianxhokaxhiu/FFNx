#include "psx_menu.h"
#include "psx_japanese_font.h"
#include "psx_japanese_text.h"
#include "defs.h"
#include "universal_buttons.h"

#include "../common.h"
#include "../ff7.h"
#include "../globals.h"
#include "../gl.h"
#include "../log.h"
#include "../patch.h"
#include "../renderer.h"
#include "../utils.h"

#include <algorithm>
#include <bit>
#include <cmrc/cmrc.hpp>
#include <cstring>
#include <initializer_list>
#include <iterator>

CMRC_DECLARE(FFNx);

namespace
{
constexpr unsigned int draw_width = 384;
constexpr unsigned int display_width = 364;
constexpr unsigned int legacy_width = 320;
constexpr unsigned int display_height = 240;
constexpr uint8_t field_system_menu = 9;
constexpr uint8_t field_party_menu = 7;
constexpr uint8_t field_naming_menu = 6;
constexpr uint8_t field_shop_menu = 8;
constexpr uint8_t field_save_menu = 14;
constexpr short results_menu_mode = 4;
constexpr uint16_t results_cleanup = 5;
constexpr size_t status_page_index = 5;
constexpr size_t system_page_count = 21;

struct MenuViewport
{
    unsigned int x, y, width, height;
};

constexpr MenuViewport main_viewport{0, 8, draw_width, 224};
constexpr MenuViewport legacy_viewport{(display_width - legacy_width) / 2, 0, legacy_width, display_height};

bool menu_active = false;
bool results_active = false;
bool title_active = false;
bool config_layout_enabled = false;
bool materia_layout_enabled = false;
bool party_layout_enabled = false;
constexpr float pc_portrait_width = 40.0f;
constexpr float psx_portrait_width = 48.0f;
float portrait_width = pc_portrait_width;
bool portrait_sampling_enabled = false;
int (*portrait_draw_enabled)();
MenuViewport prior_menu_viewport;
MenuViewport prior_game_viewport;
const short *results_dispatch_mode;
byte *results_level_up_text;
void (*draw_results)();
int (*draw_status)(int);
uint32_t native_pages[11]{};
int (*draw_title)();
int (*draw_menu_window)(const short *, float);
int (*draw_number)(int, int, uint32_t, char, char, int);
int (*draw_menu_text)(int, int, byte *, byte, float);
int (*draw_menu_cursor)(int, int, float);
int (*measure_menu_text)(byte *);
int (*draw_config_color_fill)(const short *, uint32_t, float);
int (*set_menu_clip)(int, int, int, int);
byte *config_atb_text;
uint32_t config_atb_label_stride;
short *(*set_window_rect)(short *, short, short, short, short);
void prepare_save_selector();

void set_game_viewport(const MenuViewport &viewport, ff7_game_obj *game)
{
    ff7_externals.engine_gfx_setviewport_sub_66067A(viewport.x, viewport.y, viewport.width, viewport.height, game);
}

void set_menu_viewport(const MenuViewport &viewport)
{
    *ff7_externals.menu_viewport_x_DC105C = viewport.x;
    *ff7_externals.menu_viewport_y_DC1060 = viewport.y;
    *ff7_externals.menu_viewport_width_DC1064 = viewport.width;
    *ff7_externals.menu_viewport_view_DC1068 = viewport.height;
}

void save_menu_viewports(ff7_game_obj *game)
{
    prior_menu_viewport = {*ff7_externals.menu_viewport_x_DC105C, *ff7_externals.menu_viewport_y_DC1060, *ff7_externals.menu_viewport_width_DC1064, *ff7_externals.menu_viewport_view_DC1068};
    prior_game_viewport = {game->_res_x, game->_res_y, game->_res_w, game->_res_h};
}

void restore_menu(ff7_game_obj *game)
{
    newRenderer.setFramebufferRegion(0, 0);
    set_menu_viewport(prior_menu_viewport);
    set_game_viewport(prior_game_viewport, game);
}

int enter_menu(ff7_game_obj *game)
{
    const WORD mode = *common_externals._mode;
    const uint8_t field_menu = mode == FF7_MODE_MENU ? ff7_externals.modules_global_object->game_mode : 0;
    const bool system_menu = mode == FF7_MODE_WORLDMAP || (mode == FF7_MODE_MENU && (field_menu == field_system_menu || field_menu == field_party_menu || field_menu == field_naming_menu || field_menu == field_shop_menu || field_menu == field_save_menu));

    if (system_menu)
        save_menu_viewports(game);

    const int result = reinterpret_cast<int (*)(ff7_game_obj *)>(ff7_externals.menu_start)(game);
    if (system_menu)
    {
        menu_active = true;
        newRenderer.setFramebufferRegion(draw_width, display_width);
        set_menu_viewport(main_viewport);
        set_game_viewport(main_viewport, game);
    }
    return result;
}

int exit_menu(ff7_game_obj *game)
{
    const int result = reinterpret_cast<int (*)()>(ff7_externals.psx_menu_exit)();
    if (menu_active || results_active || title_active)
    {
        menu_active = false;
        results_active = false;
        title_active = false;
        restore_menu(game);
    }
    return result;
}

void draw_battle_results()
{
    auto *game = reinterpret_cast<ff7_game_obj *>(common_externals.get_game_object());
    if (*ff7_externals.menu_battle_end_mode == results_cleanup)
    {
        draw_results();
        if (results_active && *results_dispatch_mode != results_menu_mode)
        {
            results_active = false;
            restore_menu(game);
        }
        return;
    }

    if (!results_active)
    {
        save_menu_viewports(game);
        results_active = true;
        newRenderer.setFramebufferRegion(draw_width, display_width);
    }

    set_menu_viewport(main_viewport);
    set_game_viewport(main_viewport, game);
    portrait_width = psx_portrait_width;
    draw_results();
    portrait_width = pc_portrait_width;
}

int update_menu()
{
    if (menu_active)
    {
        // PC-specific pages retain their original coordinates, centered in the menu raster.
        set_menu_viewport(legacy_viewport);
        set_game_viewport(legacy_viewport, reinterpret_cast<ff7_game_obj *>(common_externals.get_game_object()));
    }
    return reinterpret_cast<int (*)()>(ff7_externals.menu_sub_6CDA83)();
}

int draw_wide_page(int (*draw_page)(int), int frame)
{
    if (!menu_active)
        return draw_page(frame);

    set_menu_viewport(main_viewport);
    set_game_viewport(main_viewport, reinterpret_cast<ff7_game_obj *>(common_externals.get_game_object()));
    portrait_width = psx_portrait_width;
    const int result = draw_page(frame);
    portrait_width = pc_portrait_width;
    return result;
}

int draw_main_page(int frame)
{
    return draw_wide_page(reinterpret_cast<int (*)(int)>(ff7_externals.timer_menu_sub), frame);
}

int draw_status_page(int frame)
{
    return draw_wide_page(draw_status, frame);
}

template <size_t Index> int draw_system_page(int frame)
{
    if constexpr (Index == 10)
        prepare_save_selector();
    return draw_wide_page(reinterpret_cast<int (*)(int)>(native_pages[Index]), frame);
}

template <size_t Index> void widen_system_page(uint32_t page)
{
    native_pages[Index] = page;
    for (size_t index = 0; index < system_page_count; ++index)
        if (ff7_externals.menu_subs_call_table[index] == page)
            patch_code_uint(reinterpret_cast<uint32_t>(&ff7_externals.menu_subs_call_table[index]), reinterpret_cast<uint32_t>(draw_system_page<Index>));
}

int draw_status_backdrop(const short *rect, float depth)
{
    constexpr short psx_rect[] = {0, 5, display_width, 219};
    return draw_menu_window(menu_active ? psx_rect : rect, depth);
}

int draw_status_limit_level(int x, int y, uint32_t level, char slots, char color, int depth)
{
    return draw_number(menu_active ? 212 : x, menu_active ? 50 : y, level, slots, color, depth);
}

int draw_equipment_heading(int x, int y, byte *text, byte color, float depth)
{
    if (use_psx_japanese_font())
        return psx_japanese_draw_equipment_label(x + 25, y + 1, text, color, depth);
    return draw_menu_text(x + 25, y, text, color, depth);
}

int draw_equipment_comparison(int x, int y, uint32_t value, char slots, char color, int depth)
{
    return draw_number(x + 21, y, value, slots, color, depth);
}

ff7_graphics_object *draw_aligned_small_character(int x, int y, byte character, byte color, float depth)
{
    return psx_japanese_draw_small_character(x, y - 2, character, color, depth);
}

int draw_small_menu_text(int x, int y, byte *text, byte color, float depth)
{
    return use_psx_japanese_font() ? psx_japanese_draw_small_text(x, y, text, color, depth) : draw_menu_text(x, y, text, color, depth);
}

int draw_status_experience_label(int x, int y, byte *text, byte color, float depth)
{
    return draw_menu_text(148, y, text, color, depth);
}

int draw_status_gauge_label(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(148, use_psx_japanese_font() ? y - 2 : y, text, color, depth);
}

int draw_status_attribute_label(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(x, y - 2, text, color, depth);
}

struct StatusAffinities
{
    uint16_t elements[4];
    uint32_t effects[2];
};

const byte *status_affinities;
const int *status_party_index;
byte *status_element_names;
byte *status_effect_names;
byte *status_affinity_labels[7];

int draw_status_affinities(int x, int y)
{
    const auto &affinities = *reinterpret_cast<const StatusAffinities *>(status_affinities + 1088 * *status_party_index);
    for (int row = 0; row < 4; ++row)
        for (int element = 0; element < 9; ++element)
            psx_japanese_draw_text(x + 106 + element * 14, y + row * 16, status_element_names + element * 10, affinities.elements[row] & (1u << element) ? 7 : 0, 0.1f);

    for (int group = 0; group < 2; ++group)
        for (int effect = 0; effect < 27; ++effect)
        {
            if (effect == 19)
                continue;
            const int slot = effect - (effect > 19 ? 1 : 0);
            psx_japanese_draw_text(x + 106 + (slot % 13) * 14, y + 68 + group * 32 + (slot / 13) * 16, status_effect_names + effect * 20, affinities.effects[group] & (1u << effect) ? 7 : 0, 0.1f);
        }

    psx_japanese_draw_small_text(x, y + 2, status_affinity_labels[0], 5, 0.1f);
    for (int row = 0; row < 4; ++row)
        psx_japanese_draw_small_text(x + 48, y + 2 + row * 16, status_affinity_labels[row + 1], 5, 0.1f);
    psx_japanese_draw_small_text(x, y + 70, status_affinity_labels[5], 5, 0.1f);
    psx_japanese_draw_small_text(x + 48, y + 70, status_affinity_labels[1], 5, 0.1f);
    return psx_japanese_draw_small_text(x + 48, y + 102, status_affinity_labels[6], 5, 0.1f);
}

int config_text_width(byte *text)
{
    return use_psx_japanese_font() ? psx_japanese_small_text_width(text) : measure_menu_text(text);
}

int draw_config_atb_option(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(text == config_atb_text ? 165 : use_psx_japanese_font() ? 230 : 175 + config_text_width(config_atb_text), y, text, color, depth);
}

int draw_config_atb_wait(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(use_psx_japanese_font() ? 295 : 185 + config_text_width(config_atb_text) + config_text_width(config_atb_text + config_atb_label_stride), y, text, color, depth);
}

int draw_config_fast_label(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(157, y, text, color, depth);
}

int draw_config_magic_order_label(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(use_psx_japanese_font() ? 165 : 149, y, text, color, depth);
}

int draw_magic_requirement(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(142, y, text, color, depth);
}

int draw_magic_effect(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(x + (use_psx_japanese_font() ? 30 : 25), y, text, color, depth);
}

int draw_magic_no_effect(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(154, y, text, color, depth);
}

int draw_magic_target_name(int x, int y, byte *text, byte color, float depth)
{
    return draw_menu_text(x + 22, y, text, color, depth);
}

int clip_magic_list(int x, int y, int width, int height)
{
    return set_menu_clip(0, 5, display_width, 219);
}

int draw_config_binding_heading(int x, int y, byte *text, byte color, float depth)
{
    return draw_menu_text(x + 39, y, text, color, depth);
}

int draw_config_setting_cursor(int x, int y, float depth)
{
    return draw_menu_cursor(x, y + (y == 45 ? 0 : 3), depth);
}

int draw_config_palette_cursor(int x, int y, float depth)
{
    return draw_menu_cursor(x + 33, y, depth);
}

int draw_config_sound_cursor(int x, int y, float depth)
{
    return draw_menu_cursor(x + 33, y, depth);
}

int hide_config_sound_parent_cursor(int, int, float)
{
    return 0;
}

int draw_config_rgb_cursor(int x, int y, float depth)
{
    return draw_menu_cursor(145, y, depth);
}

int draw_config_color_preview(const short *rect, uint32_t color, float depth)
{
    const short adjusted[] = {
        static_cast<short>(rect[0] + *ff7_externals.menu_viewport_x_DC105C),
        static_cast<short>(rect[1] + *ff7_externals.menu_viewport_y_DC1060),
        rect[2],
        rect[3],
    };
    return draw_config_color_fill(adjusted, color, depth);
}

void install_number_spacing(uint32_t number, bool leading_zeroes)
{
    const uint32_t first = leading_zeroes ? 0xF0 : 0x11D;
    const uint32_t last = leading_zeroes ? 0x342 : 0x363;
    if (!number || *reinterpret_cast<const uint16_t *>(number + first) != (leading_zeroes ? 0xC06B : 0xD26B) || *reinterpret_cast<const uint16_t *>(number + last) != 0xD26B || *reinterpret_cast<const byte *>(number + first + 2) != 6 || *reinterpret_cast<const byte *>(number + last + 2) != 6)
    {
        ffnx_error("FF7 PSX numbers: native spacing sites do not match executable version %u.\n", version);
        return;
    }

    // Keep compact text independent from the PSX's fixed numeric advance.
    patch_code_byte(number + first + 2, 7);
    patch_code_byte(number + last + 2, 7);
}

int draw_menu_number(int x, int y, uint32_t value, char slots, char color, int depth)
{
    // PSX numbers advance seven pixels, independently of the PC compact-text flag.
    const int spacing = *ff7_externals.dword_DC12DC;
    *ff7_externals.dword_DC12DC = 0;
    const int result = draw_number(x, y, value, slots, color, depth);
    *ff7_externals.dword_DC12DC = spacing;
    return result;
}

int draw_results_level(int x, int y, uint32_t value, char slots, char color, int depth)
{
    return draw_menu_number(145, y, value, slots, color, depth);
}

short *results_level_up_window(short *rect, short x, short y, short, short height)
{
    const short width = static_cast<short>(measure_menu_text(results_level_up_text) + 2 * 7);
    return set_window_rect(rect, x, y, width, height);
}

short *sidebar_window(short *rect, short x, short y, short width, short height)
{
    if (menu_active)
    {
        x += 32;
        y += 5;
        width = 86;
        if (height == 26)
            height = 24;
    }
    return set_window_rect(rect, x, y, width, height);
}

struct LayoutOperand
{
    uint32_t offset;
    uint32_t pc;
    uint32_t psx;
};

// Shared US and JP PSX main-page panel anchors. Keep the PC animation and drawing routines.
constexpr LayoutOperand panel_dwords[] = {
    {0xB94, 237, 267},  {0xBF2, 237, 267},                      // Command cursor
    {0xC37, 162, 184},  {0xC56, 210, 200},  {0xC82, 158, 180},  // Location
    {0xCB4, 154, 184},  {0xCC1, 400, 462},  {0xCCD, 174, 164},  // Time and Gil
    {0xE4D, 154, 184},  {0xE5A, 154, 184},  {0xE64, 12, 17},    // Party
    {0x1078, 171, 202}, {0x10A7, 171, 202},                     // Next-level and limit bars
    {0xF59, 172, 203},  {0x104A, 173, 203},                     // Bar fills
    {0x10CC, 164, 186}, {0x10F0, 164, 186}, {0x1132, 217, 250}, // Bar labels and limit level
    {0x1145, 211, 190}, {0x114A, 260, 300},
};
constexpr LayoutOperand panel_bytes[] = {
    {0x1030, 58, 61},                                                                                                                                                                          // Limit fill: PSX scales the 0..255 gauge by 61 / 256.
    {0xB91, 9, 13},   {0xBEF, 9, 13},   {0xC6E, 9, 6},   {0xC80, 29, 24}, {0xE1B, 76, 86}, {0xE25, 2, 0}, {0xCF5, 27, 31}, {0xD25, 38, 44}, {0xD53, 43, 50}, {0xD75, 53, 62}, {0xDA4, 58, 67}, // Clock
    {0xDC6, 1, 4},    {0xE0E, 3, 5},    {0xE07, 21, 20}, {0xDEC, 10, 11}, {0xDE5, 23, 22},                                                                                                     // Time/Gil labels and gil amount
    {0xEF2, 7, 13},   {0xEF9, 86, 102}, {0xF11, 6, 11},  {0xF1C, 18, 22},
};

uint32_t call_target(uint32_t address)
{
    return *reinterpret_cast<const byte *>(address) == 0xE8 ? get_relative_call(address, 0) : 0;
}

template <typename T, size_t N> bool layout_matches(uint32_t base, const LayoutOperand (&operands)[N])
{
    for (const auto &operand : operands)
        if (*reinterpret_cast<const T *>(base + operand.offset) != operand.pc)
            return false;
    return true;
}

template <size_t N> void patch_layout_bytes(uint32_t base, const LayoutOperand (&operands)[N])
{
    for (const auto &operand : operands)
        patch_code_byte(base + operand.offset, static_cast<byte>(operand.psx));
}

template <size_t N> void patch_layout_dwords(uint32_t base, const LayoutOperand (&operands)[N])
{
    for (const auto &operand : operands)
        patch_code_uint(base + operand.offset, operand.psx);
}

int draw_portrait_quad(int x, int y, float width, int height, int character, float depth, ff7_graphics_object *object)
{
    if (!portrait_draw_enabled() || !common_externals.draw_graphics_object(1, reinterpret_cast<graphics_object *>(object)))
        return 0;

    float u = 0.625f;
    const auto *texture = reinterpret_cast<const ff7_texture_set *>(object->hundred_data->texture_set);
    if (texture && texture->ogl.gl_set && texture->ogl.gl_set->psx_portrait_textures.contains(texture->texturehandle[reinterpret_cast<const ff7_tex_header *>(texture->tex_header)->palette_index]))
        u = 0.75f;

    x += *ff7_externals.menu_viewport_x_DC105C;
    y += *ff7_externals.menu_viewport_y_DC1060;
    auto *vertices = object->vertex_transform;
    vertices[0] = {{float(x), float(y), depth, 1.0f}, {255, 255, 255, 255}, std::bit_cast<float>(0xFF000000u), 0.0f, 0.0f};
    vertices[1] = vertices[0];
    vertices[1].position.y += height;
    vertices[1].v = 0.75f;
    vertices[2] = vertices[0];
    vertices[2].position.x += width;
    vertices[2].u = u;
    vertices[3] = vertices[2];
    vertices[3].position.y += height;
    vertices[3].v = 0.75f;
    *reinterpret_cast<byte *>(object->curr_total_n_shape) = 0;
    object->field_7C = 0;
    return character;
}

int draw_party_portrait(int x, int y, int character, float depth)
{
    return draw_portrait_quad(x, y, portrait_width, 48, character, depth, ff7_externals.menu_objects->menu_avatars[character]);
}

int draw_sized_portrait(int x, int y, int width, int height, int character, float depth)
{
    if (character == 9)
        character = 8;
    return draw_portrait_quad(x, y, float(width), height, character, depth, ff7_externals.menu_objects->menu_avatars2[character]);
}

void install_portrait_sampling(uint32_t portrait)
{
    const bool localized = version == VERSION_FF7_102_FR || version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP;
    const uint32_t sized_portrait = call_target(ff7_externals.menu_sub_718DBE + (localized ? 0xCF3 : 0xCF1));
    constexpr byte native_uv[] = {0xC7, 0x45, 0xF4, 0x00, 0x00, 0x20, 0x3F, 0xC7, 0x45, 0xF0, 0x00, 0x00, 0x40, 0x3F};
    if (!portrait || !sized_portrait || memcmp(reinterpret_cast<const void *>(portrait + 0x56), native_uv, sizeof(native_uv)) || memcmp(reinterpret_cast<const void *>(sized_portrait + 0x63), native_uv, sizeof(native_uv)) || !call_target(portrait + 6) || call_target(portrait + 6) != call_target(sized_portrait + 6) || call_target(portrait + 0x39) != reinterpret_cast<uint32_t>(common_externals.draw_graphics_object) || call_target(sized_portrait + 0x46) != reinterpret_cast<uint32_t>(common_externals.draw_graphics_object) || get_absolute_value(portrait, 0x32) != reinterpret_cast<uint32_t>(ff7_externals.menu_objects->menu_avatars) || get_absolute_value(sized_portrait, 0x3F) != reinterpret_cast<uint32_t>(ff7_externals.menu_objects->menu_avatars2))
    {
        ffnx_error("FF7 PSX portraits: native draw sites do not match executable version %u; retaining legacy assets.\n", version);
        return;
    }

    portrait_draw_enabled = reinterpret_cast<decltype(portrait_draw_enabled)>(call_target(portrait + 6));
    replace_function(portrait, draw_party_portrait);
    replace_function(sized_portrait, draw_sized_portrait);
    portrait_sampling_enabled = true;
}

void install_character_layout(uint32_t identity)
{
    const bool japanese = use_psx_japanese_font();
    const LayoutOperand character_bytes[] = {
        {0x20, 15, 18}, {0x2A, 33, 31}, {0x99, 15, 18}, {0xA3, 44, 41}, {0x1D3, 15, japanese ? 11u : 13u}, {0x1F3, 2, japanese ? 4u : 2u}, {0x20B, 15, 13}, {0x212, 15, 18}, {0x22C, 26, japanese ? 22u : 24u}, {0x26F, 25, 23}, {0x276, 15, 18}, {0x2AA, 25, 23}, {0x2B1, 44, 50}, {0x2CB, 37, japanese ? 32u : 34u}, {0x30E, 36, 33}, {0x315, 15, 18}, {0x349, 36, 33}, {0x350, 44, 50}, {0x374, 36, 33}, {0x37B, 40, 46}, {0x39F, 25, 23}, {0x3A6, 40, 46}, {0x3D8, 13, 11}, {0x3DF, 30, japanese ? 50u : 36u}, {0x411, 13, 11}, {0x418, 30, japanese ? 50u : 36u},
    };
    constexpr LayoutOperand character_words[] = {{0x33, 53, 60}, {0xAC, 53, 60}};
    constexpr uint32_t number_calls[] = {0x214, 0x278, 0x2B3, 0x317, 0x352};
    bool compatible = layout_matches<byte>(identity, character_bytes) && layout_matches<uint16_t>(identity, character_words);
    for (uint32_t offset : number_calls)
        compatible &= call_target(identity + offset) == reinterpret_cast<uint32_t>(draw_number);
    if (!compatible)
    {
        ffnx_error("FF7 PSX character header: native layout sites do not match executable version %u.\n", version);
        return;
    }

    patch_layout_bytes(identity, character_bytes);
    for (const auto &operand : character_words)
        patch_code_word(identity + operand.offset, static_cast<uint16_t>(operand.psx));
    for (uint32_t offset : number_calls)
        replace_call_function(identity + offset, draw_menu_number);
}

void install_change_layout()
{
    const uint32_t page = ff7_externals.menu_subs_call_table[6];
    const uint32_t equipment = ff7_externals.menu_subs_call_table[4];
    const uint32_t cursor = call_target(equipment + 0xB84);
    const uint32_t text = call_target(equipment + 0xFAC);
    const uint32_t window = call_target(equipment + 0x12DE);
    constexpr short pc_rects[][4] = {{0, 0, 640, 51}, {0, 51, 640, 429}};
    constexpr short psx_rects[][4] = {{0, 5, 364, 24}, {0, 29, 364, 195}};
    if (!cursor || !text || !window || !call_target(page + 0xC) || !call_target(page + 0x3D) || !call_target(page + 0x52) || !call_target(page + 0x7F) || *reinterpret_cast<const uint16_t *>(page + 0x77) != 0x0C8D || *reinterpret_cast<const byte *>(page + 0x79) != 0xC5 || get_absolute_value(page, 0x2A) != get_absolute_value(page, 0x7A) + 10)
    {
        ffnx_error("FF7 PSX Change menu: native layout sites do not match executable version %u.\n", version);
        return;
    }

    const uint32_t rects = get_absolute_value(page, 0x7A);
    if (std::memcmp(reinterpret_cast<const void *>(rects), pc_rects, sizeof(pc_rects)) != 0)
    {
        ffnx_error("FF7 PSX Change menu: native window table does not match executable version %u.\n", version);
        return;
    }
    memcpy_code(rects, psx_rects, sizeof(psx_rects));
    replace_call_function(page + 0xC, reinterpret_cast<void *>(call_target(ff7_externals.timer_menu_sub + 0xC2C)));
    replace_call_function(page + 0x3D, reinterpret_cast<void *>(cursor));
    replace_call_function(page + 0x52, reinterpret_cast<void *>(text));
    replace_call_function(page + 0x7F, reinterpret_cast<void *>(window));
    widen_system_page<6>(page);
}

void install_equipment_layout(uint32_t portrait, uint32_t identity)
{
    const uint32_t page = ff7_externals.menu_subs_call_table[4];
    const uint32_t stats = call_target(page + 0xF3C);
    const uint32_t slots = call_target(page + 0xC3C);
    const uint32_t text = call_target(page + 0xF23);
    const bool japanese_font = use_psx_japanese_font();
    constexpr short pc_rects[][4] = {{0, 0, 320, 60}, {0, 60, 320, 26}, {0, 82, 200, 56}, {0, 128, 200, 112}, {197, 81, 123, 159}};
    constexpr short psx_rects[][4] = {{0, 5, 364, 56}, {0, 61, 364, 24}, {0, 81, 230, 52}, {0, 125, 230, 96}, {226, 81, 138, 140}};
    const LayoutOperand page_bytes[] = {
        {0x9DB, 86, 85}, {0xB2D, 18, 16}, {0xB36, 5, 4}, {0xB3A, 97, 90}, {0xB7D, 18, 16}, {0xB80, 9, 13}, {0xB83, 104, 124}, {0xBB1, 11, 10}, {0xBB4, 14, 16}, {0xBD5, 32, 30}, {0xBD8, 14, 16}, {0xC38, 11, 10}, {0xC3B, 77, 92}, {0xC95, 11, 10}, {0xC98, 77, 92}, {0xCF1, 32, 30}, {0xD3B, 18, 16}, {0xD3E, 9, 13}, {0xD41, 104, 124}, {0xD57, 18, 16}, {0xD5A, 99, 92}, {0xD8E, 11, 10}, {0xD91, 14, 16}, {0xDB2, 32, 30}, {0xDB5, 14, 16}, {0xE06, 11, 10}, {0xE09, 77, 92}, {0xE55, 11, 10}, {0xE58, 77, 92}, {0xEB2, 32, 30}, {0xF1C, 17, 16}, {0xF1F, 7, 11}, {0xF38, 13, 12}, {0xF3B, 27, 32}, {0xF51, 9, 13}, {0xF53, 55, 66}, {0xF68, 5, 9}, {0xF6A, 9, 10}, {0xFA6, 7, 11}, {0xFDD, 24, 27}, {0x102D, 41, 43}, {0x10A6, 7, 6}, {0x10A9, 12, 24}, {0x10F1, 7, 6}, {0x10F4, 12, 24}, {0x1139, 7, 6}, {0x113C, 12, 24}, {0x11B6, 7, 6}, {0x11B9, 12, 24}, {0x120F, 7, 6}, {0x1212, 12, 24}, {0x1290, 7, 6}, {0x1293, 12, 24},
    };
    const LayoutOperand page_dwords[] = {
        {0x9D1, 152, 133}, {0x9D6, 162, 134}, {0x9DD, 158, 230}, {0xB3D, 214, 246}, {0xD11, 122, 146}, {0xD5D, 193, 221}, {0xED2, 122, 146}, {0xFA8, 152, 182}, {0xFDF, 152, 182}, {0x102F, 152, ff7_japanese_edition ? 198u : 182u},
    };
    constexpr LayoutOperand page_words[] = {{0xA1C, 309, 352}, {0xA25, 86, 85}, {0xA2E, 9, 10}, {0xA37, 152, 133}};
    const LayoutOperand stat_bytes[] = {
        {0x49, 13, 12}, {0x50, 253, japanese_font ? 254u : 253u}, {0x89, 13, 12}, {0x95, 98, 116}, {0x1CC, 74, 88}, {0x1E8, 13, 12}, {0x1EF, 74, 88}, {0x20B, 26, 24}, {0x212, 74, 88}, {0x22E, 39, 36}, {0x235, 74, 88}, {0x251, 52, 48}, {0x258, 74, 88}, {0x274, 65, 60}, {0x27B, 74, 88}, {0x297, 78, 72}, {0x29E, 74, 88}, {0x3FA, 13, 12}, {0x448, 26, 24}, {0x496, 39, 36}, {0x4E4, 52, 48}, {0x532, 65, 60}, {0x580, 78, 72},
    };
    constexpr LayoutOperand slot_bytes[] = {{0x5A, 14, 16}, {0x87, 14, 16}, {0xFB, 14, 16}, {0x102, 249, 248}};
    constexpr LayoutOperand slot_words[] = {{0x124, 113, 128}, {0x12A, 12, 11}};
    constexpr uint32_t comparison_calls[] = {0x3B5, 0x403, 0x451, 0x49F, 0x4ED, 0x53B, 0x589};
    bool compatible = stats && slots && text && page == ff7_externals.menu_sub_705D16 && *reinterpret_cast<const uint16_t *>(page - 0xC) == 0x05C7 && *reinterpret_cast<const uint16_t *>(page + 0xF21) == 0x7D6A && call_target(page + 0xF54) == identity && call_target(page + 0xF6B) == portrait && call_target(page + 0xC99) == slots && call_target(page + 0xE0A) == slots && call_target(page + 0xE59) == slots && layout_matches<byte>(page, page_bytes) && layout_matches<uint32_t>(page, page_dwords) && layout_matches<uint16_t>(page, page_words) && layout_matches<byte>(stats, stat_bytes) && layout_matches<byte>(slots, slot_bytes) && layout_matches<uint16_t>(slots, slot_words);
    if (compatible)
        for (const uint32_t offset : {0xFACu, 0xFE3u, 0x1033u})
            compatible &= call_target(page + offset) == text;
    if (compatible)
        for (const uint32_t offset : comparison_calls)
            compatible &= call_target(stats + offset) == reinterpret_cast<uint32_t>(draw_number);
    if (compatible && japanese_font)
        compatible = text == ff7_externals.psx_japanese_menu_text && call_target(stats + 0x97) == reinterpret_cast<uint32_t>(ff7_externals.menu_sub_6FAC38);
    if (!compatible)
    {
        ffnx_error("FF7 PSX Equipment menu: native layout sites do not match executable version %u.\n", version);
        return;
    }
    const uint32_t rects = get_absolute_value(page - 0xC, 6);
    if (std::memcmp(reinterpret_cast<const void *>(rects), pc_rects, sizeof(pc_rects)) != 0)
    {
        ffnx_error("FF7 PSX Equipment menu: native window table does not match executable version %u.\n", version);
        return;
    }
    patch_layout_bytes(page, page_bytes);
    patch_layout_dwords(page, page_dwords);
    for (const auto &operand : page_words)
        patch_code_word(page + operand.offset, static_cast<uint16_t>(operand.psx));
    patch_layout_bytes(stats, stat_bytes);
    patch_layout_bytes(slots, slot_bytes);
    for (const auto &operand : slot_words)
        patch_code_word(slots + operand.offset, static_cast<uint16_t>(operand.psx));
    for (const uint32_t offset : comparison_calls)
        replace_call_function(stats + offset, draw_equipment_comparison);
    if (japanese_font)
        replace_call_function(stats + 0x97, draw_aligned_small_character);
    draw_menu_text = reinterpret_cast<decltype(draw_menu_text)>(text);
    replace_call_function(page + 0xF23, draw_equipment_heading);
    memcpy_code(rects, psx_rects, sizeof(psx_rects));
    widen_system_page<4>(page);
}

void install_item_layout(uint32_t portrait, uint32_t identity)
{
    const uint32_t page = ff7_externals.menu_subs_call_table[1];
    const uint32_t table_load = page - 0x16E;
    const uint32_t tab_pitch = version == VERSION_FF7_102_DE ? 60 : 47;
    constexpr short pc_rects[][4] = {{0, 0, 320, 26}, {0, 26, 320, 26}, {0, 47, 320, 193}, {110, 13, 73, 114}};
    const short psx_rects[][4] = {{0, 5, 364, 24}, {0, 29, 364, 24}, {0, 49, 364, 172}, {132, 17, ff7_japanese_edition ? short(55) : short(87), 106}};
    const LayoutOperand page_bytes[] = {
        {0xA66, 60, 56},        {0xA69, 81, 75},
        {0xA81, 60, 56},        {0xA84, 81, 75},
        {0xAA7, 19, 16},        {0xAAA, 55, 60},
        {0xB00, 13, 12},        {0xB09, tab_pitch, 56},
        {0xB0C, 7, 8},          {0xB2B, 13, 12},
        {0xB34, tab_pitch, 56}, {0xB37, 7, 8},
        {0xB4E, 19, 16},        {0xB51, 55, 60},
        {0xBAC, 32, 35},        {0xBAE, 14, 16},
        {0xBC9, 13, 12},        {0xBD1, tab_pitch, 56},
        {0xBD4, 7, 8},          {0xC2A, 32, 35},
        {0xC2C, 14, 16},        {0xC47, 13, 12},
        {0xC50, tab_pitch, 56}, {0xC53, 7, 8},
        {0xC67, 18, 16},        {0xC6A, 65, 60},
        {0xCD2, 32, 35},        {0xCD4, 14, 16},
        {0xCEF, 13, 12},        {0xCF8, tab_pitch, 56},
        {0xCFB, 7, 8},          {0xD18, 13, 12},
        {0xD1C, 9, 8},          {0xD2A, 15, 18},
        {0xD72, 13, 12},        {0xD76, 7, 6},
        {0xD83, 7, 8},          {0xDB5, 13, 12},
        {0xDBE, tab_pitch, 56}, {0xDC1, 7, 8},
        {0xE17, 32, 35},        {0xE19, 14, 16},
        {0xE71, 60, 56},        {0xE74, 63, 59},
        {0xE77, 67, 80},        {0xE8E, 60, 56},
        {0xE91, 58, 54},        {0xE94, 19, 22},
        {0xEAA, 48, 50},        {0xEF7, 9, ff7_japanese_edition ? 11u : 13u},
        {0xEFD, tab_pitch, 56}, {0xF00, version == VERSION_FF7_102_DE ? 28u : 29u, 34},
        {0xF17, 51, 53},        {0xF57, 19, 16},
        {0xF5F, 19, 16},        {0xF6A, 5, 4},
        {0xF6E, 251, 0},        {0xF75, 237, 244},
        {0xF88, 57, 56},        {0xFA4, 19, 16},
        {0xFA7, 57, 60},        {0x10E4, 19, 16},
        {0x10F3, 5, 4},         {0x10F7, 55, 58},
        {0x11AE, 19, 16},       {0x11BD, 5, 4},
        {0x11C1, 53, 56},       {0x11E3, 19, 16},
        {0x11F2, 5, 4},         {0x11F6, 57, ff7_japanese_edition ? 58u : 60u},
        {0x1219, 19, 16},       {0x1228, 5, 4},
        {0x122C, 56, 59},       {0x132E, 18, 16},
        {0x1337, 5, 4},         {0x133B, 62, 58},
        {0x1348, 27, 32},
    };
    constexpr LayoutOperand page_dwords[] = {
        {0xAAD, 149, 169}, {0xB54, 149, 169}, {0xC73, 146, 166}, {0xEA0, 192, 171}, {0xEA5, 150, 170}, {0xF0D, 186, 165}, {0xF12, 320, 364}, {0xF7B, 361, 260}, {0xF8B, 145, 165}, {0xFAA, 149, 169}, {0x10FA, 186, 214}, {0x11C4, 171, 196}, {0x11F9, 274, 319}, {0x122F, 275, 320}, {0x1342, 146, 166},
    };
    constexpr LayoutOperand page_words[] = {
        {0xFF2, 309, 352}, {0xFFB, 51, 53}, {0x1004, 9, 10}, {0x100D, 186, 165}, {0x126A, 309, 352}, {0x1273, 51, 53}, {0x127C, 9, 10}, {0x1285, 186, 165},
    };
    if (*reinterpret_cast<const uint16_t *>(table_load) != 0x05C7 || call_target(page + 0xE78) != identity || call_target(page + 0xE95) != portrait || !layout_matches<byte>(page, page_bytes) || !layout_matches<uint32_t>(page, page_dwords) || !layout_matches<uint16_t>(page, page_words))
    {
        ffnx_error("FF7 PSX Item menu: native layout sites do not match executable version %u.\n", version);
        return;
    }
    const uint32_t rects = get_absolute_value(table_load, 6);
    if (std::memcmp(reinterpret_cast<const void *>(rects), pc_rects, sizeof(pc_rects)) != 0)
    {
        ffnx_error("FF7 PSX Item menu: native window table does not match executable version %u.\n", version);
        return;
    }
    patch_layout_bytes(page, page_bytes);
    patch_layout_dwords(page, page_dwords);
    for (const auto &operand : page_words)
        patch_code_word(page + operand.offset, static_cast<uint16_t>(operand.psx));
    memcpy_code(rects, psx_rects, sizeof(psx_rects));
    widen_system_page<1>(page);
}

int draw_materia_category_cursor(int x, int y, float depth)
{
    return draw_menu_cursor(x + 18, y, depth);
}

int draw_party_equipment_label(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(x, y + (use_psx_japanese_font() ? 3 : 0), text, color, depth);
}

int draw_materia_ap(int x, int y, uint32_t value, char slots, char color, int depth)
{
    return draw_number(x == 119 ? 143 : 150, y, value, slots, color, depth);
}

int draw_materia_master(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(150, use_psx_japanese_font() ? y - 2 : y, text, color, depth);
}

bool materia_dynamic_support = false;
int (*materia_format_number)(int, int, uint32_t, char, char, int);
int (*materia_draw_glyph)(int, int, byte, byte, int);

struct MateriaListCursor
{
    int column, row, columns, rows, field_10, top, field_18, total_rows;
    int field_20, scroll, field_28, field_2C, scrolling, field_34, field_38;
};

static_assert(sizeof(MateriaListCursor) == 60);
MateriaListCursor *materia_summon_cursor;
const byte *materia_summons;
const int *materia_party_index;
const int *materia_state;
const int *materia_category;
const short **materia_command_rects;
const short **materia_page_rects;
byte *(*materia_kernel_text)(int, int, int);
int (*materia_native_cursors)(char);
int (*materia_draw_scrollbar)(const short *, float);
int(__thiscall *materia_reset_clip)(void *);
int (*materia_draw_mp)(int, int, int, int, int);

int draw_materia_mp_label(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(x + 7, y, text, color, depth);
}

byte materia_summon_id(int row, int column)
{
    return materia_summons[1088 * *materia_party_index + 8 * (2 * row + column)];
}

int draw_materia_cursors(char frame)
{
    if (*materia_state != 6)
        return materia_native_cursors(frame);

    if (frame & 2)
        draw_menu_cursor(138, 34 + 24 * *materia_category, 0.1f);
    const auto &cursor = *materia_summon_cursor;
    const short *rect = *materia_command_rects + 4;
    int result = draw_menu_cursor(rect[0] + 120 * cursor.column, rect[1] + 8 + 16 * cursor.row, 0.1f);
    const byte id = materia_summon_id(cursor.top + cursor.row, cursor.column);
    if (id != 0xFF)
        result = draw_menu_text(16, (*materia_page_rects)[5] + 6, materia_kernel_text(1, id, 0), 7, 0.101f);
    return result;
}

int draw_materia_summons()
{
    const auto &cursor = *materia_summon_cursor;
    const short *rect = *materia_command_rects + 4;
    set_menu_clip(0, 5, display_width, 219);
    const short scrollbar[] = {3, 16, short(cursor.top), short(rect[0] + 238), short(rect[1] + 3), 10, 50};
    materia_draw_scrollbar(scrollbar, 0.1f);
    for (int row = 0; row < 3 + (cursor.scrolling != 0); ++row)
        for (int column = 0; column < 2; ++column)
        {
            if (cursor.top + row >= 8)
                continue;
            const byte id = materia_summon_id(cursor.top + row, column);
            if (id != 0xFF)
                draw_menu_text(rect[0] + 24 + 120 * column, rect[1] + 6 + 16 * row + 4 * cursor.scroll, materia_kernel_text(1, id, 8), 7, 0.1f);
        }
    materia_reset_clip(common_externals.get_game_object());
    const int mp_x = rect[0] + rect[2];
    materia_draw_mp(mp_x, rect[1], 2 * (cursor.top + cursor.row) + cursor.column, *materia_party_index, 1);
    draw_menu_window(rect, 0.1f);
    short mp_rect[4];
    set_window_rect(mp_rect, mp_x, rect[1], (*materia_command_rects)[10], (*materia_command_rects)[11]);
    return draw_menu_window(mp_rect, 0.1f);
}

int draw_materia_support_text(int x, int y, byte *text, byte color, float depth)
{
    return draw_small_menu_text(18, 152, text, color, depth);
}

int clip_materia_inventory(int x, int y, int width, int height)
{
    return set_menu_clip(0, 97, display_width, 121);
}

template <int X> int draw_materia_support_value(int x, int y, uint32_t value, char slots, char color, int depth)
{
    return materia_format_number(materia_dynamic_support ? x + 3 : X, 154, value, slots, color, depth);
}

template <int X> int draw_materia_support_glyph(int x, int y, byte glyph, byte color, int depth)
{
    return materia_draw_glyph(materia_dynamic_support ? x + 3 : X, use_psx_japanese_font() ? 152 : 154, glyph, color, depth);
}

void install_materia_layout(uint32_t portrait, uint32_t identity)
{
    const uint32_t page = ff7_externals.menu_subs_call_table[3];
    const uint32_t cursor = call_target(page + 0x337);
    const uint32_t description = call_target(page + 0x33F);
    const uint32_t body = call_target(page + 0x348);
    const uint32_t header = call_target(page + 0x350);
    const uint32_t slots = call_target(page + 0x48F);
    const uint32_t exchange = call_target(page + 0x588);
    if (!cursor || !description || !body || !header || !slots || !exchange)
    {
        ffnx_error("FF7 PSX Materia menu: native helpers do not match executable version %u.\n", version);
        return;
    }

    const uint32_t details = call_target(body + 0x92);
    const uint32_t inventory = call_target(body + 0x101);
    const uint32_t commands = call_target(body + 0x117);
    const uint32_t magic = call_target(body + 0x19A);
    const uint32_t summon = call_target(body + 0x1A9);
    const uint32_t enemy = call_target(body + 0x1B8);
    const uint32_t exchange_header = call_target(exchange + 0x203);
    const uint32_t exchange_inventory = call_target(exchange + 0x33A);
    if (!details || !inventory || !commands || !magic || !summon || !enemy || !exchange_header || !exchange_inventory)
    {
        ffnx_error("FF7 PSX Materia menu: native detail helpers do not match executable version %u.\n", version);
        return;
    }
    const bool dynamic_support = version == VERSION_FF7_102_FR || version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP;
    const uint32_t details_tail = version == VERSION_FF7_102_DE ? 0xBD : dynamic_support ? 0xCC : 0;
    const auto detail_site = [details_tail](uint32_t offset) { return offset + (offset >= 0x6F0 ? details_tail : 0); };
    const uint32_t effects = call_target(details + detail_site(0x73E));
    const uint32_t mp = call_target(magic + 0x329);
    const uint32_t clip = call_target(inventory + 0x14);
    const uint32_t text = call_target(description + 0xB0);
    const uint32_t native_cursor = call_target(cursor + 0x49);
    if (!effects || !mp || !clip || !text || !native_cursor)
    {
        ffnx_error("FF7 PSX Materia menu: native drawing helpers do not match executable version %u.\n", version);
        return;
    }
    const uint32_t table_load = cursor - 0x695;
    const bool japanese = use_psx_japanese_font();
    const uint32_t native_weapon_x = dynamic_support ? 155 : 160;
    const uint32_t native_label_x = dynamic_support ? 129 : 134;
    const uint32_t native_slot_label_x = version == VERSION_FF7_102_FR ? 135 : version == VERSION_FF7_102_SP ? 132 : 140;
    const short native_arrange_width = version == VERSION_FF7_102_FR ? 70 : version == VERSION_FF7_102_DE ? 90 : version == VERSION_FF7_102_SP ? 84 : 64;
    struct MateriaLayout
    {
        uint32_t base;
        std::initializer_list<LayoutOperand> bytes, dwords, words;
    };
    const MateriaLayout layouts[] = {
        {page,
         {
             {0x38E, 16, 20},
             {0x3CB, 42, 44},
             {0x3E6, 16, japanese ? 23u : 20u},
             {0x401, 42, japanese ? 47u : 44u},
             {0x41C, 30, japanese ? 35u : 33u},
             {0x443, 56, 57},
             {0x489, 30, 32},
             {0x4CF, 55, 56},
             {0xF01, 0, 2},
             {0xF07, 16, 8},
             {0xF09, 1, 2},
             {0xF11, 1, 2},
         },
         {{0x390, native_weapon_x, 186}, {0x3CD, native_weapon_x, 186}, {0x3E8, native_label_x, 154}, {0x403, native_label_x, 154}, {0x41E, native_slot_label_x, 162}, {0x445, native_slot_label_x, 162}, {0x48B, 179, 214}, {0x4D1, 179, 214}},
         {}},
        {header, {{0xF, 15, 19}, {0x11, 52, 62}, {0x27, 10, 14}, {0x29, 9, 10}}, {}, {}},
        {slots, {{0x87, 14, 16}, {0xC4, 14, 16}, {0xF1, 14, 16}, {0x165, 14, 16}, {0x16C, 249, 248}}, {}, {{0x18E, 113, 128}, {0x194, 12, 11}}},
        {description, {{0xAC, 7, 6}, {0xAF, 8, 16}, {0x147, 7, 6}, {0x14A, 8, 16}, {0x1D9, 7, 6}, {0x1DC, 8, 16}}, {}, {}},
        {cursor,
         {
             {0x42, 26, 24}, {0x45, 31, 34},  {0x63, 26, 24},  {0x66, 31, 34},  {0x70, 14, 16},  {0x9C, 26, 24}, {0x9F, 31, 34},    {0xA9, 14, 16}, {0xC5, 13, 12},  {0xC8, 107, 100}, {0xF0, 26, 24},    {0xF3, 31, 34},  {0x10F, 37, 44}, {0x113, 239, 236}, {0x125, 7, 8},   {0x140, 13, 12}, {0x144, 9, 8},   {0x19D, 7, 6},   {0x1A0, 14, 16}, {0x1C5, 26, 24}, {0x1C8, 31, 34}, {0x1EB, 17, 16},   {0x1EF, 9, 8},   {0x202, 65, 78}, {0x206, 253, 0}, {0x267, 7, 6}, {0x26A, 14, 16}, {0x28F, 26, 24}, {0x292, 31, 34}, {0x2B4, 17, 16}, {0x2B8, 9, 8},
             {0x31A, 7, 6},  {0x31D, 14, 16}, {0x341, 26, 24}, {0x344, 31, 34}, {0x366, 17, 16}, {0x36A, 9, 8},  {0x37E, 100, 120}, {0x3DE, 7, 6},  {0x3E1, 14, 16}, {0x3FB, 13, 12},  {0x3FE, 107, 100}, {0x437, 13, 12}, {0x43B, 6, 5},   {0x448, 15, 18},   {0x46B, 13, 12}, {0x46F, 6, 5},   {0x47C, 15, 18}, {0x4C3, 13, 12}, {0x4C7, 5, 6},   {0x4D5, 7, 8},   {0x510, 13, 12}, {0x513, 107, 100}, {0x535, 13, 12}, {0x539, 26, 24}, {0x547, 27, 32}, {0x566, 7, 6}, {0x573, 7, 8},   {0x592, 23, 21}, {0x5A0, 54, 64}, {0x5BE, 37, 34}, {0x5CC, 54, 64},
         },
         {{0x73, 157, 188}, {0xAC, 157, 188}, {0xCB, 181, 208}, {0x401, 181, 208}, {0x516, 174, 208}},
         {}},
        {inventory, {{0x99, 13, 12}, {0xAC, 105, 98}, {0x195, 13, 12}, {0x1A8, 105, 98}}, {{0xAF, 214, 246}, {0x1AB, 202, 230}}, {{0xEA, 309, 352}, {0xF3, 99, 97}, {0xFC, 9, 10}, {0x105, 139, 121}}},
        {commands, {{0xDA, 13, 12}, {0xDE, 6, japanese ? 7u : 5u}, {0xED, 37, 44}, {0xF6, 5, 6}}, {}, {}},
        {magic, {{0x15B, 17, 16}, {0x15F, 7, 6}, {0x168, 5, 4}, {0x17A, 65, 78}, {0x17E, 17, 24}, {0x29B, 17, 16}, {0x29F, 9, 8}, {0x2A7, 9, 4}, {0x2BA, 65, 78}, {0x2BE, 61, 68}}, {{0x60, 199, 238}}, {{0x7D, 9, 10}, {0x83, 54, 50}}},
        {summon, {{0x127, 17, 16}, {0x12B, 7, 6}, {0x134, 5, 4}}, {{0x60, 199, 238}}, {{0x7D, 9, 10}, {0x83, 54, 50}}},
        {enemy, {{0x154, 17, 16}, {0x158, 7, 6}, {0x161, 5, 4}, {0x174, 100, 120}, {0x178, 20, 24}}, {{0x60, 199, 238}}, {{0x7D, 9, 10}, {0x83, 54, 50}}},
        {mp, {{0xB, 10, 12}, {0xA6, 4, 4}, {0x12C, 4, 4}, {0x162, 32, 30}, {0x169, 16, 19}, {0x18D, 32, 30}, {0x194, 16, 19}, {0x1B3, 32, 30}, {0x1BA, 29, 35}, {0x204, 45, 42}, {0x20B, 16, 19}, {0x22F, 45, 42}, {0x236, 16, 19}, {0x255, 45, 42}, {0x25C, 29, 35}, {0x27E, 20, 18}, {0x2A8, 20, 18}, {0x2AF, 22, 25}, {0x2D1, 20, 18}, {0x2D8, 18, 21}}, {}, {}},
        {details,
         {
             {0x58, 122, japanese ? 118u : 114u}, {0x5A, 20, japanese ? 38u : 24u}, {0x78, 107, 100}, {0x7A, 20, japanese ? 30u : 24u}, {0xB1, 106, 99}, {0xB3, 7, japanese ? 16u : 8u}, {0x12E, 106, 99}, {0x134, 13, 15}, {0x137, 104, 124}, {0x15C, 106, 99}, {0x162, 13, 15}, {0x165, 104, 124}, {0x1BB, 122, 114}, {0x1D5, 122, 114}, {0x1F2, version == VERSION_FF7_102_DE ? 24u : version == VERSION_FF7_102_SP ? 29u : 54u, 60}, {0x20D, 94, 112}, {0x223, 122, japanese ? 112u : 114u}, {0x225, 104, 124}, {0x240, 4, 8}, {0x25B, 94, 112}, {0x30B, 13, 12}, {0x313, 20, 24}, {0x355, 17, 20}, {0x3DC, 13, 12}, {0x3E5, 20, 24}, {0x710, 15, 18}, {0x735, 15, 18}, {0x763, 78, 73}, {0x76F, 20, 24}, {0x81A, 13, 12}, {0x838, 78, 93}, {0x83B, 24, 29}, {0x8D1, 15, 13}, {0x8D4, 123, 115}, {0x8E3, 13, 15}, {0x8E6, 20, 24}, {0x917, 15, 13}, {0x91A, 123, 115}, {0x929, 13, 15}, {0x92C, 20, 24},
         },
         {
             {0x188, 135, 126},
             {0x1ED, 135, japanese ? 124u : 126u},
             {0x208, 150, 140},
             {0x23B, 150, 140},
             {0x256, 150, 140},
             {0x30D, 163, 152},
             {0x350, 163, 152},
             {0x3DF, 163, 152},
             {0x70B, 163, 152},
             {0x730, 163, 152},
             {0x765, 150, 180},
             {0x76A, 153, 143},
             {0x7BE, 13, 12},
             {0x7F8, 13, 12},
             {0x81D, 155, 144},
             {0x826, 13, 12},
         },
         {{0x858, 20, 24}, {0x85E, 152, 143}, {0x864, 150, 180}, {0x86A, 81, 73}}},
        {effects, {{0x68, 12, 11}, {0x97, 12, 11}, {0xD9, 12, 11}, {0x109, 12, 11}, {0x112, 100, 120}, {0x132, 12, 11}}, {{0x6B, 165, japanese ? 152u : 154u}, {0x71, 150, 180}, {0x99, 165, japanese ? 152u : 154u}, {0x9F, 150, 180}, {0xDC, 165, 154}, {0xE2, 157, 188}, {0x10C, 163, 152}, {0x135, 164, japanese ? 152u : 154u}, {0x13B, 169, 202}}, {}},
        {exchange,
         {
             {0xA8, 13, 12}, {0xB7, 46, 42}, {0xBB, 67, 68}, {0xCF, 14, 16}, {0xD2, 34, 41}, {0x101, 13, 12}, {0x110, 47, 42}, {0x114, 60, 56}, {0x122, 6, 7}, {0x166, 13, 12}, {0x16F, 47, 42}, {0x17C, 14, 16}, {0x17F, 36, 43}, {0x1E6, 32, 35}, {0x1E8, 8, 16}, {0x200, 7, 11}, {0x202, 14, 16}, {0x246, 32, 35}, {0x248, 8, 16}, {0x25F, 7, 11}, {0x261, 14, 16}, {0x288, 18, 16}, {0x28C, 9, 8}, {0x29A, 9, 11}, {0x2E6, 32, 35}, {0x2E8, 8, 16}, {0x305, 7, 11}, {0x307, 14, 16}, {0x322, 13, 12}, {0x32A, 47, 42}, {0x32E, 57, 58}, {0x331, 8, 10}, {0x3E1, 47, 42}, {0x3EE, 52, 53}, {0x450, 16, 15}, {0x457, 56, 70}, {0x4A8, 29, 27}, {0x4AF, 56, 70}, {0x4DD, 5, 4}, {0x4E4, 28, 33}, {0x4FF, 17, japanese ? 18u : 16u}, {0x506, 28, 33}, {0x521, 30, japanese ? 30u : 28u}, {0x528, 28, 33}, {0x533, 47, 42}, {0x59F, 5, 6},
         },
         {{0x535, 180, 205}},
         {{0x5AE, 55, 56}, {0x5B7, 9, 10}, {0x5C0, 183, 162}}},
        {exchange_header, {{0x34, 14, 16}, {0xFB, 7, 11}, {0x101, 13, 15}, {0x12B, 7, 11}, {0x131, 13, 15}}, {{0x103, 142, 170}, {0x134, 142, 170}}, {}},
        {exchange_inventory, {{0x95, 18, 16}, {0xA3, 5, 4}, {0x177, 18, 16}, {0x17E, 254, 255}, {0x187, 5, 4}, {0x190, 14, 16}}, {{0x1F, 214, 246}, {0x26, 58, 56}}, {{0xDC, 309, 352}, {0xE5, 55, 56}, {0xEE, 9, 10}, {0xF7, 183, 162}}},
    };
    const short pc_rects[][4] = {
        {0, 0, 320, 73}, {0, 73, 320, 26}, {0, 94, 194, 146}, {190, 94, 130, 146}, {0, 94, 320, 146}, {123, 18, native_arrange_width, 60}, {47, 13, 187, 55}, {0, 0, 266, 26}, {0, 26, 320, 26}, {190, 51, 130, 189}, {174, 51, 16, 189},
    };
    const short psx_rects[][4] = {
        {0, 5, 364, 68}, {0, 73, 364, 24}, {0, 93, 222, 128}, {218, 93, 146, 128}, {0, 93, 364, 128}, {148, 22, short(japanese ? 64 : native_arrange_width + 12), 56}, {short(japanese ? 88 : 56), 17, short(japanese ? 172 : 224), 51}, {0, 5, 300, 24}, {0, 29, 364, 24}, {218, 53, 146, 168}, {199, 53, 19, 168},
    };
    constexpr short pc_commands[][4] = {{24, 107, 0, 60}, {24, 172, 209, 60}, {0, 0, 58, 60}};
    constexpr short psx_commands[][4] = {{28, 100, 0, 56}, {28, 160, 251, 56}, {0, 0, 69, 56}};
    constexpr short pc_widths[] = {50, 87, 127, 160};
    constexpr short psx_widths[] = {60, 104, 152, 192};
    struct SupportRow
    {
        uint32_t text, number, sign, percent;
        decltype(materia_format_number) draw_number;
        decltype(materia_draw_glyph) draw_sign, draw_percent;
    };
    const SupportRow support_rows[] = {
        {0x433, 0x456, 0x471, 0x48C, draw_materia_support_value<84>, draw_materia_support_glyph<76>, draw_materia_support_glyph<98>}, {0x4AC, 0x4D0, 0x4EB, 0x506, draw_materia_support_value<84>, draw_materia_support_glyph<76>, draw_materia_support_glyph<98>}, {0x526, 0x54A, 0x565, 0x580, draw_materia_support_value<86>, draw_materia_support_glyph<78>, draw_materia_support_glyph<100>}, {0x59D, 0x5C0, 0x5DB, 0x5F6, draw_materia_support_value<68>, draw_materia_support_glyph<60>, draw_materia_support_glyph<82>}, {0x616, 0x63A, 0x655, 0x670, draw_materia_support_value<60>, draw_materia_support_glyph<52>, draw_materia_support_glyph<74>}, {0x690, 0x6B4, 0x6CF, 0x6EA, draw_materia_support_value<68>, draw_materia_support_glyph<60>, draw_materia_support_glyph<82>},
    };
    const auto support_site = [dynamic_support](size_t index, uint32_t offset, uint32_t extra) { return offset + (dynamic_support ? 34 * index + extra : 0); };
    const uint32_t format_number = call_target(details + support_site(0, support_rows[0].number, 24));
    const uint32_t glyph = call_target(details + support_site(0, support_rows[0].sign, 29));
    bool compatible = format_number && glyph;
    compatible &= *reinterpret_cast<const uint16_t *>(table_load) == 0x05C7 && *reinterpret_cast<const uint16_t *>(table_load + 10) == 0x05C7 && *reinterpret_cast<const uint16_t *>(table_load + 20) == 0x05C7;
    compatible &= call_target(header + 0x12) == identity && call_target(header + 0x2A) == portrait && call_target(page + 0x4D5) == slots;
    compatible &= call_target(exchange + 0x459) == slots && call_target(exchange + 0x4B1) == slots && call_target(exchange + 0x262) == exchange_header && call_target(exchange + 0x308) == exchange_header;
    for (const auto &layout : layouts)
    {
        if (!layout.base)
        {
            compatible = false;
            continue;
        }
        for (const auto &operand : layout.bytes)
            compatible &= *reinterpret_cast<const byte *>(layout.base + (layout.base == details ? detail_site(operand.offset) : operand.offset)) == operand.pc;
        for (const auto &operand : layout.dwords)
            compatible &= get_absolute_value(layout.base, layout.base == details ? detail_site(operand.offset) : operand.offset) == operand.pc;
        for (const auto &operand : layout.words)
            compatible &= *reinterpret_cast<const uint16_t *>(layout.base + (layout.base == details ? detail_site(operand.offset) : operand.offset)) == operand.pc;
    }
    for (size_t index = 0; index < std::size(support_rows); ++index)
    {
        const auto &row = support_rows[index];
        const uint32_t de_shortening = version == VERSION_FF7_102_DE && index == 5 ? 5 : 0;
        compatible &= call_target(details + support_site(index, row.text, 0)) == text;
        compatible &= call_target(details + support_site(index, row.number, 24) - de_shortening) == format_number;
        compatible &= call_target(details + support_site(index, row.sign, 29) - 2 * de_shortening) == glyph;
        compatible &= call_target(details + support_site(index, row.percent, 34) - 3 * de_shortening) == glyph;
    }
    for (uint32_t offset : {0x49u, 0xF7u, 0x1CCu, 0x296u, 0x348u})
        compatible &= call_target(cursor + offset) == native_cursor;
    for (uint32_t offset : {0x18Eu, 0x1BEu})
        compatible &= call_target(details + offset) == reinterpret_cast<uint32_t>(draw_number);
    compatible &= call_target(details + 0x1D8) == text && call_target(effects + 0x113) == text;
    compatible &= call_target(exchange + 0x3A3) == clip && call_target(exchange + 0x603) == clip && call_target(exchange_inventory + 0x14) == clip;
    compatible &= call_target(magic + 0x36) == clip && call_target(summon + 0x36) == clip && call_target(enemy + 0x36) == clip;
    compatible &= call_target(commands + 0xF8) == text && call_target(mp + 0xA8) == text && call_target(mp + 0x12E) == text;
    compatible &= call_target(summon + 0x19C) == mp && call_target(summon + 0x1B2) == reinterpret_cast<uint32_t>(draw_menu_window);
    compatible &= get_absolute_value(cursor, 0xD) == 1088 && get_absolute_value(summon, 0x9E) == 1088;
    compatible &= get_absolute_value(summon, 0xA4) == get_absolute_value(cursor, 0x12) + 0x2C8;
    compatible &= get_absolute_value(cursor, 7) == get_absolute_value(summon, 0x98);
    compatible &= get_absolute_value(page, 0xF17) == get_absolute_value(summon, 0x183);
    compatible &= get_absolute_value(summon, 0x156) == get_absolute_value(table_load, 12);
    compatible &= get_absolute_value(summon, 0xBF) == get_absolute_value(page, 0xF17) + 20;
    compatible &= get_absolute_value(summon, 0xAF) == get_absolute_value(page, 0xF17) + 48;
    const uint32_t kernel_text = call_target(summon + 0x10F);
    const uint32_t scrollbar = call_target(summon + 0x8E);
    const uint32_t reset_clip = call_target(summon + 0x14F);
    compatible &= kernel_text && scrollbar && reset_clip;
    if (!compatible)
    {
        ffnx_error("FF7 PSX Materia menu: native layout sites do not match executable version %u.\n", version);
        return;
    }
    auto *rects = reinterpret_cast<short (*)[4]>(get_absolute_value(table_load, 6));
    auto *command_rects = reinterpret_cast<short (*)[4]>(get_absolute_value(table_load, 16));
    auto *widths = reinterpret_cast<short *>(get_absolute_value(table_load, 26));
    compatible &= !std::memcmp(rects, pc_rects, sizeof(pc_rects)) && !std::memcmp(command_rects, pc_commands, sizeof(pc_commands)) && !std::memcmp(widths, pc_widths, sizeof(pc_widths));
    if (!compatible)
    {
        ffnx_error("FF7 PSX Materia menu: native layout sites do not match executable version %u.\n", version);
        return;
    }

    draw_menu_text = reinterpret_cast<decltype(draw_menu_text)>(text);
    draw_menu_cursor = reinterpret_cast<decltype(draw_menu_cursor)>(native_cursor);
    set_menu_clip = reinterpret_cast<decltype(set_menu_clip)>(clip);
    materia_dynamic_support = dynamic_support;
    materia_format_number = reinterpret_cast<decltype(materia_format_number)>(format_number);
    materia_draw_glyph = reinterpret_cast<decltype(materia_draw_glyph)>(glyph);
    materia_summon_cursor = reinterpret_cast<MateriaListCursor *>(get_absolute_value(page, 0xF17));
    materia_summons = reinterpret_cast<const byte *>(get_absolute_value(summon, 0xA4));
    materia_party_index = reinterpret_cast<const int *>(get_absolute_value(cursor, 7));
    materia_state = reinterpret_cast<const int *>(get_absolute_value(cursor, 0x1B));
    materia_category = reinterpret_cast<const int *>(get_absolute_value(cursor, 0x3C));
    materia_command_rects = reinterpret_cast<const short **>(get_absolute_value(summon, 0x156));
    materia_page_rects = reinterpret_cast<const short **>(get_absolute_value(table_load, 2));
    materia_kernel_text = reinterpret_cast<decltype(materia_kernel_text)>(kernel_text);
    materia_native_cursors = reinterpret_cast<decltype(materia_native_cursors)>(cursor);
    materia_draw_scrollbar = reinterpret_cast<decltype(materia_draw_scrollbar)>(scrollbar);
    materia_reset_clip = reinterpret_cast<decltype(materia_reset_clip)>(reset_clip);
    materia_draw_mp = reinterpret_cast<decltype(materia_draw_mp)>(mp);
    for (const auto &layout : layouts)
    {
        for (const auto &operand : layout.bytes)
            patch_code_byte(layout.base + (layout.base == details ? detail_site(operand.offset) : operand.offset), static_cast<byte>(operand.psx));
        for (const auto &operand : layout.dwords)
            patch_code_uint(layout.base + (layout.base == details ? detail_site(operand.offset) : operand.offset), operand.psx);
        for (const auto &operand : layout.words)
            patch_code_word(layout.base + (layout.base == details ? detail_site(operand.offset) : operand.offset), static_cast<WORD>(operand.psx));
    }
    for (size_t index = 0; index < std::size(support_rows); ++index)
    {
        const auto &row = support_rows[index];
        const uint32_t de_shortening = version == VERSION_FF7_102_DE && index == 5 ? 5 : 0;
        replace_call_function(details + support_site(index, row.text, 0), draw_materia_support_text);
        replace_call_function(details + support_site(index, row.number, 24) - de_shortening, row.draw_number);
        replace_call_function(details + support_site(index, row.sign, 29) - 2 * de_shortening, row.draw_sign);
        replace_call_function(details + support_site(index, row.percent, 34) - 3 * de_shortening, row.draw_percent);
    }
    memcpy_code(reinterpret_cast<uint32_t>(rects), psx_rects, sizeof(psx_rects));
    memcpy_code(reinterpret_cast<uint32_t>(command_rects), psx_commands, sizeof(psx_commands));
    memcpy_code(reinterpret_cast<uint32_t>(widths), psx_widths, sizeof(psx_widths));
    for (uint32_t offset : {0x49u, 0xF7u, 0x1CCu, 0x296u, 0x348u})
        replace_call_function(cursor + offset, draw_materia_category_cursor);
    for (uint32_t offset : {0x18Eu, 0x1BEu})
        replace_call_function(details + offset, draw_materia_ap);
    replace_call_function(details + 0x1D8, draw_materia_master);
    replace_call_function(effects + 0x113, draw_small_menu_text);
    replace_call_function(mp + 0xA8, draw_materia_mp_label);
    replace_call_function(mp + 0x12E, draw_materia_mp_label);
    replace_call_function(page + 0x337, draw_materia_cursors);
    replace_call_function(body + 0x1A9, draw_materia_summons);
    replace_call_function(magic + 0x36, clip_magic_list);
    replace_call_function(enemy + 0x36, clip_magic_list);
    replace_call_function(inventory + 0x14, clip_materia_inventory);
    replace_call_function(exchange_inventory + 0x14, clip_magic_list);
    replace_call_function(exchange + 0x3A3, clip_magic_list);
    replace_call_function(exchange + 0x603, clip_magic_list);
    widen_system_page<3>(page);
    materia_layout_enabled = true;
}

void install_magic_layout(uint32_t portrait, uint32_t identity)
{
    const uint32_t page = ff7_externals.menu_subs_call_table[2];
    const uint32_t table_load = page - 0x18F;
    const uint32_t header = call_target(page + 0x2776);
    const uint32_t text = call_target(page + 0x1837);
    const uint32_t clip = call_target(page + 0x1CA9);
    const bool japanese = use_psx_japanese_font();
    constexpr short pc_rects[][4] = {{0, 0, 320, 82}, {0, 82, 320, 26}, {0, 103, 320, 137}, {246, 22, 74, 60}, {249, 22, 71, 60}, {246, 0, 74, 26}};
    constexpr short psx_rects[][4] = {{0, 5, 364, 76}, {0, 81, 364, 24}, {0, 101, 364, 123}, {278, 25, 86, 56}, {295, 25, 69, 56}, {278, 5, 86, 24}};
    const LayoutOperand page_bytes[] = {
        {0x1421, 7, 6},
        {0x1493, 17, 16},
        {0x1497, 10, 9},
        {0x14A5, 13, 10},
        {0x14C7, 7, 6},
        {0x1504, 24, 22},
        {0x1543, 41, 38},
        {0x15DC, 60, 56},
        {0x15E3, 30, 28},
        {0x15FC, 60, 56},
        {0x1603, 30, 28},
        {0x1649, 60, 56},
        {0x1650, 6, 10},
        {0x1657, 64, 80},
        {0x166F, 60, 56},
        {0x1676, 6, 5},
        {0x167D, 18, 22},
        {0x16CF, 15, 14},
        {0x16EB, 26, 24},
        {0x16ED, 77, 91},
        {0x16F3, 22, 20},
        {0x16FA, 77, 91},
        {0x1766, 18, 16},
        {0x176A, 12, 11},
        {0x177D, 11, 13},
        {0x1781, 10, 20},
        {0x17A0, 18, 16},
        {0x17A4, 12, 11},
        {0x17B8, 11, 13},
        {0x17BC, 10, 20},
        {0x1804, 7, 6},
        {0x1807, 14, 16},
        {0x1828, 11, japanese ? 12u : 10u},
        {0x1966, 13, 12},
        {0x196A, 23, japanese ? 26u : 24u},
        {0x1982, 60, 72},
        {0x19C1, 13, 12},
        {0x19C5, 24, japanese ? 28u : 26u},
        {0x19DE, 60, 72},
        {0x1A13, 13, 12},
        {0x1A17, 24, japanese ? 28u : 26u},
        {0x1A30, 60, 72},
        {0x1A77, 13, 12},
        {0x1A7B, 24, japanese ? 28u : 26u},
        {0x1A94, 60, 72},
        {0x1AC9, 13, 12},
        {0x1ACD, 24, japanese ? 28u : 26u},
        {0x1AE6, 60, 72},
        {0x1B2C, 13, 12},
        {0x1B30, 24, japanese ? 28u : 26u},
        {0x1B49, 60, 72},
        {0x1B86, 28, 26},
        {0x1BBE, 7, 6},
        {0x1BCC, 14, 16},
        {0x1C07, 39, 36},
        {0x1C15, 20, 24},
        {0x1C54, 5, 4},
        {0x1C70, 8, 7},
        {0x1DB5, 18, 16},
        {0x1DB9, 9, 8},
        {0x1DC2, 5, 4},
        {0x1DCB, 11, 13},
        {0x1E1A, 18, 16},
        {0x1E1E, 12, 11},
        {0x1EA5, 7, 6},
        {0x1EA8, 14, 16},
        {0x1EC9, 11, japanese ? 12u : 10u},
        {0x1FF1, 13, 12},
        {0x1FF5, 23, japanese ? 26u : 24u},
        {0x200E, 60, 72},
        {0x204D, 13, 12},
        {0x2051, 24, japanese ? 28u : 26u},
        {0x206A, 60, 72},
        {0x209F, 13, 12},
        {0x20A3, 24, japanese ? 28u : 26u},
        {0x20BC, 60, 72},
        {0x2103, 13, 12},
        {0x2107, 24, japanese ? 28u : 26u},
        {0x2120, 60, 72},
        {0x2155, 13, 12},
        {0x2159, 24, japanese ? 28u : 26u},
        {0x2172, 60, 72},
        {0x21B8, 13, 12},
        {0x21BC, 24, japanese ? 28u : 26u},
        {0x21D5, 60, 72},
        {0x2212, 28, 26},
        {0x2247, 7, 6},
        {0x2255, 14, 16},
        {0x2293, 39, 36},
        {0x22A1, 19, 24},
        {0x22E0, 5, 4},
        {0x22FC, 8, 7},
        {0x23EF, 18, 16},
        {0x23F3, 9, 8},
        {0x23FC, 5, 4},
        {0x2458, 18, 16},
        {0x245C, 12, 11},
        {0x24E3, 7, 6},
        {0x24E6, 14, 16},
        {0x2507, 13, 12},
        {0x2548, 28, 26},
        {0x2580, 7, 6},
        {0x258E, 14, 16},
        {0x25CC, 39, 36},
        {0x25D9, 20, 24},
        {0x2617, 5, 4},
        {0x2634, 8, 7},
        {0x2726, 18, 16},
        {0x272A, 9, 8},
        {0x2733, 5, 4},
    };
    const LayoutOperand page_dwords[] = {
        {0x15B9, 84, 100}, {0x15C0, 54, 50}, {0x1717, 183, 171}, {0x171C, 146, 170}, {0x19E2, 154, japanese ? 180u : 184u}, {0x1A34, 173, japanese ? 202u : 206u}, {0x1A98, 154, japanese ? 180u : 184u}, {0x1AEA, 173, japanese ? 202u : 206u}, {0x1B4D, 158, japanese ? 180u : 189u}, {0x1DCF, 39, 48}, {0x1E31, 154, 176}, {0x206E, 154, japanese ? 180u : 184u}, {0x20C0, 173, japanese ? 202u : 206u}, {0x2124, 154, japanese ? 180u : 184u}, {0x2176, 173, japanese ? 202u : 206u}, {0x21D9, 158, japanese ? 180u : 189u}, {0x2405, 310, 352}, {0x246F, 154, 176}, {0x273C, 309, 352},
    };
    constexpr LayoutOperand page_words[] = {
        {0x1C46, 309, 352}, {0x1C62, 9, 10}, {0x22D2, 309, 352}, {0x22EE, 9, 10}, {0x260A, 309, 352}, {0x2626, 9, 10},
    };
    constexpr LayoutOperand header_bytes[] = {{0xF, 20, 28}, {0x11, 52, 62}, {0x27, 20, 23}, {0x29, 8, 10}};
    if (!text || !clip || !header || *reinterpret_cast<const uint16_t *>(table_load) != 0x05C7 || call_target(header + 0x12) != identity || call_target(header + 0x2A) != portrait || call_target(page + 0x1659) != identity || call_target(page + 0x167F) != portrait || call_target(page + 0x2335) != clip || call_target(page + 0x266C) != clip || !layout_matches<byte>(page, page_bytes) || !layout_matches<uint32_t>(page, page_dwords) || !layout_matches<uint16_t>(page, page_words) || !layout_matches<byte>(header, header_bytes))
    {
        ffnx_error("FF7 PSX Magic menu: native layout sites do not match executable version %u.\n", version);
        return;
    }
    for (uint32_t offset : {0x16E2u, 0x1837u, 0x1988u, 0x1B97u, 0x1ED7u, 0x2014u, 0x2220u, 0x2515u, 0x255Au})
        if (call_target(page + offset) != text)
        {
            ffnx_error("FF7 PSX Magic menu: native text call at +%X does not match executable version %u.\n", offset, version);
            return;
        }
    const uint32_t rects = get_absolute_value(table_load, 6);
    if (std::memcmp(reinterpret_cast<const void *>(rects), pc_rects, sizeof(pc_rects)) != 0)
    {
        ffnx_error("FF7 PSX Magic menu: native window table does not match executable version %u.\n", version);
        return;
    }
    draw_menu_text = reinterpret_cast<decltype(draw_menu_text)>(text);
    set_menu_clip = reinterpret_cast<decltype(set_menu_clip)>(clip);
    patch_layout_bytes(page, page_bytes);
    patch_layout_dwords(page, page_dwords);
    patch_layout_bytes(header, header_bytes);
    for (const auto &operand : page_words)
        patch_code_word(page + operand.offset, static_cast<uint16_t>(operand.psx));
    for (uint32_t offset : {0x1837u, 0x1ED7u, 0x2515u})
        replace_call_function(page + offset, draw_magic_requirement);
    for (uint32_t offset : {0x1988u, 0x2014u})
        replace_call_function(page + offset, draw_magic_effect);
    for (uint32_t offset : {0x1B97u, 0x2220u, 0x255Au})
        replace_call_function(page + offset, draw_magic_no_effect);
    for (uint32_t offset : {0x1CA9u, 0x2335u, 0x266Cu})
        replace_call_function(page + offset, clip_magic_list);
    replace_call_function(page + 0x16E2, draw_magic_target_name);
    memcpy_code(rects, psx_rects, sizeof(psx_rects));
    widen_system_page<2>(page);
}

void install_config_layout()
{
    const uint32_t page = ff7_externals.menu_subs_call_table[8];
    const uint32_t low_page = page + ((version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP) ? 7 : 0);
    const uint32_t body = call_target(low_page + 0x732);
    const uint32_t colors = call_target(low_page + 0x4B4);
    const uint32_t mapping = call_target(low_page + 0x4CC);
    const uint32_t mapping_shift = version == VERSION_FF7_102_FR ? 0x32 : version == VERSION_FF7_102_DE ? 0x2F : 0;
    const uint32_t label_stride = body ? *reinterpret_cast<const byte *>(body + 0x211) : 0;
    const bool japanese = use_psx_japanese_font();
    const auto body_site = [](uint32_t offset) { return version == VERSION_FF7_102_SP && offset >= 0x2F4 ? offset - 3 : offset; };
    const uint32_t equipment = ff7_externals.menu_sub_705D16;
    constexpr short pc_rects[][4] = {{0, 0, 320, 26}, {0, 26, 320, 214}};
    constexpr short psx_rects[][4] = {{0, 5, 364, 24}, {0, 29, 364, 195}};
    constexpr LayoutOperand page_bytes[] = {
        {0x44A, 7, 11}, {0x44C, 8, 16}, {0x461, 20, 18}, {0x472, 3, 12}, {0x497, 20, 18}, {0x4A7, 3, 12}, {0x4EF, 20, 18}, {0x500, 3, 12}, {0x527, 38, 36}, {0x53E, 31, 29}, {0x74A, 26, 24}, {0x74C, 51, 64}, {0x759, 5, 4},
    };
    constexpr LayoutOperand page_dwords[] = {
        {0x515, 139, 172}, {0x52E, 157, 162}, {0x54C, 132, 165}, {0x767, 132, 165}, {0x5AE, 177, 215}, {0x60E, 177, 215}, {0x64F, 177, 215}, {0x6C3, 136, 169}, {0x6F2, 136, 169},
    };
    constexpr LayoutOperand page_words[] = {{0x57F, 177, 215}, {0x61E, 177, 215}};
    LayoutOperand body_bytes[] = {
        {0x30, 31, 40}, {0x6D, 20, 18}, {0x75, 31, 40}, {0x94, 20, 18}, {0x9C, 31, 40}, {0x113, 20, 18}, {0x11A, 13, 65}, {0x11D, 133, 5}, {0x161, 40, 36}, {0x168, 13, 65}, {0x16B, 149, 21}, {0x1B9, 13, 65}, {0x1BC, 141, 13}, {0x21E, 60, 54}, {0x262, 60, 54}, {0x2C7, 48, japanese ? 40u : 52u}, {0x347, 80, 72}, {0x382, 100, 90}, {0x3BD, 120, 108}, {0x40F, 20, 18}, {0x416, 1, 2}, {0x436, 20, 18}, {0x43D, 1, 2}, {0x45A, 20, 18},
    };
    LayoutOperand body_dwords[] = {
        {0xD2, 132, 165}, {0x11E, 132, 165}, {0x16C, 132, 165}, {0x1AF, 140, 126}, {0x1BD, 132, 165}, {0x2BD, 160, 144}, {0x2CA, 170, japanese ? 213u : 189u}, {0x2EA, 160, 144}, {0x31C, 162, 146}, {0x322, 152, japanese ? 189u : 173u}, {0x33A, 147, 184}, {0x375, 147, 184}, {0x3B0, 147, 184}, {0x440, 284, 324},
    };
    LayoutOperand body_words[] = {{0x450, 147, 184}, {0x468, 134, 136}, {0x350, 7, 8}, {0x38B, 7, 8}, {0x3C6, 7, 8}};
    constexpr LayoutOperand color_bytes[] = {
        {0x4DA, 21, 18}, {0x4F0, 51, 65}, {0x524, 21, 19}, {0x53A, 51, 65}, {0x570, 39, 35}, {0x5A5, 13, 12}, {0x5C6, 26, 24}, {0x63C, 13, 12}, {0x683, 13, 12}, {0x687, 36, 33}, {0x6D4, 13, 12}, {0x71B, 13, 12}, {0x71F, 36, 33}, {0x76C, 13, 12}, {0x7B5, 13, 12}, {0x7B9, 36, 33}, {0x7F0, 13, 12}, {0x7F4, 36, 33}, {0x824, 13, 12}, {0x83F, 46, 43}, {0x851, 31, 29}, {0x881, 21, 18}, {0x883, 23, 26}, {0x8D3, 26, 24}, {0x8D5, 26, 32},
    };
    constexpr LayoutOperand color_dwords[] = {{0x55E, 139, 173}, {0x66D, 177, 213}, {0x704, 177, 213}, {0x79E, 177, 213}, {0x841, 184, 192}, {0x85E, 132, 165}, {0x89D, 199, 248}, {0x8F0, 196, 245}};
    constexpr LayoutOperand color_words[] = {{0x7DF, 177, 213}, {0x7FD, 134, 136}, {0x690, 7, 8}, {0x728, 7, 8}, {0x7C2, 7, 8}};
    constexpr uint32_t rgb_character_calls[] = {0x58A, 0x5AB, 0x5CC};
    LayoutOperand mapping_bytes[] = {
        {0x2FC, 38, 35}, {0x314, 38, 35}, {0x359, 58, 50}, {0x44D, 57, 49}, {0x486, 58, 50}, {mapping_shift ? 0x4BFu : 0x4C0u, 61, 53}, {0x4CC, 77, 109},
    };
    const LayoutOperand mapping_dwords[] = {
        {version == VERSION_FF7_102_FR ? 0xCu : 0x9u,
         version == VERSION_FF7_102_DE   ? 40u
         : version == VERSION_FF7_102_SP ? 38u
                                         : 50u,
         80},
        {0x316 + mapping_shift, 200, 239},
    };
    const uint32_t mapping_titles[] = {
        version == VERSION_FF7_102_FR   ? 0x55Au
        : version == VERSION_FF7_102_DE ? 0x557u
                                        : 0x513u,
        version == VERSION_FF7_102_FR   ? 0x574u
        : version == VERSION_FF7_102_DE ? 0x571u
                                        : 0x52Du,
        version == VERSION_FF7_102_FR   ? 0x58Eu
        : version == VERSION_FF7_102_DE ? 0x58Bu
                                        : 0x547u,
        version == VERSION_FF7_102_FR   ? 0x5A8u
        : version == VERSION_FF7_102_DE ? 0x5A5u
                                        : 0u,
    };
    for (auto &operand : mapping_bytes)
        operand.offset += mapping_shift;
    for (auto &operand : body_bytes)
        operand.offset = body_site(operand.offset);
    for (auto &operand : body_dwords)
        operand.offset = body_site(operand.offset);
    for (auto &operand : body_words)
        operand.offset = body_site(operand.offset);
    if (!body || !colors || !mapping || *reinterpret_cast<const uint16_t *>(page - 0x41) != 0x05C7 || !layout_matches<byte>(low_page, page_bytes) || !layout_matches<uint32_t>(low_page, page_dwords) || !layout_matches<uint16_t>(low_page, page_words) || !layout_matches<byte>(body, body_bytes) || !layout_matches<uint32_t>(body, body_dwords) || !layout_matches<uint16_t>(body, body_words) || !layout_matches<byte>(colors, color_bytes) || !layout_matches<uint32_t>(colors, color_dwords) || !layout_matches<uint16_t>(colors, color_words) || !layout_matches<byte>(mapping, mapping_bytes) || !layout_matches<uint32_t>(mapping, mapping_dwords))
    {
        ffnx_error("FF7 PSX Config menu: native layout sites do not match executable version %u.\n", version);
        return;
    }

    const uint32_t rects = get_absolute_value(page - 0x41, 6);
    const uint32_t mapping_rects = get_absolute_value(mapping, 0x2E0 + mapping_shift);
    const uint32_t bindings = get_absolute_value(mapping, 0x438 + mapping_shift);
    if (std::memcmp(reinterpret_cast<const void *>(rects), pc_rects, sizeof(pc_rects)) != 0 || std::memcmp(reinterpret_cast<const void *>(mapping_rects), pc_rects, sizeof(pc_rects)) != 0)
    {
        ffnx_error("FF7 PSX Config menu: native window tables do not match executable version %u.\n", version);
        return;
    }
    for (uint32_t column = 0; column < 2; ++column)
        for (uint32_t row = 0; row < 14; ++row)
            if (get_absolute_value(bindings + (column * 14 + row) * 12, 0) != 200 + column * 200)
            {
                ffnx_error("FF7 PSX Config menu: native binding columns do not match executable version %u.\n", version);
                return;
            }

    const uint32_t text = call_target(low_page + 0x44D);
    const uint32_t cursor = call_target(low_page + 0x473);
    const uint32_t width = call_target(equipment + 0xD03);
    const uint32_t color_fill = call_target(colors + 0x8CA);
    if (!text || !cursor || !width || !color_fill || !label_stride || label_stride > 127 || *reinterpret_cast<const uint16_t *>(body + 0x20F) != 0xD26B || call_target(colors + 0x8A6) != reinterpret_cast<uint32_t>(set_window_rect) || call_target(colors + 0x8F9) != reinterpret_cast<uint32_t>(set_window_rect) || call_target(body + 0x22E) != text || call_target(body + 0x269) != text || call_target(body + body_site(0x41A)) != text || call_target(body + body_site(0x2F4)) != text || call_target(colors + 0x500) != cursor || call_target(colors + 0x54A) != cursor || call_target(colors + 0x836) != cursor || call_target(low_page + 0x4A8) != cursor || call_target(low_page + 0x501) != cursor || call_target(low_page + 0x71D) != cursor || call_target(mapping + 0x2FF + mapping_shift) != text)
    {
        ffnx_error("FF7 PSX Config menu: native draw helpers do not match executable version %u.\n", version);
        return;
    }
    const uint32_t binding_mapping = mapping + (version == VERSION_FF7_102_FR ? 0x145 : 0x142);
    constexpr byte binding_mapping_instruction[] = {0x8B, 0x84, 0x91};
    if (call_target(mapping + 0x4A1 + mapping_shift) != text || std::memcmp(reinterpret_cast<const void *>(binding_mapping), binding_mapping_instruction, sizeof(binding_mapping_instruction)) != 0)
    {
        ffnx_error("FF7 PSX Config menu: native binding renderer does not match executable version %u.\n", version);
        return;
    }
    for (const uint32_t offset : mapping_titles)
        if (offset && (call_target(mapping + offset) != text || *reinterpret_cast<const byte *>(mapping + offset - 3) != 7 || *reinterpret_cast<const byte *>(mapping + offset - 1) != 13))
        {
            ffnx_error("FF7 PSX Config menu: native binding headings do not match executable version %u.\n", version);
            return;
        }
    if (japanese)
        for (const uint32_t offset : rgb_character_calls)
            if (call_target(colors + offset) != reinterpret_cast<uint32_t>(ff7_externals.menu_sub_6FAC38))
            {
                ffnx_error("FF7 PSX Config menu: native RGB glyph calls do not match executable version %u.\n", version);
                return;
            }
    draw_menu_text = reinterpret_cast<decltype(draw_menu_text)>(text);
    draw_menu_cursor = reinterpret_cast<decltype(draw_menu_cursor)>(cursor);
    measure_menu_text = reinterpret_cast<decltype(measure_menu_text)>(width);
    draw_config_color_fill = reinterpret_cast<decltype(draw_config_color_fill)>(color_fill);
    config_atb_label_stride = label_stride;
    ff7_externals.config_input_mapping = reinterpret_cast<uint32_t *>(get_absolute_value(binding_mapping, 3));
    config_atb_text = reinterpret_cast<byte *>(get_absolute_value(body, 0x214) + 22 * label_stride);
    patch_layout_bytes(low_page, page_bytes);
    patch_layout_dwords(low_page, page_dwords);
    for (const auto &operand : page_words)
        patch_code_word(low_page + operand.offset, static_cast<uint16_t>(operand.psx));
    patch_layout_bytes(body, body_bytes);
    patch_layout_dwords(body, body_dwords);
    patch_layout_bytes(colors, color_bytes);
    patch_layout_dwords(colors, color_dwords);
    patch_layout_bytes(mapping, mapping_bytes);
    patch_layout_dwords(mapping, mapping_dwords);
    for (const auto &operand : body_words)
        patch_code_word(body + operand.offset, static_cast<uint16_t>(operand.psx));
    for (const auto &operand : color_words)
        patch_code_word(colors + operand.offset, static_cast<uint16_t>(operand.psx));
    memcpy_code(rects, psx_rects, sizeof(psx_rects));
    memcpy_code(mapping_rects, psx_rects, sizeof(psx_rects));
    for (uint32_t column = 0; column < 2; ++column)
        for (uint32_t row = 0; row < 14; ++row)
            patch_code_uint(bindings + (column * 14 + row) * 12, 278 + column * 200);
    replace_call_function(body + 0x22E, draw_config_atb_option);
    replace_call_function(body + 0x269, draw_config_atb_wait);
    replace_call_function(body + body_site(0x41A), draw_config_fast_label);
    replace_call_function(body + body_site(0x2F4), draw_config_magic_order_label);
    replace_call_function(mapping + 0x2FF + mapping_shift, draw_config_binding_heading);
    replace_call_function(mapping + 0x4A1 + mapping_shift, universal_buttons_draw_config_binding);
    for (const uint32_t offset : mapping_titles)
        if (offset)
        {
            patch_code_byte(mapping + offset - 3, 11);
            patch_code_byte(mapping + offset - 1, 16);
        }
    for (const uint32_t offset : {0x473u, 0x4A8u})
        replace_call_function(low_page + offset, draw_config_setting_cursor);
    replace_call_function(low_page + 0x501, hide_config_sound_parent_cursor);
    replace_call_function(low_page + 0x71D, draw_config_sound_cursor);
    replace_call_function(colors + 0x500, draw_config_palette_cursor);
    replace_call_function(colors + 0x54A, draw_config_palette_cursor);
    replace_call_function(colors + 0x836, draw_config_rgb_cursor);
    replace_call_function(colors + 0x8CA, draw_config_color_preview);
    if (japanese)
        for (const uint32_t offset : rgb_character_calls)
            replace_call_function(colors + offset, draw_aligned_small_character);
    config_layout_enabled = true;
    widen_system_page<8>(page);
}

void install_party_layout(uint32_t identity)
{
    const uint32_t page = ff7_externals.menu_subs_call_table[9];
    const uint32_t low_page = page - ((version == VERSION_FF7_102_FR || version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP) ? 10 : 0);
    const uint32_t equipment = call_target(low_page + 0xD05);
    const uint32_t gauges = call_target(low_page + 0xD11);
    const uint32_t preview = call_target(low_page + 0xBF4);
    const uint32_t table_load = page - 0x168;
    constexpr short pc_rects[][4] = {{0, 0, 320, 26}, {0, 26, 153, 214}, {153, 26, 167, 60}, {153, 82, 167, 158}};
    constexpr short psx_rects[][4] = {{0, 5, 364, 24}, {0, 29, 174, 195}, {174, 29, 190, 56}, {174, 81, 190, 143}};
    constexpr short pc_heading[] = {246, 0, 74, 26};
    constexpr short psx_heading[] = {278, 5, 86, 24};
    constexpr LayoutOperand page_bytes[] = {
        {0x9AA, 7, 11}, {0x9F1, 7, 11}, {0x9F3, 13, 16}, {0xA1D, 7, 11}, {0xA1F, 13, 16}, {0xA37, 7, 11}, {0xA39, 13, 16}, {0xA51, 7, 11}, {0xA53, 13, 16}, {0xA7A, 7, 11}, {0xA7C, 13, 16}, {0xAC9, 69, 64}, {0xACD, 31, 29}, {0xAFB, 50, 46}, {0xAFF, 28, 25}, {0xB13, 39, 48}, {0xB17, 7, 9}, {0xB5A, 69, 64}, {0xB5E, 35, 32}, {0xB86, 50, 46}, {0xB8A, 31, 28}, {0xB9D, 39, 48}, {0xBA1, 10, 12}, {0xBE4, 9, 8}, {0xBF2, 66, 82}, {0xC12, 40, 48}, {0xC1F, 5, 4}, {0xC2C, 19, 24}, {0xC76, 9, 8}, {0xC84, 66, 82}, {0xCA4, 40, 48}, {0xCB1, 5, 4}, {0xCBF, 19, 24}, {0xCEB, 69, 64}, {0xCEF, 35, 32}, {0xD8E, 34, 40}, {0xD9D, 50, 46}, {0xDA1, 7, 6}, {0xDB2, 39, 48}, {0xDB6, 23, 28}, {0xE22, 69, 64}, {0xE26, 13, 12}, {0xE29, 67, 84}, {0xE48, 40, 48}, {0xE58, 69, 64}, {0xE5C, 9, 8}, {0xE5F, 16, 20},
    };
    const LayoutOperand page_dwords[] = {{0x9AC, version == VERSION_FF7_102_DE ? 254u : 262u, 294}, {0xCFC, 155, 139}, {0xD01, 160, 180}};
    const LayoutOperand equipment_bytes[] = {
        {0x46, 47, 56}, {0x7E, 34, 32}, {0x85, 47, 56}, {0xD7, 69, 64}, {0xDE, 47, 56}, {0xFD, 14, 16}, {0x118, 34, 32}, {0x11F, 14, 16}, {0x13A, 69, 64}, {0x141, 14, ff7_japanese_edition ? 0u : 16u}, {0x17C, 17, 16}, {0x183, 39, 40}, {0x1BF, 52, 48}, {0x1C6, 39, 40},
    };
    const bool shifted_labels = version == VERSION_FF7_102_FR || version == VERSION_FF7_102_SP;
    const uint32_t label_right = version == VERSION_FF7_102_DE ? 207 : 184;
    const LayoutOperand gauge_bytes[] = {
        {0x46, 23, 24}, {0x70, 23, 23}, {0x9A, 9, 10}, {0xC4, 36, 35}, {0xF1, 9, 10}, {0x123, 36, 35}, {0x151, 6, 8}, {shifted_labels ? 0x19Cu : 0x199u, 33, 35},
    };
    const LayoutOperand gauge_dwords[] = {
        {0xA, 87, 84}, {0x49, 213, 273}, {0x73, 211, 272}, {0x9D, 292, 346}, {0xC7, 292, 346}, {0xF8, 207, 250}, {0x129, 207, 250}, {0x158, label_right, 243}, {shifted_labels ? 0x1A3u : 0x1A0u, label_right, 243},
    };
    constexpr LayoutOperand preview_bytes[] = {
        {0xB, 15, 18}, {0x15, 33, 31}, {0x84, 15, 18}, {0x8E, 44, 41}, {0x23B, 14, 11}, {0x25C, 2, 2}, {0x274, 14, 13}, {0x27B, 15, 18}, {0x295, 26, 22}, {0x2DA, 25, 23}, {0x2E1, 15, 18}, {0x317, 25, 23}, {0x31E, 44, 50}, {0x338, 37, 32}, {0x37D, 36, 33}, {0x384, 15, 18}, {0x3B9, 36, 33}, {0x3C0, 44, 50}, {0x3E4, 36, 33}, {0x3EB, 40, 46}, {0x40F, 25, 23}, {0x416, 40, 46},
    };
    constexpr LayoutOperand preview_words[] = {{0x1E, 53, 60}, {0x97, 53, 60}};
    constexpr uint32_t preview_number_calls[] = {0x27D, 0x2E3, 0x320, 0x386, 0x3C2};
    if (page != ff7_externals.phs_menu_sub || !equipment || !gauges || !preview || call_target(ff7_externals.menu_sub_701EE4 + 0xE3) != page || *reinterpret_cast<const uint16_t *>(table_load) != 0x05C7 || call_target(low_page + 0xE2A) != identity || !layout_matches<byte>(low_page, page_bytes) || !layout_matches<uint32_t>(low_page, page_dwords) || !layout_matches<byte>(equipment, equipment_bytes) || !layout_matches<byte>(gauges, gauge_bytes) || !layout_matches<uint32_t>(gauges, gauge_dwords) || (shifted_labels && (*reinterpret_cast<const byte *>(gauges + 0x177) != 25 || *reinterpret_cast<const byte *>(gauges + 0x1C2) != 25)))
    {
        ffnx_error("FF7 PSX PHS menu: native layout sites do not match executable version %u.\n", version);
        return;
    }
    for (uint32_t offset : {0xFFu, 0x121u, 0x143u})
        if (call_target(equipment + offset) != reinterpret_cast<uint32_t>(draw_menu_text))
        {
            ffnx_error("FF7 PSX PHS menu: native preview text does not match executable version %u.\n", version);
            return;
        }
    if (preview)
    {
        bool compatible = preview && call_target(low_page + 0xC86) == preview && layout_matches<byte>(preview, preview_bytes) && layout_matches<uint16_t>(preview, preview_words);
        for (uint32_t offset : preview_number_calls)
            compatible &= preview && call_target(preview + offset) == reinterpret_cast<uint32_t>(draw_number);
        if (!compatible)
        {
            ffnx_error("FF7 PSX PHS menu: native preview stats do not match executable version %u.\n", version);
            return;
        }
    }

    const uint32_t rects = get_absolute_value(table_load, 6);
    const uint32_t heading = get_absolute_value(low_page, 0x9BE);
    if (get_absolute_value(table_load, 2) != get_absolute_value(low_page, 0xE15) || std::memcmp(reinterpret_cast<const void *>(rects), pc_rects, sizeof(pc_rects)) != 0 || std::memcmp(reinterpret_cast<const void *>(heading), pc_heading, sizeof(pc_heading)) != 0)
    {
        ffnx_error("FF7 PSX PHS menu: native window tables do not match executable version %u.\n", version);
        return;
    }

    patch_layout_bytes(low_page, page_bytes);
    patch_layout_dwords(low_page, page_dwords);
    patch_layout_bytes(equipment, equipment_bytes);
    patch_layout_bytes(gauges, gauge_bytes);
    patch_layout_dwords(gauges, gauge_dwords);
    if (preview)
    {
        patch_layout_bytes(preview, preview_bytes);
        for (const auto &operand : preview_words)
            patch_code_word(preview + operand.offset, static_cast<uint16_t>(operand.psx));
        for (uint32_t offset : preview_number_calls)
            replace_call_function(preview + offset, draw_menu_number);
    }
    if (shifted_labels)
    {
        patch_code_byte(gauges + 0x177, 0);
        patch_code_byte(gauges + 0x1C2, 0);
    }
    memcpy_code(rects, psx_rects, sizeof(psx_rects));
    memcpy_code(heading, psx_heading, sizeof(psx_heading));
    widen_system_page<9>(page);
    replace_call_function(ff7_externals.menu_sub_701EE4 + 0xE3, draw_system_page<9>);
    for (uint32_t offset : {0xFFu, 0x121u, 0x143u})
        replace_call_function(equipment + offset, draw_party_equipment_label);
    party_layout_enabled = true;
}

void install_limit_layout(uint32_t portrait)
{
    const uint32_t page = ff7_externals.menu_subs_call_table[7];
    const auto site = [](uint32_t offset) {
        uint32_t localized = offset;
        if (version == VERSION_FF7_102_SP)
            for (const uint32_t start : {0x628u, 0x645u, 0x676u, 0x69Eu, 0x6CCu, 0x6EBu, 0x71Cu})
                if (offset >= start)
                    localized -= 3;
        return localized;
    };
    const uint32_t header = call_target(page + site(0x933));
    const short pc_rects[][4] = {
        {0, 0, 320, 60},
        {0, 60, 320, 26},
        {0, 81, 320, 159},
        {version == VERSION_FF7_102_FR   ? short(72)
         : version == VERSION_FF7_102_SP ? short(71)
                                         : short(81),
         31,
         version == VERSION_FF7_102_FR   ? short(165)
         : version == VERSION_FF7_102_SP ? short(178)
                                         : short(158),
         89},
    };
    constexpr short psx_rects[][4] = {{0, 5, 364, 56}, {0, 61, 364, 24}, {0, 81, 364, 143}, {88, 37, 189, 83}};
    const bool japanese = ff7_japanese_edition;
    const uint32_t command_pitch = version == VERSION_FF7_102_FR ? 60 : version == VERSION_FF7_102_DE ? 57 : 40;
    LayoutOperand page_bytes[] = {
        {0x629, 42, 44}, {0x631, command_pitch, 48}, {0x65A, 41, 32}, {0x656, 69, 64}, {0x688, 7, 6}, {0x68B, 21, 24}, {0x69F, 42, 44}, {0x6A8, command_pitch, 48}, {0x6CD, 42, 44}, {0x6D6, command_pitch, 48}, {0x6FD, 69, 64}, {0x701, 42, 32}, {0x72F, 7, 6}, {0x732, 21, 24}, {0x74D, 42, 44}, {0x756, command_pitch, 48}, {0x77A, 69, 64}, {0x77E, 5, 4}, {0x786, 17, 16}, {0x78A, 48, 45}, {0x79A, 14, 16}, {0x7FD, 7, 6}, {0x800, 21, 24}, {0x826, 61, 56}, {0x833, 44, 50}, {0x852, 7, 6}, {0x860, 7, japanese ? 18u : 8u}, {0x87E, 24, 22}, {0x88C, 7, japanese ? 14u : 8u}, {0x8AB, 41, 38}, {0x8B8, 7, 8}, {0x8D7, 58, 54}, {0x8E5, 67, 76}, {0x903, 71, 66}, {0x911, 67, 76}, {0x9C0, 69, 64}, {0x9C4, 15, 14}, {0x9D1, 28, 32}, {0xA95, 69, 64}, {0xA99, 7, 14}, {0xA9F, 17, 16}, {0xAA3, 22, 12}, {0xAB0, 38, 45},
    };
    LayoutOperand page_dwords[] = {
        {0x633, 147, 176}, {0x664, 146, 166}, {0x6AB, 147, 176}, {0x6D9, 147, 176}, {0x70A, 146, 166}, {0x759, 147, 176}, {0x794, 146, 166}, {0x9CB, 146, 166}, {0xAAA, 146, 166},
    };
    const LayoutOperand header_bytes[] = {
        {0x12, 10, 14}, {0x14, 55, 62}, {0x2A, 5, 9}, {0x2C, 9, 10}, {0x42, 10, 14}, {0x117, 58, 61}, {0x126, 22, 26}, {0x14B, 22, 25}, {0x186, 12, 16}, {0x1A1, 41, japanese ? 41u : 43u}, {0x1BC, 41, japanese ? 41u : 43u},
    };
    const LayoutOperand header_dwords[] = {
        {0x44, 164, 186}, {0x128, 171, 203}, {0x14D, 169, 202}, {0x188, version == VERSION_FF7_102_DE ? 221u : version == VERSION_FF7_102_SP ? 217u : 210u, 250}, {0x1A3, 169, 202}, {0x1BE, version == VERSION_FF7_102_FR ? 229u : version == VERSION_FF7_102_DE ? 225u : 209u, 250},
    };
    for (auto &operand : page_bytes)
        operand.offset = site(operand.offset);
    for (auto &operand : page_dwords)
        operand.offset = site(operand.offset);
    if (!header || *reinterpret_cast<const uint16_t *>(page - 0xC) != 0x05C7 || call_target(header + 0x2D) != portrait || call_target(header + 0x15) != call_target(ff7_externals.timer_menu_sub + 0xEFB) || !layout_matches<byte>(page, page_bytes) || !layout_matches<uint32_t>(page, page_dwords) || !layout_matches<byte>(header, header_bytes) || !layout_matches<uint32_t>(header, header_dwords))
    {
        ffnx_error("FF7 PSX Limit menu: native layout sites do not match executable version %u.\n", version);
        return;
    }

    const uint32_t rects = get_absolute_value(page - 0xC, 6);
    if (std::memcmp(reinterpret_cast<const void *>(rects), pc_rects, sizeof(pc_rects)) != 0)
    {
        ffnx_error("FF7 PSX Limit menu: native window table does not match executable version %u.\n", version);
        return;
    }

    patch_layout_bytes(page, page_bytes);
    patch_layout_dwords(page, page_dwords);
    patch_layout_bytes(header, header_bytes);
    patch_layout_dwords(header, header_dwords);
    memcpy_code(rects, psx_rects, sizeof(psx_rects));
    widen_system_page<7>(page);
}

void install_battle_results_layout(uint32_t portrait)
{
    const uint32_t dispatch = ff7_externals.menu_sub_6CDA83;
    const uint32_t results = ff7_externals.menu_battle_end_sub_6C9543;
    const uint32_t submit_results = call_target(dispatch + 0x20);
    const uint32_t experience = call_target(results + 0xD4);
    const uint32_t items = call_target(results + 0xE0);
    const bool japanese = ff7_japanese_edition;
    const LayoutOperand experience_bytes[] = {
        {0x37, 35, 32}, {0x250, 35, 32}, {0x27C, 26, 24}, {0x2A8, 26, 24}, {0x310, 60, 56}, {0x313, 60, 56}, {0x939, 60, 56}, {0x13D, 10, 8}, {0x166, 9, 8}, {0x192, 10, 8}, {0x1BA, 9, 8}, {0x16D, 87, 95}, {0x1C1, 87, 95}, {0x1E6, 13, 12}, {0x1ED, 14, 16}, {0x212, 7, 6}, {0x219, 29, 32}, {0x23E, 7, 6}, {0x245, 60, 48}, {0x774, 37, japanese ? 35u : 34u}, {0x777, 89, japanese ? 117u : 107u}, {0x79E, 37, japanese ? 36u : 34u}, {0x7CF, 12, 11}, {0x7D2, 72, 88}, {0x7FD, 26, 25}, {0x828, 26, 24}, {0x856, 14, 12}, {0x884, 40, 36}, {0x8B2, 13, 12}, {0x8E0, 39, 36}, {0x910, 39, 36}, {0x913, 120, 120}, {0x92C, 5, 4}, {0x92F, 18, 22},
    };
    constexpr LayoutOperand experience_dwords[] = {
        {0x41, 35, 32}, {0x6C, 35, 32}, {0x8B, 35, 32}, {0x53, 147, 184}, {0x60, 147, 184}, {0x79, 141, 176}, {0x252, 320, 364}, {0x93B, 320, 364}, {0x27E, 176, 184}, {0x2AA, 179, 188}, {0x144, 141, 158}, {0x198, 141, 158}, {0x74A, 189, 226}, {0x7A1, 154, 184}, {0x800, 224, 281}, {0x82B, 224, 280}, {0x859, 285, 338}, {0x887, 285, 338}, {0x8B5, 225, 267}, {0x8E3, 225, 267},
    };
    constexpr LayoutOperand items_bytes[] = {
        {0x6FB, 35, 32}, {0x72A, 35, 32}, {0x752, 35, 32}, {0x723, 26, 24}, {0x74B, 26, 24}, {0x789, 60, 56}, {0x7B4, 60, 56}, {0x7E4, 60, 56}, {0x341, 43, 40}, {0x35F, 43, 40}, {0x384, 43, 40}, {0x3A3, 43, 40}, {0x3A5, 98, 111}, {0x40E, 34, 32}, {0x49B, 34, 32}, {0x49E, 89, 85}, {0x4DF, 34, 32}, {0x4E2, 89, 85}, {0x50D, 42, 38}, {0x50F, 27, 32}, {0x52F, 42, 38}, {0x561, 13, 12}, {0x563, 14, 16}, {0x583, 67, 62}, {0x585, 25, 24}, {0x5A5, 67, 62}, {0x5CF, 25, 24}, {0x651, 34, 32}, {0x654, 89, 83}, {0x69D, 34, 32}, {0x6A0, 89, 83}, {0x6CD, 13, 12}, {0x6CF, 14, 16}, {0x6EF, 67, 62}, {0x6F1, 20, 24},
    };
    constexpr LayoutOperand items_dwords[] = {
        {0x6FD, 320, 364}, {0x7DF, 320, 364}, {0x725, 176, 184}, {0x784, 176, 184}, {0x74D, 179, 188}, {0x7AF, 179, 188}, {0x754, 141, 176}, {0x7B6, 141, 176}, {0x77F, 180, 168}, {0x7AA, 180, 168}, {0x7DA, 180, 168}, {0x343, 296, 336}, {0x361, 235, 266}, {0x386, 141, 160}, {0x4A1, 153, 156}, {0x4E5, 300, 332}, {0x531, 189, 200}, {0x5A7, 183, 192}, {0x5CA, 217, 202}, {0x6A3, 209, 224},
    };
    constexpr LayoutOperand item_cursor_x[] = {{0x3F9, 17, 20}};
    constexpr uint32_t point_number_calls[] = {0x16F, 0x1C3, 0x8B9, 0x8E7};
    constexpr uint32_t gil_number_calls[] = {0x365, 0x3A6};
    bool numbers_compatible = experience && items && call_target(experience + 0x914) == reinterpret_cast<uint32_t>(draw_number);
    if (numbers_compatible)
    {
        for (const uint32_t offset : point_number_calls)
            numbers_compatible &= call_target(experience + offset) == reinterpret_cast<uint32_t>(draw_number);
        for (const uint32_t offset : gil_number_calls)
            numbers_compatible &= call_target(items + offset) == reinterpret_cast<uint32_t>(draw_number);
    }
    if (!experience || !items || !numbers_compatible || (submit_results != results && submit_results != reinterpret_cast<uint32_t>(ff7_menu_battle_end_sub_6C9543)) || call_target(results + 0xDB) != experience || call_target(results + 0xF1) != items || *reinterpret_cast<const uint16_t *>(dispatch + 6) != 0xBF0F || call_target(experience + 0x930) != portrait || !layout_matches<byte>(experience, experience_bytes) || !layout_matches<uint32_t>(experience, experience_dwords) || !layout_matches<byte>(items, items_bytes) || !layout_matches<uint32_t>(items, items_dwords) || !layout_matches<uint16_t>(items, item_cursor_x))
    {
        ffnx_error("FF7 PSX battle results: native layout sites do not match executable version %u.\n", version);
        return;
    }

    const uint32_t cursor_y = get_absolute_value(items, 0x3CE);
    constexpr LayoutOperand cursor_rows[] = {{0, 67, 62}, {1, 89, 83}, {2, 217, 202}};
    if (*reinterpret_cast<const uint32_t *>(items + 0x3CA) != 0x15B60F66)
    {
        ffnx_error("FF7 PSX battle results: native item cursor instruction does not match executable version %u.\n", version);
        return;
    }
    if (get_absolute_value(items, 0x3FF) != cursor_y + 1 || get_absolute_value(items, 0x3EB) != cursor_y + 2 || !layout_matches<byte>(cursor_y, cursor_rows))
    {
        ffnx_error("FF7 PSX battle results: native item cursor rows do not match executable version %u.\n", version);
        return;
    }

    if (!japanese)
    {
        const uint32_t level_up = call_target(experience + 0x3B2);
        const bool localized = version == VERSION_FF7_102_FR || version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP;
        const uint32_t text_offset = localized ? 0x10 : 0;
        const uint32_t window_call = level_up + (localized ? 0x4A : 0x35);
        if (!level_up || !measure_menu_text || *reinterpret_cast<const byte *>(level_up + text_offset + 0xA) != 0x68 || *reinterpret_cast<const uint16_t *>(level_up + text_offset + 0x19) != 0xC183 || *reinterpret_cast<const byte *>(level_up + text_offset + 0x1B) != 7 || call_target(level_up + text_offset + 0x1D) != reinterpret_cast<uint32_t>(draw_menu_text) || call_target(window_call) != reinterpret_cast<uint32_t>(set_window_rect))
        {
            ffnx_error("FF7 PSX battle results: native LEVEL UP window does not match executable version %u.\n", version);
            return;
        }
        results_level_up_text = reinterpret_cast<byte *>(get_absolute_value(level_up + text_offset, 0xB));
        replace_call_function(window_call, results_level_up_window);
    }

    for (const auto &operand : experience_bytes)
        patch_code_byte(experience + operand.offset, static_cast<byte>(operand.psx));
    for (const auto &operand : experience_dwords)
        patch_code_uint(experience + operand.offset, operand.psx);
    for (const uint32_t offset : point_number_calls)
        replace_call_function(experience + offset, draw_menu_number);
    replace_call_function(experience + 0x914, draw_results_level);
    for (const uint32_t offset : gil_number_calls)
        replace_call_function(items + offset, draw_menu_number);
    for (const auto &operand : items_bytes)
        patch_code_byte(items + operand.offset, static_cast<byte>(operand.psx));
    for (const auto &operand : items_dwords)
        patch_code_uint(items + operand.offset, operand.psx);
    for (const auto &operand : item_cursor_x)
        patch_code_word(items + operand.offset, static_cast<uint16_t>(operand.psx));
    for (const auto &operand : cursor_rows)
        patch_code_byte(cursor_y + operand.offset, static_cast<byte>(operand.psx));

    results_dispatch_mode = reinterpret_cast<const short *>(get_absolute_value(dispatch, 9));
    draw_results = reinterpret_cast<void (*)()>(submit_results);
    replace_call_function(dispatch + 0x20, draw_battle_results);
}

void install_status_command_layout(uint32_t status, uint32_t text)
{
    const uint32_t commands = call_target(status + 0x103);
    const uint32_t width_load = status - 0x313;
    const uint32_t rect_load = status - 0x309;
    constexpr LayoutOperand command_bytes[] = {
        {0xCC, 13, 12},
        {0xD3, 6, 5},
        {0xDA, 37, 44},
        {0xE6, 5, 6},
    };
    if (!commands || *reinterpret_cast<const uint16_t *>(width_load) != 0x05C7 || *reinterpret_cast<const uint16_t *>(rect_load) != 0x05C7 || get_absolute_value(width_load, 2) != get_absolute_value(commands, 0x108) || get_absolute_value(rect_load, 2) != get_absolute_value(commands, 0xFB) || call_target(commands + 0xE8) != text || call_target(commands + 0x11E) != reinterpret_cast<uint32_t>(set_window_rect) || !layout_matches<byte>(commands, command_bytes))
    {
        ffnx_error("FF7 PSX Status commands: native layout sites do not match executable version %u.\n", version);
        return;
    }

    const uint32_t widths = get_absolute_value(width_load, 6);
    const uint32_t rect = get_absolute_value(rect_load, 6);
    constexpr short pc_widths[] = {50, 87, 127, 160};
    constexpr short psx_widths[] = {60, 104, 152, 192};
    constexpr short pc_rect[] = {0, 0, 0, 60};
    constexpr short psx_rect[] = {0, 0, 0, 56};
    if (std::memcmp(reinterpret_cast<const void *>(widths), pc_widths, sizeof(pc_widths)) || std::memcmp(reinterpret_cast<const void *>(rect), pc_rect, sizeof(pc_rect)))
    {
        ffnx_error("FF7 PSX Status commands: native window tables do not match executable version %u.\n", version);
        return;
    }

    patch_layout_bytes(commands, command_bytes);
    memcpy_code(widths, psx_widths, sizeof(psx_widths));
    memcpy_code(rect, psx_rect, sizeof(psx_rect));
}

void install_status_affinity_layout(uint32_t status, uint32_t text)
{
    if (!use_psx_japanese_font())
    {
        if (ff7_japanese_edition || ff7_multibyte_font)
            return;

        const uint32_t affinity = call_target(status + 0x13B);
        const bool french = version == VERSION_FF7_102_FR;
        const bool german = version == VERSION_FF7_102_DE;
        const bool spanish = version == VERSION_FF7_102_SP;
        const uint32_t element_inset = french ? 68 : german ? 74 : spanish ? 63 : 45;
        const uint32_t effect_inset = german ? 68 : french ? 42 : spanish ? 41 : 35;
        const uint32_t pc_element_inset = french ? 58 : german ? 64 : spanish ? 56 : 38;
        const uint32_t pc_effect_inset = german ? 49 : 29;
        const LayoutOperand affinity_bytes[] = {
            {0x34, 17, 16},
            {0x3B, 14, 16},
            {0x72, 37, 34},
            {0x91, 74, 68},
            {0xB0, 111, 102},
            {0xDF, pc_element_inset, element_inset},
            {0x1CB, pc_element_inset, element_inset},
            {0x1F1, 36, 34},
            {0x1FC, 15, 14},
            {0x22C, 9, 10},
            {0x244, 14, 16},
            {0x262, 15, 14},
            {0x269, 12, 14},
            {0x288, 9, 10},
            {0x2A3, 77, 72},
            {0x2AA, 9, 10},
            {0x2D5, pc_effect_inset, effect_inset},
            // Longer translations need the empty label column on continuation rows.
            {0x388, pc_effect_inset, german || spanish ? 16u : effect_inset},
            {0x3AE, 77, 72},
            {0x3B9, 15, 14},
            {french || spanish ? 0x3ECu : 0x3E9u, 5, 6},
        };
        const LayoutOperand affinity_dwords[] = {{0x1B7, 292, 351}, {0x374, german ? 304u : 292u, 351}};
        if (!affinity || !layout_matches<byte>(affinity, affinity_bytes) || !layout_matches<uint32_t>(affinity, affinity_dwords))
        {
            ffnx_error("FF7 PSX Status affinities: native Western layout does not match executable version %u.\n", version);
            return;
        }
        patch_layout_bytes(affinity, affinity_bytes);
        patch_layout_dwords(affinity, affinity_dwords);
        return;
    }

    const uint32_t affinity = call_target(status + 0x13B);
    if (!affinity)
    {
        ffnx_error("FF7 PSX Status affinities: native layout call does not match executable version %u.\n", version);
        return;
    }

    const uint32_t party = get_absolute_value(affinity, 0x129);
    const uint32_t masks = get_absolute_value(affinity, 0x138);
    const uint32_t elements = get_absolute_value(affinity, 0x1A0);
    const uint32_t effects = get_absolute_value(affinity, 0x35D);
    const LayoutOperand data_operands[] = {
        {0x146, party, 0}, {0x163, party, 0}, {0x17F, party, 0}, {0x326, party, 0}, {0x33F, party, 0}, {0x12F, 1088, 0}, {0x14C, 1088, 0}, {0x169, 1088, 0}, {0x185, 1088, 0}, {0x32C, 1088, 0}, {0x345, 1088, 0}, {0x155, masks + 2, 0}, {0x172, masks + 4, 0}, {0x18E, masks + 6, 0}, {0x332, masks + 8, 0}, {0x34B, masks + 12, 0}, {0x1E7, elements, 0}, {0x213, elements, 0}, {0x3A4, effects, 0}, {0x3D0, effects, 0},
    };
    bool compatible = party && masks && elements && effects && layout_matches<uint32_t>(affinity, data_operands);
    for (const uint32_t offset : {0x3Du, 0x59u, 0x78u, 0x97u, 0xB6u, 0x204u, 0x26Bu, 0x28Au, 0x2ACu, 0x3C1u})
        compatible &= call_target(affinity + offset) == text;
    constexpr uint32_t label_operands[] = {0x2B, 0x4D, 0x69, 0x88, 0xA7, 0x259, 0x29A};
    for (const uint32_t offset : label_operands)
        compatible &= *reinterpret_cast<const byte *>(affinity + offset - 1) == 0x68 && get_absolute_value(affinity, offset) != 0;
    if (!compatible)
    {
        ffnx_error("FF7 PSX Status affinities: native data sites do not match executable version %u.\n", version);
        return;
    }

    status_affinities = reinterpret_cast<const byte *>(masks);
    status_party_index = reinterpret_cast<const int *>(party);
    status_element_names = reinterpret_cast<byte *>(elements);
    status_effect_names = reinterpret_cast<byte *>(effects);
    for (size_t index = 0; index < std::size(label_operands); ++index)
        status_affinity_labels[index] = reinterpret_cast<byte *>(get_absolute_value(affinity, label_operands[index]));
    replace_call_function(status + 0x13B, draw_status_affinities);
}

void install_status_layout(uint32_t main_page, uint32_t portrait)
{
    const uint32_t status = ff7_externals.status_menu_sub;
    const uint32_t identity = call_target(status + 0xDB);
    const uint32_t equipment = call_target(status + 0x115);
    const uint32_t attributes = call_target(status + 0x121);
    const uint32_t gauges = call_target(status + 0x12D);
    const uint32_t text = call_target(equipment + 0x58);
    const uint32_t backdrop_call = status + 0x15A;
    const uint32_t window = call_target(main_page + 0x116B);
    const uint32_t limit_level_call = gauges + ((version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP) ? 0x269 : 0x275);
    const bool japanese = ff7_japanese_edition;
    const bool japanese_font = use_psx_japanese_font();
    const LayoutOperand page_bytes[] = {
        {0x11E, 60, 61},
        {0x120, 30, 36},
        {0x138, 77, japanese ? 73u : 77u},
        {0x13A, 32, 38},
    };
    const LayoutOperand page_dwords[] = {
        {0xFF, 149, 178},
        {0x10C, 157, japanese ? 139u : 141u},
        {0x111, 142, 170},
    };
    constexpr LayoutOperand identity_bytes[] = {
        {0xF, 9, 14},
        {0x11, 52, 62},
        {0x27, 5, 9},
        {0x29, 7, 10},
    };
    const LayoutOperand equipment_bytes[] = {
        {0x56, 47, 56}, {0x95, 47, 56}, {0xEC, 47, 56}, {0x10B, 13, 16}, {0x12D, 13, 16}, {0x14F, 13, japanese ? 0u : 16u},
    };
    constexpr uint32_t attribute_value_columns[] = {
        0x85, 0xB9, 0xEC, 0x120, 0x154, 0x187, 0x2EA, 0x30D, 0x330, 0x353, 0x376, 0x399, 0x3BC,
    };
    const LayoutOperand attribute_bytes[] = {{0x196, 88, 77}};
    const LayoutOperand gauge_bytes[] = {
        {0xCC, 45, 51}, {0xF1, 45, 50}, {0x116, 7, 11}, {0x140, 21, 27}, {0x165, 21, 26}, {0x18A, 9, 13}, {0x1AF, 34, 38}, {0x1D7, 8, 13}, {0x1FF, 33, 38}, {0x224, 31, japanese ? 38u : 36u}, {0x23C, 45, japanese ? 50u : 48u},
    };
    constexpr LayoutOperand gauge_dwords[] = {
        {0xCE, 204, 253}, {0xF3, 202, 252}, {0x142, 164, 206}, {0x167, 164, 205}, {0x18C, 229, 266}, {0x1B1, 261, 306}, {0x1D9, 169, 196}, {0x201, 200, 236},
    };

    const auto bytes_match = [](uint32_t base, const auto &operands) {
        for (const auto &operand : operands)
            if (*reinterpret_cast<const byte *>(base + operand.offset) != operand.pc)
                return false;
        return true;
    };
    const auto dwords_match = [](uint32_t base, const auto &operands) {
        for (const auto &operand : operands)
            if (get_absolute_value(base, operand.offset) != operand.pc)
                return false;
        return true;
    };
    bool text_compatible = true;
    for (const uint32_t offset : {0x119u, 0x227u, 0x23Fu})
        text_compatible &= call_target(gauges + offset) == text;
    for (const uint32_t offset : {0x1DDu, 0x205u})
        text_compatible &= call_target(gauges + offset) == reinterpret_cast<uint32_t>(draw_number);
    for (const uint32_t offset : {0x54u, 0x1D8u})
        text_compatible &= call_target(attributes + offset) == text;
    if (japanese_font)
    {
        for (const uint32_t offset : {0x10Du, 0x12Fu, 0x151u})
            text_compatible &= call_target(equipment + offset) == text;
    }
    if (ff7_externals.menu_subs_call_table[status_page_index] != status || !identity || !equipment || !attributes || !gauges || !text || !window || !text_compatible || call_target(identity + 0x2A) != portrait || call_target(status + 0x147) != gauges || call_target(backdrop_call) != window || call_target(limit_level_call) != reinterpret_cast<uint32_t>(draw_number) || !bytes_match(status, page_bytes) || !dwords_match(status, page_dwords) || !bytes_match(identity, identity_bytes) || !bytes_match(equipment, equipment_bytes) || !bytes_match(attributes, attribute_bytes) || !bytes_match(gauges, gauge_bytes) || !dwords_match(gauges, gauge_dwords))
    {
        ffnx_error("FF7 PSX Status menu: native layout sites do not match executable version %u.\n", version);
        return;
    }

    for (const uint32_t offset : attribute_value_columns)
        if (*reinterpret_cast<const byte *>(attributes + offset) != 71)
        {
            ffnx_error("FF7 PSX Status menu: native attribute column does not match executable version %u.\n", version);
            return;
        }

    for (const auto &operand : page_bytes)
        patch_code_byte(status + operand.offset, static_cast<byte>(operand.psx));
    for (const auto &operand : page_dwords)
        patch_code_uint(status + operand.offset, operand.psx);
    for (const auto &operand : identity_bytes)
        patch_code_byte(identity + operand.offset, static_cast<byte>(operand.psx));
    for (const auto &operand : equipment_bytes)
        patch_code_byte(equipment + operand.offset, static_cast<byte>(operand.psx));
    for (const uint32_t offset : attribute_value_columns)
        patch_code_byte(attributes + offset, 74);
    patch_layout_bytes(attributes, attribute_bytes);
    for (const auto &operand : gauge_bytes)
        patch_code_byte(gauges + operand.offset, static_cast<byte>(operand.psx));
    for (const auto &operand : gauge_dwords)
        patch_code_uint(gauges + operand.offset, operand.psx);

    draw_status = reinterpret_cast<decltype(draw_status)>(status);
    draw_menu_text = reinterpret_cast<decltype(draw_menu_text)>(text);
    draw_menu_window = reinterpret_cast<decltype(draw_menu_window)>(window);
    replace_call_function(backdrop_call, draw_status_backdrop);
    replace_call_function(limit_level_call, draw_status_limit_level);
    replace_call_function(gauges + 0x119, draw_status_experience_label);
    replace_call_function(gauges + 0x227, draw_status_gauge_label);
    replace_call_function(gauges + 0x23F, draw_status_gauge_label);
    for (const uint32_t offset : {0x1DDu, 0x205u})
        replace_call_function(gauges + offset, draw_menu_number);
    for (const uint32_t offset : {0x54u, 0x1D8u})
        replace_call_function(attributes + offset, draw_status_attribute_label);
    if (japanese_font)
    {
        for (const uint32_t offset : {0x10Du, 0x12Fu, 0x151u})
            replace_call_function(equipment + offset, psx_japanese_draw_equipment_label);
    }
    patch_code_uint(reinterpret_cast<uint32_t>(&ff7_externals.menu_subs_call_table[status_page_index]), reinterpret_cast<uint32_t>(draw_status_page));
    install_status_command_layout(status, text);
    install_status_affinity_layout(status, text);
}

int (*save_clock_number)(int, int, uint32_t, byte, byte, int);
int (*save_progress)(int, int, int, int, uint32_t, int);
int (*save_selector_text_width)(byte *);
const byte *save_selector_labels;
size_t save_selector_label_stride;
int save_selector_columns;
int save_selector_pitch;
short *save_selector_rects[2];
uint32_t save_selector_pitch_operands[2];

void prepare_save_selector()
{
    static bool ready = false;
    if (ready || !save_selector_labels)
        return;

    int label_width = 0;
    for (size_t index = 0; index < 10; ++index)
    {
        byte label[20];
        const byte *text = save_selector_labels + index * save_selector_label_stride;
        const auto *end = static_cast<const byte *>(std::memchr(text, 0xFF, save_selector_label_stride));
        if (!end)
        {
            ffnx_error("FF7 PSX save menu: unterminated file label %zu.\n", index);
            return;
        }
        while (end != text && end[-1] == 0)
            --end;
        const size_t length = end - text;
        std::copy_n(text, length, label);
        label[length] = 0xFF;
        label_width = std::max(label_width, save_selector_text_width(label));
    }

    const int pitch = label_width + 9;
    const int width = 20 + (save_selector_columns - 1) * pitch + label_width;
    if (width > display_width || pitch > 127)
    {
        ffnx_error("FF7 PSX save menu: file labels need a %d-pixel selector, exceeding the native layout.\n", width);
        return;
    }
    save_selector_pitch = pitch;
    for (size_t index = 0; index < std::size(save_selector_rects); ++index)
    {
        patch_code_word(reinterpret_cast<uint32_t>(save_selector_rects[index]), (display_width - width) / 2);
        patch_code_word(reinterpret_cast<uint32_t>(save_selector_rects[index] + 2), width);
        patch_code_byte(save_selector_pitch_operands[index], static_cast<byte>(pitch));
    }
    ready = true;
}

int measure_save_selector_column(byte *)
{
    return save_selector_pitch - 9;
}

int draw_save_selector_cursor(int x, int y, float depth)
{
    return draw_menu_cursor(x - 3, y, depth);
}

int draw_title_page()
{
    prepare_save_selector();
    auto *game = reinterpret_cast<ff7_game_obj *>(common_externals.get_game_object());
    if (!menu_active && !title_active)
    {
        save_menu_viewports(game);
        title_active = true;
        newRenderer.setFramebufferRegion(draw_width, display_width);
    }
    set_menu_viewport(main_viewport);
    set_game_viewport(main_viewport, game);
    return draw_title();
}

int draw_save_clock_number(int x, int y, uint32_t value, byte slots, byte color, int depth)
{
    const int spacing = *ff7_externals.dword_DC12DC;
    *ff7_externals.dword_DC12DC = 0;
    const int result = save_clock_number(x, y, value, slots, color, depth);
    *ff7_externals.dword_DC12DC = spacing;
    return result;
}

int draw_save_heading(int x, int y, byte *text, byte color, float depth)
{
    return draw_menu_text(x == 260 ? 294 : x == 184 ? 206 : x == 5 ? 10 : x, 11, text, color, depth);
}

int draw_save_file_number(int x, int y, byte *text, byte color, float depth)
{
    return draw_menu_text(x + 22, 11, text, color, depth);
}

int draw_save_prompt(int x, int y, byte *text, byte color, float depth)
{
    return draw_menu_text(x + 22, 115, text, color, depth);
}

int clip_save_list(int x, int y, int width, int height)
{
    return set_menu_clip(0, 29, display_width, 195);
}

short *save_window_rect(short *rect, short x, short y, short width, short height)
{
    if (y == 0 && height == 26)
    {
        y = 5;
        height = 24;
        if (x == 0 && width == 320)
            width = display_width;
        else if (x == 179 && width == 67)
        {
            x = 200;
            width = 78;
        }
        else if (x == 246 && width == 74)
        {
            x = 278;
            width = 86;
        }
    }
    else if (y == 120 && height == 26)
    {
        y = 109;
        height = 24;
        if (x == 94 && width == 117)
        {
            x = 112;
            width = 140;
        }
        else
        {
            x += 21;
            width += 8;
        }
    }
    return set_window_rect(rect, x, y, width, height);
}

int draw_save_progress(int x, int y, int width, int height, uint32_t color, int depth)
{
    return save_progress(122, 117, width / 7 * 8, 8, color, depth);
}

void install_save_layout()
{
    const uint32_t save = ff7_externals.menu_sub_6FEDB0;
    const uint32_t title = ff7_externals.menu_sub_7212FB;
    const bool localized = version == VERSION_FF7_102_FR || version == VERSION_FF7_102_DE;
    const bool spanish = version == VERSION_FF7_102_SP;
    const bool japanese = use_psx_japanese_font();
    const uint32_t spanish_shift = spanish ? 0x68 : 0;
    const uint32_t title_shift = localized ? 0x23 : 0;
    const auto save_site = [&](uint32_t offset) {
        if (localized)
            return offset + (offset < 0x800 ? 0x12 : offset < 0xB6E ? 0x22 : 0x21);
        return offset + (spanish ? (offset < 0x840 ? 0x34 : 0x68) : 0);
    };
    const uint32_t title_dispatch = call_target(ff7_externals.menu_sub_6CDA83 + 0x54);
    const uint32_t save_dispatch = call_target(ff7_externals.menu_sub_6CDA83 + 0xF4);
    const uint32_t title_entry = title_dispatch ? call_target(title_dispatch + 4) : 0;
    const uint32_t save_entry = save_dispatch ? call_target(save_dispatch + 3) : 0;
    if (!title_entry || !save_entry || call_target(title_entry + 0x8B) != title || call_target(save_entry + 0x7F) != save)
    {
        ffnx_error("FF7 PSX save menu: native entry points do not match executable version %u.\n", version);
        return;
    }
    const uint32_t save_init = call_target(save_entry + 0x22);
    const uint32_t title_init = call_target(title_entry + 0x25);
    const uint32_t card = call_target(save + 0x9EC + (localized ? 0x23 : spanish_shift));
    const uint32_t save_selector_call = save + save_site(0x833);
    const uint32_t title_selector_call = title + 0x6E6 + (localized ? 0x22 : 0);
    const uint32_t save_selector_cursor_call = save + save_site(0x756);
    const uint32_t title_selector_cursor_call = title + 0x612 + (localized ? 0x12 : 0);
    const uint32_t confirm_call = save + save_site(0x8F2);
    const uint32_t label_call = save + save_site(0xC4C);
    const uint32_t save_column_width_call = save + save_site(0x7FE);
    const uint32_t title_column_width_call = title + 0x6B1 + (localized ? 0x12 : 0);
    const uint32_t save_pitch_operand = save + save_site(0x750);
    const uint32_t title_pitch_operand = title + 0x60C + (localized ? 0x12 : 0);
    const uint32_t column_width = call_target(save_column_width_call);
    const LayoutOperand save_bytes[] = {
        {localized ? 0x974u : 0x952u + spanish_shift, 69, 64}, {localized ? 0x977u : 0x955u + spanish_shift, 60, 56}, {localized ? 0x97Au : 0x958u + spanish_shift, 4, 8}, {localized ? 0x98Eu : 0x96Du + spanish_shift, 69, 64}, {localized ? 0x991u : 0x970u + spanish_shift, 60, 56}, {localized ? 0x994u : 0x973u + spanish_shift, 4, 8}, {localized ? 0xA02u : 0x9DEu + spanish_shift, 69, 64}, {localized ? 0xA0Bu : 0x9E8u + spanish_shift, 26, 29}, {localized ? 0xA2Fu : 0xA0Cu + spanish_shift, 69, 64}, {localized ? 0xA38u : 0xA16u + spanish_shift, version == VERSION_FF7_102_FR ? 87u : version == VERSION_FF7_102_DE ? 53u : 47u, 55}, {localized ? 0xA3Bu : 0xA19u + spanish_shift, 42, 50}, {localized ? 0xA5Fu : 0xA3Du + spanish_shift, 69, 64}, {localized ? 0xA69u : 0xA47u + spanish_shift, 26, 29},
    };
    LayoutOperand confirmation_bytes[] = {
        {0x851, 13, 12}, {0x855, 23, 21}, {0x860, 18, 22}, {0x87F, 7, 6}, {0x88A, 9, 10}, {0x8A9, 21, 19}, {0x8B4, 40, 48}, {0x8D3, 33, 31}, {0x8DE, 40, 48},
    };
    for (auto &operand : confirmation_bytes)
        operand.offset = save_site(operand.offset);
    constexpr short confirmation_rect[] = {82, 86, 201, 47};
    constexpr LayoutOperand title_bytes[] = {
        {0x73E, 69, 64}, {0x741, 60, 56}, {0x744, 4, 8}, {0x7AF, 69, 64}, {0x7B9, 26, 29}, {0x7DD, 69, 64}, {0x7E7, 57, 55}, {0x7EA, 42, 50}, {0x80E, 69, 64}, {0x818, 26, 29},
    };
    const LayoutOperand card_bytes[] = {
        {0x20, 43, 40}, {0x37, 7, 6}, {0x87, 40, 48}, {0x8D, 7, 6}, {0x94, 44, 52}, {0x97, 19, 22}, {0xAF, 5, 4}, {0xCA, 30, japanese ? 26u : 28u}, {0xF8, 9, japanese ? 6u : 8u}, {0xFF, 59, 60}, {0x127, 8, 7}, {0x12E, 48, 46}, {0x156, 8, 7}, {0x15D, 65, 67}, {0x16F, 10, japanese ? 10u : 7u}, {0x17C, 23, 21}, {0x183, 17, japanese ? 10u : 31u}, {0x19E, 28, japanese ? 24u : 26u}, {0x1C0, 9, 8}, {0x1E0, 6, japanese ? 6u : 5u}, {0x1E7, 13, 6}, {0x202, 21, japanese ? 20u : 19u}, {0x209, 13, 6},
    };
    constexpr LayoutOperand card_dwords[] = {
        {0x17, 172, 188}, {0xA6, 238, 278}, {0xDA, 180, 194}, {0x1A1, 176, 189}, {0x1C3, 172, 184},
    };
    constexpr short pc_card_rects[][4] = {{246, 5, 74, 39}, {170, 43, 150, 26}, {0, 0, 320, 69}};
    constexpr short psx_card_rects[][4] = {{278, 4, 86, 36}, {184, 40, 180, 24}, {0, 0, 364, 64}};
    const short pc_selector_rects[][4] = {
        {localized ? short(86) : short(48), localized ? short(82) : short(103), localized ? short(148) : short(225), localized ? short(76) : short(34)},
        {localized ? short(86) : short(48), localized ? short(82) : short(103), localized ? short(148) : short(225), localized ? short(77) : short(35)},
        {spanish ? short(68) : short(76), 95, spanish ? short(184) : short(168), 51},
        {246, 0, 74, 26},
    };
    bool compatible = save_init && title_init && card && *reinterpret_cast<const byte *>(title + 0x67) == 0xA1;
    compatible &= column_width && call_target(title_column_width_call) == column_width;
    compatible &= *reinterpret_cast<const uint16_t *>(save_pitch_operand - 2) == 0xD26B && *reinterpret_cast<const byte *>(save_pitch_operand) == (localized ? 65 : 43);
    compatible &= *reinterpret_cast<const uint16_t *>(title_pitch_operand - 2) == 0xD26B && *reinterpret_cast<const byte *>(title_pitch_operand) == (localized ? 65 : 43);
    compatible &= get_absolute_value(save, save_site(0x7C7)) == get_absolute_value(title, 0x67A + (localized ? 0x12 : 0));
    compatible &= call_target(title + 0x7BD + title_shift) == card;
    compatible &= layout_matches<byte>(save, save_bytes) && layout_matches<byte>(save, confirmation_bytes) && layout_matches<byte>(title + title_shift, title_bytes);
    compatible &= card && layout_matches<byte>(card, card_bytes) && layout_matches<uint32_t>(card, card_dwords);
    for (uint32_t offset : {0x76Eu, 0x88Cu, 0x8B6u, 0x8E0u, 0xA91u, 0xAA9u, 0xAE3u, 0xB3Eu, 0xBD1u, 0xC3Au})
        compatible &= call_target(save + save_site(offset)) == reinterpret_cast<uint32_t>(draw_menu_text);
    compatible &= call_target(save + save_site(0x862)) == reinterpret_cast<uint32_t>(draw_menu_cursor);
    compatible &= call_target(save_selector_cursor_call) == reinterpret_cast<uint32_t>(draw_menu_cursor);
    compatible &= call_target(title_selector_cursor_call) == reinterpret_cast<uint32_t>(draw_menu_cursor);
    for (uint32_t offset : {0x862u, 0x87Au, 0x8B4u, 0x90Fu, 0x9AEu, 0xA9Eu})
        compatible &= call_target(title + offset + title_shift) == reinterpret_cast<uint32_t>(draw_menu_text);
    compatible &= call_target(title + 0x627 + (localized ? 0x12 : 0)) == reinterpret_cast<uint32_t>(draw_menu_text);
    for (uint32_t offset : {0xAFAu, 0xB82u, 0xBFBu, 0xC63u})
        compatible &= call_target(save + save_site(offset)) == reinterpret_cast<uint32_t>(set_window_rect);
    for (uint32_t offset : {0x8CBu, 0x953u, 0x9D8u, 0xAB5u, 0xADDu})
        compatible &= call_target(title + offset + title_shift) == reinterpret_cast<uint32_t>(set_window_rect);
    compatible &= call_target(save + save_site(0x92D)) == reinterpret_cast<uint32_t>(set_menu_clip) && call_target(title + 0x72C + title_shift) == reinterpret_cast<uint32_t>(set_menu_clip);
    compatible &= card && call_target(card + 0xDF) == reinterpret_cast<uint32_t>(draw_number) && call_target(card + 0x185) == reinterpret_cast<uint32_t>(draw_number);
    compatible &= card && call_target(card + 0x130) && call_target(card + 0x130) == call_target(card + 0x15F);
    compatible &= call_target(save + save_site(0xB6E)) && call_target(save + save_site(0xB6E)) == call_target(title + 0x93F + title_shift);
    if (!compatible || *reinterpret_cast<const uint16_t *>(save_init + 0x5D) != 0x05C7 || *reinterpret_cast<const uint16_t *>(title_init + 0x62) != 0x05C7)
    {
        ffnx_error("FF7 PSX save menu: native layout sites do not match executable version %u.\n", version);
        return;
    }

    const uint32_t card_tables[] = {get_absolute_value(save_init, 0x63), get_absolute_value(title_init, 0x68)};
    const uint32_t selector_calls[] = {save_selector_call, title_selector_call, confirm_call, label_call};
    for (uint32_t table : card_tables)
        compatible &= std::memcmp(reinterpret_cast<const void *>(table), pc_card_rects, sizeof(pc_card_rects)) == 0;
    for (size_t index = 0; index < std::size(selector_calls); ++index)
    {
        const uint32_t call = selector_calls[index];
        compatible &= call_target(call) == reinterpret_cast<uint32_t>(draw_menu_window) && *reinterpret_cast<const byte *>(call - 5) == 0x68;
        if (compatible)
            compatible &= std::memcmp(reinterpret_cast<const void *>(get_absolute_value(call - 4, 0)), pc_selector_rects[index], sizeof(pc_selector_rects[index])) == 0;
    }
    if (!compatible)
    {
        ffnx_error("FF7 PSX save menu: native window tables do not match executable version %u.\n", version);
        return;
    }

    if (!ff7_japanese_edition && !ff7_multibyte_font)
    {
        save_selector_text_width = reinterpret_cast<decltype(save_selector_text_width)>(column_width);
        save_selector_labels = reinterpret_cast<const byte *>(get_absolute_value(save, save_site(0x7C7)));
        save_selector_label_stride = localized ? 20 : 12;
        save_selector_columns = localized ? 2 : 5;
        save_selector_pitch = localized ? 65 : 43;
        for (size_t index = 0; index < std::size(save_selector_rects); ++index)
            save_selector_rects[index] = reinterpret_cast<short *>(get_absolute_value(selector_calls[index] - 4, 0));
        save_selector_pitch_operands[0] = save_pitch_operand;
        save_selector_pitch_operands[1] = title_pitch_operand;
        replace_call_function(save_column_width_call, measure_save_selector_column);
        replace_call_function(title_column_width_call, measure_save_selector_column);
    }

    patch_layout_bytes(save, save_bytes);
    patch_layout_bytes(save, confirmation_bytes);
    patch_layout_bytes(title + title_shift, title_bytes);
    patch_layout_bytes(card, card_bytes);
    patch_layout_dwords(card, card_dwords);
    replace_call_function(save_selector_cursor_call, draw_save_selector_cursor);
    replace_call_function(title_selector_cursor_call, draw_save_selector_cursor);
    for (uint32_t table : card_tables)
        memcpy_code(table, psx_card_rects, sizeof(psx_card_rects));
    for (size_t index = 0; index < 2; ++index)
    {
        const uint32_t rect = get_absolute_value(selector_calls[index] - 4, 0);
        patch_code_word(rect, pc_selector_rects[index][0] + 22);
        patch_code_word(rect + 2, pc_selector_rects[index][1] - 8);
        if (japanese && index < 2)
            patch_code_word(rect + 4, pc_selector_rects[index][2] + 8);
    }
    memcpy_code(get_absolute_value(confirm_call - 4, 0), confirmation_rect, sizeof(confirmation_rect));
    constexpr short label_rect[] = {278, 5, 86, 24};
    memcpy_code(get_absolute_value(label_call - 4, 0), label_rect, sizeof(label_rect));
    for (uint32_t offset : {0x76Eu, 0xA91u, 0xAA9u, 0xB3Eu, 0xC3Au})
        replace_call_function(save + save_site(offset), draw_save_heading);
    for (uint32_t offset : {0x862u, 0x87Au, 0x90Fu, 0xA9Eu})
        replace_call_function(title + offset + title_shift, draw_save_heading);
    replace_call_function(title + 0x627 + (localized ? 0x12 : 0), draw_save_heading);
    replace_call_function(save + save_site(0xAE3), draw_save_file_number);
    replace_call_function(title + 0x8B4 + title_shift, draw_save_file_number);
    replace_call_function(save + save_site(0xBD1), draw_save_prompt);
    replace_call_function(title + 0x9AE + title_shift, draw_save_prompt);
    for (uint32_t offset : {0xAFAu, 0xB82u, 0xBFBu, 0xC63u})
        replace_call_function(save + save_site(offset), save_window_rect);
    for (uint32_t offset : {0x8CBu, 0x953u, 0x9D8u, 0xAB5u, 0xADDu})
        replace_call_function(title + offset + title_shift, save_window_rect);
    replace_call_function(save + save_site(0x92D), clip_save_list);
    replace_call_function(title + 0x72C + title_shift, clip_save_list);
    save_clock_number = reinterpret_cast<decltype(save_clock_number)>(call_target(card + 0x130));
    install_number_spacing(reinterpret_cast<uint32_t>(save_clock_number), true);
    replace_call_function(card + 0x130, draw_save_clock_number);
    replace_call_function(card + 0x15F, draw_save_clock_number);
    replace_call_function(card + 0xDF, draw_menu_number);
    replace_call_function(card + 0x185, draw_menu_number);
    save_progress = reinterpret_cast<decltype(save_progress)>(call_target(save + save_site(0xB6E)));
    replace_call_function(save + save_site(0xB6E), draw_save_progress);
    replace_call_function(title + 0x93F + title_shift, draw_save_progress);
    draw_title = reinterpret_cast<decltype(draw_title)>(title);
    replace_call_function(title_entry + 0x8B, draw_title_page);
    replace_call_function(save_entry + 0x7F, draw_system_page<10>);
    widen_system_page<10>(save);
}

void install_title_layout()
{
    const uint32_t title = ff7_externals.menu_sub_7212FB + ((version == VERSION_FF7_102_FR || version == VERSION_FF7_102_DE) ? 0x23 : 0);
    const uint32_t buster = call_target(title + 0xA7D);
    const LayoutOperand title_bytes[] = {
        {0xA0A, 13, 12}, {0xA0E, 0xF9, 6}, {0xA19, 26, 26}, {0xA37, 0xEA, 0xC2}, {0xA38, 7, 6}, {0xA6B, 6, 18},
    };
    bool compatible = buster && *reinterpret_cast<const uint16_t *>(title + 0xA10) == 0xBF0F && *reinterpret_cast<const byte *>(title + 0xA36) == 0x83;
    compatible = compatible && *reinterpret_cast<const uint16_t *>(buster + 0x2C) == 0x45C7 && *reinterpret_cast<const byte *>(buster + 0x2E) == 0xEC && get_absolute_value(buster, 0x2F) == 0;
    const uint32_t anchor = compatible ? get_absolute_value(title, 0xA13) : 0;
    compatible = compatible && anchor && get_absolute_value(anchor, 0) == ((103u << 16) | 133u);
    for (const auto &operand : title_bytes)
        compatible &= *reinterpret_cast<const byte *>(title + operand.offset) == operand.pc;

    constexpr uint32_t buster_adds[] = {0x39, 0x48, 0xDC, 0x135, 0x197, 0x1A5};
    constexpr float old_values[] = {93, 90, 161, 150, 150, 161};
    constexpr float psx_values[] = {111, 84, 150, 170, 170, 150};
    uint32_t constants[std::size(buster_adds)]{};
    if (compatible)
        for (size_t i = 0; i < std::size(buster_adds); ++i)
        {
            const uint32_t instruction = buster + buster_adds[i];
            if (*reinterpret_cast<const uint16_t *>(instruction) != 0x05D8)
            {
                compatible = false;
                break;
            }
            constants[i] = get_absolute_value(instruction, 2);
            compatible &= constants[i] && *reinterpret_cast<const float *>(constants[i]) == old_values[i];
        }
    if (!compatible)
    {
        ffnx_error("FF7 PSX title menu: native layout sites do not match executable version %u.\n", version);
        return;
    }

    patch_code_uint(anchor, (93u << 16) | 158u);
    // PSX ordering puts the sword behind the text, including wider Western glyphs.
    patch_code_float(buster + 0x2F, 0.5f);
    for (const auto &operand : title_bytes)
        patch_code_byte(title + operand.offset, static_cast<byte>(operand.psx));
    for (size_t i = 0; i < std::size(constants); ++i)
        patch_code_float(constants[i], psx_values[i]);
}

// SHOPMENU.MNU (JP 0x6CB0 / US 0x705C). Keep the native seven-state
// transaction/input machine; only its low-resolution drawing branch is adapted.
short shop_rects[][4] = {
    {0, 5, 250, 24}, {0, 29, 364, 24}, {0, 49, 248, 92}, {0, 141, 364, 83}, {0, 0, 0, 0}, {0, 53, 364, 24}, {244, 49, 120, 92}, {146, 11, 96, 24}, {0, 29, 364, 192}, {143, 180, 118, 39}, {140, 37, 109, 24}, {0, 29, 364, 44}, {0, 73, 364, 24}, {0, 93, 222, 128}, {218, 93, 146, 128}, {246, 5, 118, 24},
};
int (*shop_native_loop)(int);
int (*shop_native_text)(int, int, byte *, byte, float);
int (*shop_native_number)(int, int, uint32_t, char, char, int);
int (*shop_native_glyph)(int, int, uint32_t, byte, float);
int (*shop_native_decimal)(int, int, uint32_t, byte, byte, float);
int (*shop_native_cursor)(int, int, float);
uint32_t shop_text_calls[16]{};
bool shop_layout_enabled = false;

bool shop_handles_small_text(uint32_t call)
{
    for (uint32_t site : shop_text_calls)
        if (site && site == call)
            return true;
    return false;
}

int shop_draw_loop(int frame)
{
    return draw_wide_page(shop_native_loop, frame);
}

template <int X> int shop_number_offset(int x, int y, uint32_t value, char slots, char color, int depth)
{
    return shop_native_number(x + X, y, value, slots, color, depth);
}

template <int X> int shop_text_offset(int x, int y, byte *text, byte color, float depth)
{
    return use_psx_japanese_font() ? psx_japanese_draw_small_text(x + X, y, text, color, depth) : shop_native_text(x + X, y, text, color, depth);
}

int shop_glyph_offset(int x, int y, uint32_t glyph, byte color, float depth)
{
    return shop_native_glyph(x + (ff7_japanese_edition ? 19 : 23), y, glyph, color, depth);
}

template <int X, int JapaneseX> int shop_bonus_number(int, int, uint32_t value, byte slots, byte color, float depth)
{
    if (ff7_japanese_edition)
    {
        int number_depth;
        memcpy(&number_depth, &depth, sizeof(number_depth));
        return shop_native_number(JapaneseX, 154, value, 3, 6, number_depth);
    }
    return shop_native_decimal(X, 154, value, slots, color, depth);
}

template <int X> int shop_bonus_glyph(int, int, uint32_t glyph, byte color, float depth)
{
    // JP includes the percent/up suffix in the label, rather than drawing a
    // separate plus and percent around the number (JP overlay 0x714..0x7EC).
    if (ff7_japanese_edition)
        return 0;
    return shop_native_glyph(X, 154, glyph, color, depth);
}

template <bool HasUpSuffix> int shop_bonus_label(int, int, byte *text, byte color, float depth)
{
    byte label[64];
    size_t length = 0;
    while (length < 55 && text[length] != 0xFF)
    {
        label[length] = text[length];
        ++length;
    }
    if (HasUpSuffix && length >= 2)
        length -= 2;
    // Original Japanese small-font "% UP" template; leave three digit cells.
    for (byte glyph : {byte(0x3F), byte(0x3F), byte(0x3F), byte(0xD3), byte(0xC8), byte(0xC3), byte(0xFF)})
        label[length++] = glyph;
    return use_psx_japanese_font() ? psx_japanese_draw_small_text(18, 150, label, color, depth) : shop_native_text(18, 152, label, color, depth);
}

// Western localized executables draw these commands vertically, one call per
// label. The PSX uses horizontal 30/40-pixel pitches (48 for JP Item/Materia),
// not a viewport transform.
template <int Rect, int Pitch, int Inset> int shop_localized_label(int, int y, byte *text, byte color, float depth)
{
    const int column = (y - shop_rects[Rect][1] - 7) / 17;
    return shop_native_text(shop_rects[Rect][0] + Inset + Pitch * column, shop_rects[Rect][1] + 6, text, color, depth);
}

template <int Rect, int Pitch> int shop_localized_cursor(int, int y, float depth)
{
    const int column = (y - shop_rects[Rect][1] - 9) / 17;
    return shop_native_cursor(shop_rects[Rect][0] + Pitch * column - 19 + (Rect == 10 ? 6 : 0), shop_rects[Rect][1] + 8, depth);
}

// US/JP keep all commands in a single string. Split only these short native
// labels so their original PC spacing does not dictate the PSX cursor pitch.
template <int Count, int Pitch> int shop_command_text(int x, int y, byte *text, byte color, float depth)
{
    byte words[Count][64]{};
    const byte space = ff7_japanese_edition ? 0x3F : 0;
    size_t position = 0;
    for (int word = 0; word < Count; ++word)
    {
        while (position < 63 && text[position] == space)
            ++position;
        size_t length = 0;
        while (position < 63 && text[position] != space && text[position] != 0xFF)
            words[word][length++] = text[position++];
        words[word][length] = 0xFF;
    }
    int result = 0;
    for (int word = 0; word < Count; ++word)
        result = shop_native_text(x + Pitch * word, y, words[word], color, depth);
    return result;
}

struct ShopOperand
{
    uint32_t offset, pc, psx;
    byte width;
};

// All offsets refer to the US/JP low branch. FR/DE/SP add 0xF8 before
// state 3; their differently compiled command loops are handled separately.
uint32_t shop_detail_offset(uint32_t offset)
{
    const bool localized = version == VERSION_FF7_102_FR || version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP;
    if (!localized)
        return offset;
    uint32_t shift = 0;
    // Localized bonus labels are measured before drawing their numbers/signs.
    for (uint32_t boundary : {0x440u, 0x4B9u, 0x533u, 0x5AAu, 0x623u, 0x698u})
        if (offset >= boundary)
            shift += 0x13;
    for (uint32_t boundary : {0x456u, 0x471u, 0x48Cu, 0x4D0u, 0x4EBu, 0x506u, 0x54Au, 0x565u, 0x580u, 0x5C0u, 0x5DBu, 0x5F6u, 0x63Au, 0x655u, 0x670u})
        if (offset >= boundary)
            shift += 5;
    if (version != VERSION_FF7_102_DE)
        for (uint32_t boundary : {0x6B4u, 0x6CFu, 0x6EAu})
            if (offset >= boundary)
                shift += 5;
    return offset + shift;
}

uint32_t shop_site(uint32_t base, uint32_t offset, int scope = 0)
{
    const bool localized = version == VERSION_FF7_102_FR || version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP;
    return base + (scope == 2 ? shop_detail_offset(offset) : offset + (localized && scope == 1 ? 0xF8 : 0));
}

template <size_t N> bool shop_matches(uint32_t base, const ShopOperand (&operands)[N], int scope = 0)
{
    for (const auto &operand : operands)
    {
        const uint32_t at = shop_site(base, operand.offset, scope);
        const uint32_t value = operand.width == 1 ? *reinterpret_cast<const byte *>(at) : operand.width == 2 ? *reinterpret_cast<const uint16_t *>(at) : *reinterpret_cast<const uint32_t *>(at);
        if (value != operand.pc)
            return false;
    }
    return true;
}

template <size_t N> void shop_patch(uint32_t base, const ShopOperand (&operands)[N], int scope = 0)
{
    for (const auto &operand : operands)
    {
        const uint32_t at = shop_site(base, operand.offset, scope);
        if (operand.width == 1)
            patch_code_byte(at, static_cast<byte>(operand.psx));
        else if (operand.width == 2)
            patch_code_word(at, static_cast<uint16_t>(operand.psx));
        else
            patch_code_uint(at, operand.psx);
    }
}

void install_shop_layout()
{
    if (shop_layout_enabled)
        return;
    const uint32_t entry = ff7_externals.menu_sub_71FF95;
    const uint32_t loop = call_target(entry + 0x84);
    const uint32_t setup = call_target(entry + 0x2E);
    if (!loop || !setup || loop != ff7_externals.menu_shop_loop)
    {
        ffnx_error("Could not adapt modified FF7 PSX shop entry\n");
        return;
    }
    const bool localized = version == VERSION_FF7_102_FR || version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP;
    const uint32_t heading = call_target(loop + (localized ? 0x1818 : 0x179C));
    const uint32_t detail = call_target(shop_site(loop, 0x1AAC, true));
    const uint32_t comparison = call_target(shop_site(loop, 0x2737, true));
    const uint32_t sockets = call_target(shop_site(loop, 0x20DB, true));
    if (!heading || !detail || !comparison || !sockets)
    {
        ffnx_error("Could not adapt modified FF7 PSX shop draw helpers\n");
        return;
    }
    const uint32_t attributes = call_target(detail + shop_detail_offset(0x73E));
    const uint32_t text = call_target(shop_site(loop, 0x1A10, true));
    const uint32_t number = call_target(shop_site(loop, 0x1C7A, true));
    const uint32_t cursor = call_target(shop_site(loop, 0x19EF, true));
    const uint32_t glyph = call_target(shop_site(loop, 0x2DCF, true));
    const uint32_t table_load = setup + 0xA3;
    const short pc_rects[][4] = {
        {0, 0, 205, 26}, {0, 26, 320, 26}, {0, 47, 227, 104}, {0, 151, 320, 89}, {0, 0, 0, 0}, {0, 52, 320, 26}, {220, 47, 100, 104}, {118, short(localized ? 24 : 26), short(localized ? 64 : 80), short(localized ? 60 : 26)}, {0, 25, 320, 215}, {119, 198, 109, 42}, {short(localized ? 163 : 113), short(localized ? 47 : 53), short(localized ? 80 : 91), short(localized ? 43 : 26)}, {0, 26, 320, 47}, {0, 73, 320, 26}, {0, 94, 194, 146}, {190, 94, 130, 146},
    };
    // PSX states 0/6: Buy/Sell/Exit and Item/Materia.
    const ShopOperand command_operands[] = {
        {0x17CB, 9, 8, 1}, {0x17DF, 33, ff7_japanese_edition ? 48u : 40u, 1}, {0x17E3, 245, 243, 1}, {0x1804, 7, 6, 1}, {0x1812, 10, 12, 1}, {0x184A, 9, 8, 1}, {0x185E, 25, 30, 1}, {0x1862, 240, 237, 1}, {0x1883, 7, 6, 1}, {0x1891, 9, 8, 1}, {0x18E2, 7, 11, 1}, {0x18E4, 10, 12, 1}, {0x190D, 7, 11, 1}, {0x190F, 10, 12, 1}, {0x1926, 9, 8, 1}, {0x1939, 25, 30, 1}, {0x193D, 240, 237, 1}, {0x195F, 7, 6, 1}, {0x196D, 9, 8, 1},
    };
    // PSX state 3: materia-sale list, price/AP/master information and scroll bar.
    // State 4 falls through to state 1 after the quantity/socket popup.
    const ShopOperand loop_operands[] = {
        {0x19E5, 13, 12, 1},
        {0x19E8, 107, 100, 1},
        {0x19EB,
         version == VERSION_FF7_102_FR || version == VERSION_FF7_102_DE ? 174u
         : version == VERSION_FF7_102_SP                                ? 179u
                                                                        : 182u,
         208, 4},
        {0x1A0D, 7, 11, 1},
        {0x1A0F, 10, 12, 1},
        {0x1A67, 7, 6, 1},
        {0x1A6A, 14, 16, 1},
        {0x1AB5, 139, 121, 4},
        {0x1ABA, 320, 364, 4},
        {0x1ABF, 99, 97, 1},
        {0x1B35, 13, 12, 1},
        {0x1B41, 105, 98, 1},
        {0x1B44, 224, 246, 4},
        {0x1B79, 309, 352, 2},
        {0x1B82, 99, 97, 2},
        {0x1B8B, 9, 10, 2},
        {0x1B94, 139, 121, 2},
        {0x1C13, 13, 12, 1},
        {0x1C20, 105, 98, 1},
        {0x1C23, 202, 232, 4},
        {0x1C6A, 5, 4, 1},
        {0x1C78, 29, 35, 1},
        {0x1CB3, 104, 124, 1},
        {0x1CEA, 14, 13, 1},
        {0x1CED, 104, 124, 1},
        {0x1D0E, 12, 11, 1},
        {0x1D1C, 29, 35, 1},
        {0x1D3C, 12, 11, 1},
        {0x1D3F,
         version == VERSION_FF7_102_FR   ? 38u
         : version == VERSION_FF7_102_DE ? 9u
         : version == VERSION_FF7_102_SP ? 23u
                                         : 29u,
         ff7_japanese_edition ? 47u : 35u, 1},
        {0x1D5E, 12, 11, 1},
        {0x1D4D, 8, 8, 1},
        {0x1D2B, 10, 8, 1},
        {0x1D7F, 10, 9, 1},
        {0x1D8C,
         version == VERSION_FF7_102_FR ? 9u
         : localized                   ? 12u
                                       : 15u,
         18, 1},
        {0x1DAB, 10, 9, 1},
        {0x1DAE, 15, 18, 1},
        {0x1DCC, 10, 9, 1},
        {0x1DCF,
         version == VERSION_FF7_102_FR ? 111u
         : localized                   ? 86u
                                       : 94u,
         113, 1},
        {0x1DEC, 7, 6, 1},
        {0x1DFA, version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP ? 19u : 32u, 38, 1},
        {0x1E19, 3, 3, 1},
        {0x1E1C, 15, 18, 1},
        {0x1E39, 16, 15, 1},
        {0x1E3C, 15, 18, 1},
        // Buy quantity panel and its equipment slots/growth panel (PSX 0x25C0).
        {0x1ED1, 17, 16, 1},
        {0x1ED5, 7, 6, 1},
        {0x1EE1, 52, 48, 1},
        {0x1EE3, 200, 230, 4},
        {0x1F16, 0xFFFFFF38, 0xFFFFFF1A, 4},
        {0x1F40, 11, 10, 1},
        {0x1F4E, 34, 40, 1},
        {0x1F82, 25, 23, 1},
        {0x1F90, 34, 40, 1},
        {0x1FAF, 9, 8, 1},
        {0x1FBC, 5, 6, 1},
        {0x1FDB, 23, 21, 1},
        {0x1FE9, 5, 6, 1},
        {0x2066, 10, 9, 1},
        {0x206E, 14, 16, 1},
        {0x2091, 26, 29, 1},
        {0x2099, 14, 16, 1},
        {0x20D1, 10, 9, 1},
        {0x20D9, 77, 92, 1},
        {0x2114, 10, 9, 1},
        {0x211C, 77, 92, 1},
        {0x2174, 26, 29, 1},
        // Buy item/materia list, amounts owned, capacity and equipment comparison.
        {0x21F4, 7, 11, 1},
        {0x21F6, 10, 12, 1},
        {0x2219, 7, 11, 1},
        {0x221B, 10, 12, 1},
        {0x223F, 24, 22, 1},
        {0x224C, 13, 35, 1},
        {0x226E, 60, 56, 1},
        {0x227C, 13, 35, 1},
        {0x229F, 86, 80, 1},
        {0x22AD, 13, 35, 1},
        {0x22CE, 11, 10, 1},
        {0x22DC, 15, 18, 1},
        {0x22FE, 47, 44, 1},
        {0x230B, 15, 18, 1},
        {0x232D, 73, 68, 1},
        {0x233B, 15, 18, 1},
        {0x23B1, 7, 6, 1},
        {0x23B4, 14, 16, 1},
        {0x23E5, 7, 6, 1},
        {0x23E8, 14, 16, 1},
        {0x2482, 5, 4, 1},
        {0x2493, 18, 16, 1},
        {0x2497, 9, 8, 1},
        {0x2502, 37, 44, 1},
        {0x251E, 22, 26, 1},
        {0x2547, 130, 156, 4},
        {0x2578, 34, 40, 1},
        {0x25B2, 22, 26, 1},
        {0x25DF, 130, 156, 4},
        {0x2683, 242, 243, 1},
        {0x2696, 4, 3, 1},
        {0x26A5, 9, 10, 2},
        {0x26B2, 7, 6, 1},
        {0x26F1, 18, 16, 1},
        {0x26F5, 12, 11, 1},
        {0x2723, 18, 16, 1},
        {0x2727, 12, 11, 1},
        // Sell-item quantity panel: original PSX 36-pixel slide, 170x171 panel.
        {0x27AF, 160, 182, 4},
        {0x27C0, 224, 220, 1},
        {0x285E, 7, 11, 1},
        {0x2860, 10, 12, 1},
        {0x2876, 62, ff7_japanese_edition ? 60u : 58u, 1},
        {0x287C, 15, 18, 1},
        {0x2893, 75, ff7_japanese_edition ? 72u : 70u, 1},
        {0x2899, 15, 18, 1},
        {0x28B0, 88, ff7_japanese_edition ? 84u : 82u, 1},
        {0x28B6, 15, 18, 1},
        {0x28CD, 143, ff7_japanese_edition ? 135u : 133u, 4},
        {0x28D6, 55, 66, 1},
        {0x28ED, 179, ff7_japanese_edition ? 169u : 167u, 4},
        {0x28F6, 55, 66, 1},
        {0x290D, 203, ff7_japanese_edition ? 193u : 191u, 4},
        {0x2916, 55, 66, 1},
        {0x2931, 65, 60, 1},
        {0x2937, 69, 83, 1},
        {0x2966, 77, 72, 1},
        {0x296C, 69, 83, 1},
        {0x29A4, 103, 96, 1},
        {0x29AA, 69, 83, 1},
        {0x29C4, 158, 147, 4},
        {0x29CD, 69, 83, 1},
        {0x29E5, 194, 181, 4},
        {0x29EE, 69, 83, 1},
        {0x2A06, 220, 205, 4},
        {0x2A0F, 69, 83, 1},
        {0x2A1A, 192, 171, 4},
        {0x2A1F, 150, 170, 4},
        {0x2A24, 48, 50, 1},
        // Sell-item two-column inventory, selected description and scroll limits.
        {0x2A79, 18, 16, 1},
        {0x2A7C, 63, 60, 1},
        {0x2A85, 139, 166, 4},
        {0x2AAF, 7, 11, 1},
        {0x2AB1, 10, 12, 1},
        {0x2AC4, 18, 16, 1},
        {0x2AC7, 63, 60, 1},
        {0x2AD0, 139, 166, 4},
        {0x2B38, 32, 35, 1},
        {0x2B3A, 14, 16, 1},
        {0x2B6A, 309, 352, 2},
        {0x2B73, 52, 53, 2},
        {0x2B7C, 9, 10, 2},
        {0x2B85, 185, 165, 2},
        {0x2B9A, 185, 165, 4},
        {0x2B9F, 320, 364, 4},
        {0x2BA4, 52, 53, 1},
        {0x2C86, 18, 16, 1},
        {0x2C8F, 5, 4, 1},
        {0x2C93, 62, 58, 1},
        {0x2C9A, 146, 166, 4},
        {0x2CA0, 37, ff7_japanese_edition ? 48u : 44u, 1},
        {0x2D7C, 18, 16, 1},
        {0x2D85, 5, 4, 1},
        {0x2D89, 59, 56, 1},
        {0x2D90, 146, 166, 4},
        {0x2D96, 21, ff7_japanese_edition ? 30u : 26u, 1},
        {0x2DB3, 18, 16, 1},
        {0x2DBC, 5, 4, 1},
        {0x2DC0, 65, ff7_japanese_edition ? 58u : 60u, 1},
        {0x2DC7, 146, 166, 4},
        {0x2DEB, 18, 16, 1},
        {0x2DF4, 5, 4, 1},
        {0x2DF8, 64, 59, 1},
        {0x2DFF, 147, 166, 4},
    };
    // Materia details: all types, master/AP, spell/command lists, stat effects,
    // special bonuses and the animated Enemy Skill two-column list/star grid.
    const ShopOperand detail_operands[] = {
        {0x58, 122, ff7_japanese_edition ? 118u : 114u, 1},
        {0x5A, 20, ff7_japanese_edition ? 38u : 24u, 1},
        {0x78, 107, 100, 1},
        {0x7A, 20, ff7_japanese_edition ? 30u : 24u, 1},
        {0xB1, 106, ff7_japanese_edition ? 100u : 99u, 1},
        {0xB3, 7, ff7_japanese_edition ? 16u : 8u, 1},
        {0x12E, 106, 99, 1},
        {0x134, 13, 15, 1},
        {0x137, 104, 124, 1},
        {0x15C, 106, 99, 1},
        {0x162, 13, 15, 1},
        {0x165, 104, 124, 1},
        {0x188, 135, 126, 4},
        {0x1BB, 122, 114, 1},
        {0x1D5, 122, ff7_japanese_edition ? 112u : 114u, 1},
        {0x1ED, 135, ff7_japanese_edition ? 124u : 126u, 4},
        {0x1F2,
         version == VERSION_FF7_102_DE   ? 24u
         : version == VERSION_FF7_102_SP ? 29u
                                         : 54u,
         60, 1},
        {0x208, 150, ff7_japanese_edition ? 138u : 140u, 4},
        {0x20D, 94, 112, 1},
        {0x223, 122, ff7_japanese_edition ? 112u : 114u, 1},
        {0x225, 104, 124, 1},
        {0x23B, 150, ff7_japanese_edition ? 138u : 140u, 4},
        {0x240, 4, 8, 1},
        {0x256, 150, ff7_japanese_edition ? 138u : 140u, 4},
        {0x25B, 94, 112, 1},
        {0x30B, 13, 12, 1},
        {0x30D, 163, ff7_japanese_edition ? 150u : 152u, 4},
        {0x313, 20, 24, 1},
        {0x350, 163, ff7_japanese_edition ? 150u : 152u, 4},
        {0x355, 17, 20, 1},
        {0x3DC, 13, 12, 1},
        {0x3DF, 163, ff7_japanese_edition ? 150u : 152u, 4},
        {0x3E5, 20, 24, 1},
        {0x42D, 163, 152, 4},
        {0x432, 15, 18, 1},
        {0x4A6, 163, 152, 4},
        {0x4AB, 15, 18, 1},
        {0x520, 163, 152, 4},
        {0x525, 15, 18, 1},
        {0x597, 163, 152, 4},
        {0x59C, 15, 18, 1},
        {0x610, 163, 152, 4},
        {0x615, 9, 18, 1},
        {0x68A, 163, 152, 4},
        {0x68F, 15, 18, 1},
        {0x70B, 163, ff7_japanese_edition ? 150u : 152u, 4},
        {0x710, 15, 18, 1},
        {0x730, 163, ff7_japanese_edition ? 150u : 152u, 4},
        {0x735, 15, 18, 1},
        {0x763, 78, 73, 1},
        {0x765, 150, 180, 4},
        {0x76A, 153, 143, 4},
        {0x76F, 20, 24, 1},
        {0x7BE, 13, 12, 4},
        {0x7F8, 13, 12, 4},
        {0x81A, 13, 12, 1},
        {0x81D, 155, 144, 4},
        {0x826, 13, 12, 4},
        {0x838, 78, 93, 1},
        {0x83B, 24, 29, 1},
        {0x858, 20, 24, 2},
        {0x85E, 152, 142, 2},
        {0x864, 150, 180, 2},
        {0x86A, 81, 75, 2},
        {0x8D1, 15, 13, 1},
        {0x8D4, 123, 115, 1},
        {0x8E3, 13, 15, 1},
        {0x8E6, 20, 24, 1},
        {0x917, 15, 13, 1},
        {0x91A, 123, 115, 1},
        {0x929, 13, 15, 1},
        {0x92C, 20, 24, 1},
    };
    const ShopOperand attribute_operands[] = {
        {0x68, 12, 11, 1}, {0x6B, 165, ff7_japanese_edition ? 150u : 154u, 4}, {0x71, 150, 180, 4}, {0x97, 12, 11, 1}, {0x99, 165, ff7_japanese_edition ? 150u : 154u, 4}, {0x9F, 150, 180, 4}, {0xD9, 12, 11, 1}, {0xDC, 165, ff7_japanese_edition ? 152u : 154u, 4}, {0xE2, 157, 188, 4}, {0x109, 12, 11, 1}, {0x10C, 163, ff7_japanese_edition ? 150u : 152u, 4}, {0x112, 100, 120, 1}, {0x132, 12, 11, 1}, {0x135, 164, ff7_japanese_edition ? 150u : 154u, 4}, {0x13B, 169, 202, 4},
    };
    // Explicit shop portraits are 24x24, independently of the standard 48px
    // portrait scope. The native pulse rectangle must match the square too.
    const ShopOperand comparison_operands[] = {
        {0x66, 27, 25, 1}, {0x11F, 27, 25, 1}, {0x52, 96, 114, 1}, {0x55, 12, 14, 1}, {0x68, 156, 145, 4}, {0x96, 26, 24, 1}, {0x98, 20, 24, 1}, {0x10B, 96, 114, 1}, {0x10E, 12, 14, 1}, {0x121, 156, 145, 4}, {0x132, 26, 24, 1}, {0x134, 20, 24, 1}, {0x2EC, 15, 14, 1}, {0x2F3, 24, 29, 1}, {0x30E, 2, 2, 1}, {0x315, 24, 29, 1}, {0x331, 5, 4, 1}, {0x338, 40, 48, 1}, {0x353, 5, ff7_japanese_edition ? 2u : 4u, 1}, {0x35A, 58, 69, 1}, {0x378, 5, 4, 1}, {0x37F, 64, 77, 1}, {0x3C4, 17, 16, 1}, {0x3CB, 40, 48, 1}, {0x3E6, 17, ff7_japanese_edition ? 14u : 16u, 1}, {0x3ED, 58, 69, 1}, {0x40B, 17, 16, 1}, {0x412, 64, 77, 1},
    };
    constexpr ShopOperand socket_operands[] = {
        {0x5A, 14, 16, 1}, {0x87, 14, 16, 1}, {0xF8, 14, 16, 1}, {0xFF, 249, 248, 1}, {0x121, 107, 128, 2}, {0x127, 12, 11, 2},
    };
    constexpr ShopOperand heading_operands[] = {{0x24, 7, 11, 1}};
    const uint32_t heading_rect = get_absolute_value(heading, 0x28);
    const uint32_t native_table = get_absolute_value(table_load, 6);
    constexpr short pc_heading[] = {202, 0, 118, 26};
    bool compatible = attributes && text && number && glyph && cursor && *reinterpret_cast<const uint16_t *>(table_load) == 0x05C7 && *reinterpret_cast<const uint16_t *>(setup + 0x97) == 0x05C7 && native_table == get_absolute_value(setup, 0x9D) + sizeof(pc_rects) && *reinterpret_cast<const uint16_t *>(heading + 0x25) == 0xBF0F && *reinterpret_cast<const byte *>(heading + 0x27) == 0x35 && *reinterpret_cast<const byte *>(heading + 0x59) == 0x68 && heading_rect == get_absolute_value(heading, 0x5A) && heading_rect == native_table + 128 && !memcmp(reinterpret_cast<const void *>(native_table), pc_rects, sizeof(pc_rects)) && !memcmp(reinterpret_cast<const void *>(heading_rect), pc_heading, sizeof(pc_heading)) && shop_matches(loop, loop_operands, true) && shop_matches(detail, detail_operands, 2) && shop_matches(attributes, attribute_operands) && shop_matches(comparison, comparison_operands) && shop_matches(sockets, socket_operands) && shop_matches(heading, heading_operands) &&
                      *reinterpret_cast<const uint16_t *>(shop_site(loop, 0x27AA, true)) == 0xE1C1 && *reinterpret_cast<const byte *>(shop_site(loop, 0x27AC, true)) == 5;
    // Validate every replaced call before committing any operands or tables.
    const struct
    {
        uint32_t call, target, replacement;
    } hooks[] = {
        {entry + 0x84, loop, reinterpret_cast<uint32_t>(shop_draw_loop)}, {shop_site(loop, 0x1D62, true), number, reinterpret_cast<uint32_t>(shop_number_offset<23>)}, {shop_site(loop, 0x219D, true), text, reinterpret_cast<uint32_t>(shop_text_offset<24>)}, {shop_site(loop, 0x2E07, true), number, ff7_japanese_edition ? reinterpret_cast<uint32_t>(shop_number_offset<16>) : reinterpret_cast<uint32_t>(shop_number_offset<20>)}, {shop_site(loop, 0x2DCF, true), glyph, reinterpret_cast<uint32_t>(shop_glyph_offset)}, {detail + 0x18E, number, reinterpret_cast<uint32_t>(shop_number_offset<25>)}, {detail + 0x1BE, number, reinterpret_cast<uint32_t>(shop_number_offset<24>)}, {detail + 0x1D8, text, reinterpret_cast<uint32_t>(shop_text_offset<25>)},
    };
    for (const auto &hook : hooks)
        compatible &= call_target(hook.call) == hook.target;
    const uint32_t decimal = call_target(detail + shop_detail_offset(0x456));
    const struct
    {
        uint32_t offset, target, replacement;
    } bonus_hooks[] = {
        {0x456, decimal, reinterpret_cast<uint32_t>(shop_bonus_number<84, 60>)}, {0x471, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<76>)}, {0x48C, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<98>)}, {0x4D0, decimal, reinterpret_cast<uint32_t>(shop_bonus_number<84, 60>)}, {0x4EB, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<76>)}, {0x506, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<98>)}, {0x54A, decimal, reinterpret_cast<uint32_t>(shop_bonus_number<86, 52>)}, {0x565, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<78>)}, {0x580, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<100>)},
        {0x5C0, decimal, reinterpret_cast<uint32_t>(shop_bonus_number<68, 52>)}, {0x5DB, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<60>)}, {0x5F6, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<82>)}, {0x63A, decimal, reinterpret_cast<uint32_t>(shop_bonus_number<60, 36>)}, {0x655, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<52>)}, {0x670, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<74>)}, {0x6B4, decimal, reinterpret_cast<uint32_t>(shop_bonus_number<68, 44>)}, {0x6CF, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<61>)}, {0x6EA, glyph, reinterpret_cast<uint32_t>(shop_bonus_glyph<89>)},
    };
    compatible &= decimal != 0;
    for (const auto &hook : bonus_hooks)
        compatible &= call_target(detail + shop_detail_offset(hook.offset)) == hook.target;
    const struct
    {
        uint32_t offset, replacement;
    } japanese_bonus_labels[] = {
        {0x433, reinterpret_cast<uint32_t>(shop_bonus_label<true>)}, {0x4AC, reinterpret_cast<uint32_t>(shop_bonus_label<true>)}, {0x526, reinterpret_cast<uint32_t>(shop_bonus_label<false>)}, {0x59D, reinterpret_cast<uint32_t>(shop_bonus_label<false>)}, {0x616, reinterpret_cast<uint32_t>(shop_bonus_label<false>)}, {0x690, reinterpret_cast<uint32_t>(shop_bonus_label<false>)},
    };
    if (ff7_japanese_edition)
        for (const auto &hook : japanese_bonus_labels)
            compatible &= call_target(detail + hook.offset) == text;
    const struct
    {
        uint32_t offset, target, replacement;
    } command_hooks[] = {
        {localized ? 0x18BAu : 0x1814u, text,
         localized              ? reinterpret_cast<uint32_t>(shop_localized_label<10, 40, 12>)
         : ff7_japanese_edition ? reinterpret_cast<uint32_t>(shop_command_text<2, 48>)
                                : reinterpret_cast<uint32_t>(shop_command_text<2, 40>)},
        {localized ? 0x1962u : 0x1893u, text, localized ? reinterpret_cast<uint32_t>(shop_localized_label<7, 30, 8>) : reinterpret_cast<uint32_t>(shop_command_text<3, 30>)},
        {localized ? 0x1A65u : 0x196Fu, text, localized ? reinterpret_cast<uint32_t>(shop_localized_label<7, 30, 8>) : reinterpret_cast<uint32_t>(shop_command_text<3, 30>)},
    };
    for (const auto &hook : command_hooks)
        compatible &= call_target(loop + hook.offset) == hook.target;
    for (uint32_t offset : {0x1861u, 0x190Cu, 0x1A0Fu})
        if (localized)
            compatible &= call_target(loop + offset) == cursor;
    if (!localized)
        compatible &= shop_matches(loop, command_operands);
    if (!compatible)
    {
        ffnx_error("Could not adapt modified FF7 PSX shop layout; no shop patches applied\n");
        return;
    }
    shop_native_loop = reinterpret_cast<decltype(shop_native_loop)>(loop);
    shop_native_text = reinterpret_cast<decltype(shop_native_text)>(text);
    shop_native_number = reinterpret_cast<decltype(shop_native_number)>(number);
    shop_native_cursor = reinterpret_cast<decltype(shop_native_cursor)>(cursor);
    shop_native_glyph = reinterpret_cast<decltype(shop_native_glyph)>(glyph);
    shop_native_decimal = reinterpret_cast<decltype(shop_native_decimal)>(decimal);
    shop_patch(loop, loop_operands, true);
    shop_patch(detail, detail_operands, 2);
    shop_patch(attributes, attribute_operands);
    shop_patch(comparison, comparison_operands);
    shop_patch(sockets, socket_operands);
    shop_patch(heading, heading_operands);
    if (!localized)
        shop_patch(loop, command_operands);
    // shl ecx,5 -> imul ecx,ecx,36: same three-byte instruction footprint.
    const byte shop_slide[] = {0x6B, 0xC9, 0x24};
    memcpy_code(shop_site(loop, 0x27AA, true), shop_slide, sizeof(shop_slide));
    patch_code_uint(table_load + 6, reinterpret_cast<uint32_t>(shop_rects));
    // The category heading has its own native rectangle.
    memcpy_code(heading_rect, shop_rects[15], sizeof(shop_rects[15]));
    for (const auto &hook : hooks)
        replace_call(hook.call, reinterpret_cast<void *>(hook.replacement));
    for (const auto &hook : bonus_hooks)
        replace_call(detail + shop_detail_offset(hook.offset), reinterpret_cast<void *>(hook.replacement));
    size_t text_call = 0;
    shop_text_calls[text_call++] = shop_site(loop, 0x219D, true);
    shop_text_calls[text_call++] = detail + 0x1D8;
    if (ff7_japanese_edition)
        for (const auto &hook : japanese_bonus_labels)
        {
            replace_call(detail + hook.offset, reinterpret_cast<void *>(hook.replacement));
            shop_text_calls[text_call++] = detail + hook.offset;
        }
    for (const auto &hook : command_hooks)
    {
        replace_call(loop + hook.offset, reinterpret_cast<void *>(hook.replacement));
        shop_text_calls[text_call++] = loop + hook.offset;
    }
    if (localized)
    {
        replace_call(loop + 0x1861, shop_localized_cursor<10, 40>);
        replace_call(loop + 0x190C, shop_localized_cursor<7, 30>);
        replace_call(loop + 0x1A0F, shop_localized_cursor<7, 30>);
    }
    shop_layout_enabled = true;
}

void install_battle_command_layout()
{
    uint32_t commands = ff7_externals.battle_menu_update_6CE8B3;
    for (const uint32_t offset : {0x96u, 0xE0u, 0x59u, 0x46u})
    {
        commands = call_target(commands + offset);
        if (!commands)
            break;
    }

    constexpr uint32_t command_text_y[] = {0x203, 0x28F, 0x2D3, 0x338};
    bool compatible = commands && get_absolute_value(commands, 0x3D5) == 177;
    if (compatible)
        for (const uint32_t offset : command_text_y)
            compatible &= get_absolute_value(commands, offset) == 175;
    if (!compatible)
    {
        ffnx_error("FF7 PSX battle menu: native command sites do not match executable version %u.\n", version);
        return;
    }

    for (const uint32_t offset : command_text_y)
        patch_code_uint(commands + offset, 175);
}

void install_battle_item_layout()
{
    if (!use_psx_japanese_font())
        return;

    const uint32_t items = call_target(ff7_externals.display_battle_menu_6D797C + 0x292);
    constexpr byte colon_y_instruction[] = {0x8D, 0x84, 0x11, 0xB6, 0, 0, 0};
    constexpr byte quantity_y_instruction[] = {0x8D, 0x8C, 0x02, 0xB6, 0, 0, 0};
    if (!items || std::memcmp(reinterpret_cast<const void *>(items + 0x1A2), colon_y_instruction, sizeof(colon_y_instruction)) != 0 || std::memcmp(reinterpret_cast<const void *>(items + 0x1DD), quantity_y_instruction, sizeof(quantity_y_instruction)) != 0 || !call_target(items + 0x1AF) || !call_target(items + 0x1EA))
    {
        ffnx_error("FF7 PSX battle items: native quantity baseline does not match executable version %u.\n", version);
        return;
    }

    patch_code_uint(items + 0x1A5, 180);
    patch_code_uint(items + 0x1E0, 182);
}

void install_battle_gil_layout()
{
    const bool japanese = use_psx_japanese_font();
    const bool shifted_labels = version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP;
    const byte native_x = shifted_labels ? 66 : 72;
    const uint32_t gil = call_target(ff7_externals.display_battle_menu_6D797C + 0x3E5);
    const uint32_t text = gil ? call_target(gil + 0x19) : 0;
    constexpr struct
    {
        uint32_t call;
        byte y;
    } labels[] = {{0x34, 193}, {0x4F, 202}, {0x6A, 217}};
    bool compatible = gil && text && (!japanese || text == ff7_externals.psx_japanese_menu_text);
    if (compatible)
        for (const auto &label : labels)
        {
            const byte y = shifted_labels && label.call == 0x4F ? 205 : label.y;
            const byte position[] = {0x68, y, 0, 0, 0, 0x6A, native_x};
            compatible &= std::memcmp(reinterpret_cast<const void *>(gil + label.call - 7), position, sizeof(position)) == 0 && call_target(gil + label.call) == text;
        }
    if (!compatible)
    {
        ffnx_error("FF7 PSX battle gil: native label sites do not match executable version %u.\n", version);
        return;
    }

    for (const auto &label : labels)
    {
        patch_code_byte(gil + label.call - 1, native_x + 10);
        if (japanese)
            replace_call_function(gil + label.call, draw_small_menu_text);
    }
    patch_code_uint(gil + 0x49, 205);
}

// NAMEMENU.MNU: JP draw 801D092C, US draw 801D099C. Keep native input,
// name-length limits, character/Chocobo assets, confirmation and fade state.
constexpr int japanese_naming_command_rows[] = {0, 1, 2, 4, 5, 7, 8};
int (*naming_native_page)(int);
int (*naming_character)(int, int, int, uint16_t, float);
int (*naming_text)(int, int, byte *, byte, float);
int (*naming_cursor)(int, int, float);
int (*naming_line)(int, int, int, uint32_t);
int (*naming_portrait)(int, int, int, int, int, float);
short *(*naming_rect)(short *, short, short, short, short);
const int *naming_grid_column;
const int *naming_grid_row;
const byte *naming_labels;
int naming_label_stride;
int naming_native_grid_x;

int naming_draw_page(int frame)
{
    return draw_wide_page(naming_native_page, frame);
}

int naming_grid_character(int x, int y, int color, uint16_t letter, float depth)
{
    if (menu_active)
    {
        const int row = (y - 105) / (use_psx_japanese_font() ? 14 : 17);
        x = 48 + 20 * ((x - naming_native_grid_x) / 17);
        y = 98 + (ff7_japanese_edition ? 14 : 16) * row;
        // JP NAMEMENU uses DrawSingleFontLetter for the grid, but the
        // separately submitted name preview uses DrawSingleLetter (12x12).
        if (use_psx_japanese_font())
        {
            psx_japanese_draw_small_character(x, y - 2, static_cast<byte>(letter), static_cast<byte>(color), depth);
            return 0;
        }
    }
    return naming_character(x, y, color, letter, depth);
}

int naming_preview_character(int x, int y, int color, uint16_t letter, float depth)
{
    if (menu_active)
    {
        x = 100 + 13 * ((x - 84) / (use_psx_japanese_font() ? 13 : 11));
        y = 52;
    }
    return naming_character(x, y, color, letter, depth);
}

int naming_grid_cursor(int x, int y, float depth)
{
    if (menu_active)
    {
        x = 20 + 20 * *naming_grid_column;
        y = 100 + (ff7_japanese_edition ? 14 : 16) * *naming_grid_row;
    }
    return naming_cursor(x, y, depth);
}

int naming_command_cursor(int x, int y, float depth)
{
    if (menu_active)
    {
        x = 276;
        if (use_psx_japanese_font())
        {
            const int row = naming_grid_row[0x38 / sizeof(int)];
            if (row >= 0 && static_cast<size_t>(row) < std::size(japanese_naming_command_rows))
                y = 100 + 14 * japanese_naming_command_rows[row];
        }
        else
            y = 156 + 16 * ((y - 166) / 17);
    }
    return naming_cursor(x, y, depth);
}

int naming_command_text(int x, int y, byte *text, byte color, float depth)
{
    if (menu_active)
    {
        x = 304;
        const int row = (text - naming_labels) / naming_label_stride;
        y = use_psx_japanese_font() ? 96 + 14 * japanese_naming_command_rows[row] : 154 + 16 * row;
    }
    return use_psx_japanese_font() ? jp_name_draw_menu(x, y, text, color, depth) : naming_text(x, y, text, color, depth);
}

int naming_prompt(int x, int y, byte *text, byte color, float depth)
{
    return naming_text(menu_active ? 32 : x, menu_active ? 14 : y, text, color, depth);
}

int naming_preview_line(int left, int right, int y, uint32_t color)
{
    if (menu_active)
    {
        left = 100 + 13 * ((left - 84) / (use_psx_japanese_font() ? 13 : 11));
        right = left + 11;
        y = 66;
    }
    return naming_line(left, right, y, color);
}

int naming_draw_portrait(int x, int y, int width, int height, int character, float depth)
{
    return naming_portrait(menu_active ? 22 : x, menu_active ? 36 : y, menu_active ? 48 : width, height, character, depth);
}

short *naming_window_rect(short *rect, short x, short y, short width, short height)
{
    if (menu_active)
    {
        // PSX JP 801D1164..11E8, US 801D1194..1218.
        if (y == 0)
            return naming_rect(rect, 0, 5, 364, 27);
        if (y == 34)
            return naming_rect(rect, 0, 32, 364, 56);
        return naming_rect(rect, x == 0 ? 0 : 280, 88, x == 0 ? 284 : 84, 136);
    }
    return naming_rect(rect, x, y, width, height);
}

void install_naming_layout()
{
    const uint32_t page = ff7_externals.menu_sub_718DBE;
    const uint32_t entry = ff7_externals.name_menu_sub_719C08;
    const uint32_t frame_call = entry + (version == VERSION_FF7_102_FR ? 0x77 : 0x76);
    const bool localized = version == VERSION_FF7_102_FR || version == VERSION_FF7_102_DE || version == VERSION_FF7_102_SP;
    // Localized compilers differ within the low-resolution branch; these are
    // independently decoded call sites, not a single guessed function delta.
    const auto naming_offset = [localized](uint32_t offset) {
        if (!localized)
            return offset;
        if (offset == 0x7FD)
            return offset + 3;
        if (offset == 0xB02)
            return offset + 1;
        if (offset == 0xB4A || offset == 0xBB2 || offset == 0xBD7)
            return offset + 6;
        if (offset == 0xC37 || offset == 0xC5C)
            return offset + 1;
        return offset + 2;
    };
    const auto naming_call = [&](uint32_t offset) { return page + naming_offset(offset); };
    const uint32_t glyph = call_target(naming_call(0xB02));
    const uint32_t text = call_target(naming_call(0xB4A));
    const uint32_t cursor = call_target(naming_call(0x7FD));
    const uint32_t line = call_target(naming_call(0xBB2));
    const uint32_t portrait = call_target(naming_call(0xCF1));
    const uint32_t rect = call_target(naming_call(0xD08));
    const uint32_t window = call_target(naming_call(0xD19));
    // Validate the actual operand widths of every rectangle's native arguments.
    const uint32_t tail = localized ? page + 2 : page;
    constexpr LayoutOperand naming_bytes[] = {
        {0xCFA, 34, 34}, {0xD29, 34, 34}, {0xD22, 60, 60}, {0xD54, 92, 92}, {0xD7C, 92, 92}, {0xD7A, 87, 87},
    };
    constexpr LayoutOperand naming_dwords[] = {
        {0xCFC, 320, 320}, {0xD24, 320, 320}, {0xD4A, 147, 147}, {0xD4F, 236, 236}, {0xD75, 147, 147}, {0xD7E, 233, 233},
    };
    constexpr LayoutOperand naming_capacity_bytes[] = {{0xB76, 9, 6}, {0xC7B, 9, 6}};
    bool compatible = page && entry && call_target(frame_call) == page && glyph && text && cursor && line && portrait && rect && window && call_target(naming_call(0xCB1)) == glyph && call_target(naming_call(0xCD5)) == text && call_target(naming_call(0x8D8)) == cursor && layout_matches<byte>(tail, naming_bytes) && layout_matches<uint32_t>(tail, naming_dwords);
    if (use_psx_japanese_font())
    {
        const uint32_t append = call_target(page + 0x962);
        const uint32_t erase = call_target(page + 0x96F);
        compatible &= append && erase && layout_matches<byte>(page, naming_capacity_bytes) && *reinterpret_cast<const byte *>(page + 0xB23) == std::size(japanese_naming_command_rows);
        if (append && erase)
            compatible &= *reinterpret_cast<const uint16_t *>(append + 0x13) == 0xF883 && *reinterpret_cast<const byte *>(append + 0x15) == 5 && *reinterpret_cast<const uint16_t *>(append + 0x6B) == 0xFA83 && *reinterpret_cast<const byte *>(append + 0x6D) == 5 && *reinterpret_cast<const uint16_t *>(erase + 0x23) == 0xF983 && *reinterpret_cast<const byte *>(erase + 0x25) == 5 && *reinterpret_cast<const uint16_t *>(erase + 0x91) == 0xF883 && *reinterpret_cast<const byte *>(erase + 0x93) == 5;
    }
    for (const uint32_t offset : {0xBD7u, 0xC37u, 0xC5Cu})
        compatible &= call_target(naming_call(offset)) == line;
    for (const uint32_t offset : {0xD30u, 0xD5Bu, 0xD86u})
        compatible &= call_target(naming_call(offset)) == rect;
    for (const uint32_t offset : {0xD41u, 0xD6Cu, 0xD97u})
        compatible &= call_target(naming_call(offset)) == window;
    // The grid cursor reads column/row from the same 0x38-byte native pane.
    const uint32_t column_load = page + (localized ? 0x7F3 : 0x7F0);
    const uint32_t row_load = page + (localized ? 0x7DD : 0x7DA);
    compatible &= *reinterpret_cast<const uint16_t *>(column_load) == (localized ? 0x918B : 0x828B) && *reinterpret_cast<const uint16_t *>(row_load) == (localized ? 0x828B : 0x888B) && get_absolute_value(row_load, 2) == get_absolute_value(column_load, 2) + 4;
    const uint32_t labels_load = page + (localized ? 0xB37 : 0xB30);
    const uint32_t label_stride = localized ? (version == VERSION_FF7_102_DE ? 10 : 12) : 8;
    const uint32_t labels = get_absolute_value(labels_load, localized ? 2 : 3) + (localized ? 3 * label_stride : 0);
    const uint32_t grid_x = version == VERSION_FF7_102_DE ? 33 : version == VERSION_FF7_102_SP ? 31 : 40;
    compatible &= localized ? (*reinterpret_cast<const uint16_t *>(labels_load) == 0xC181 && *reinterpret_cast<const byte *>(labels_load - 1) == label_stride) : (*reinterpret_cast<const uint16_t *>(labels_load) == 0x048D && *reinterpret_cast<const byte *>(labels_load + 2) == 0xD5);
    compatible &= *reinterpret_cast<const byte *>(page + (localized ? 0xB01 : 0xB00)) == grid_x;
    if (compatible)
        for (size_t index = 0; index < (use_psx_japanese_font() ? std::size(japanese_naming_command_rows) : 4); ++index)
            compatible &= std::memchr(reinterpret_cast<const void *>(labels + index * label_stride), 0xFF, label_stride) != nullptr;
    if (!compatible)
    {
        ffnx_error("FF7 PSX naming menu: native layout sites do not match executable version %u.\n", version);
        return;
    }

    naming_native_page = reinterpret_cast<decltype(naming_native_page)>(page);
    naming_character = reinterpret_cast<decltype(naming_character)>(glyph);
    naming_text = reinterpret_cast<decltype(naming_text)>(text);
    naming_cursor = reinterpret_cast<decltype(naming_cursor)>(cursor);
    naming_line = reinterpret_cast<decltype(naming_line)>(line);
    naming_portrait = reinterpret_cast<decltype(naming_portrait)>(portrait);
    naming_rect = reinterpret_cast<decltype(naming_rect)>(rect);
    naming_grid_column = reinterpret_cast<const int *>(get_absolute_value(column_load, 2));
    naming_grid_row = reinterpret_cast<const int *>(get_absolute_value(row_load, 2));
    naming_labels = reinterpret_cast<const byte *>(labels);
    naming_label_stride = label_stride;
    naming_native_grid_x = grid_x;
    if (use_psx_japanese_font())
        patch_layout_bytes(page, naming_capacity_bytes);
    replace_call_function(frame_call, naming_draw_page);
    replace_call_function(naming_call(0xB02), naming_grid_character);
    replace_call_function(naming_call(0xCB1), naming_preview_character);
    replace_call_function(naming_call(0x7FD), naming_grid_cursor);
    replace_call_function(naming_call(0x8D8), naming_command_cursor);
    replace_call_function(naming_call(0xB4A), naming_command_text);
    replace_call_function(naming_call(0xCD5), naming_prompt);
    replace_call_function(naming_call(0xCF1), naming_draw_portrait);
    for (const uint32_t offset : {0xBB2u, 0xBD7u, 0xC37u, 0xC5Cu})
        replace_call_function(naming_call(offset), naming_preview_line);
    for (const uint32_t offset : {0xD08u, 0xD30u, 0xD5Bu, 0xD86u})
        replace_call_function(naming_call(offset), naming_window_rect);
}

int submit_chocobo_betting_quad(chocobo_ui_quad *quad)
{
    const int adjustment = *ff7_externals.chocobo_ui_y_adjustment;
    *ff7_externals.chocobo_ui_y_adjustment = adjustment + 3;
    const int result = ff7_externals.chocobo_submit_ui_quad(quad);
    *ff7_externals.chocobo_ui_y_adjustment = adjustment;
    return result;
}

bool drawing_chocobo_results_prizes = false;
int16_t (*draw_chocobo_prizes)();

int draw_chocobo_betting_text(byte *buffer, int color, int x, int y)
{
    return ff7_externals.chocobo_draw_text_77941B(buffer, color, x, y - (drawing_chocobo_results_prizes ? 4 : 1));
}

int draw_chocobo_results_text(byte *buffer, int color, int x, int y)
{
    return ff7_externals.chocobo_draw_text_77941B(buffer, color, x, y - 4);
}

int16_t draw_chocobo_results_prizes()
{
    const int adjustment = *ff7_externals.chocobo_ui_y_adjustment;
    *ff7_externals.chocobo_ui_y_adjustment = adjustment + 1;
    drawing_chocobo_results_prizes = true;
    const int16_t result = draw_chocobo_prizes();
    drawing_chocobo_results_prizes = false;
    *ff7_externals.chocobo_ui_y_adjustment = adjustment;
    return result;
}

void install_chocobo_layout()
{
    if (!ff7_psx_mode)
        return;

    const uint32_t setup = ff7_externals.chocobo_init_viewport_values_76D320;
    const uint32_t betting = ff7_externals.chocobo_betting_ui_quad_call - 0x5EC;
    const uint32_t prizes = ff7_externals.chocobo_gift_text_call_addresses[0] - 0x1B;
    constexpr LayoutOperand number_bytes[] = {{0x6AE, 43, 44}, {0x6D9, 66, 67}};
    constexpr LayoutOperand number_dwords[] = {{0x67D, 214, 215}};
    constexpr LayoutOperand prize_dwords[] = {{0xA6, 169, 168}, {0xF7, 185, 184}};
    constexpr LayoutOperand viewport_bytes[] = {{0x176, 4, 0}, {0x1A2, 124, 120}};
    constexpr LayoutOperand viewport_dwords[] = {{0x161, 4, 0}};
    if (*reinterpret_cast<const uint16_t *>(setup + 0xD9) != 0x05C7 || *reinterpret_cast<const uint16_t *>(setup + 0xED) != 0x05C7 || *reinterpret_cast<const uint16_t *>(setup + 0x101) != 0x05C7 || call_target(betting + 0x703) != prizes || call_target(ff7_externals.chocobo_name_text_call_776B76) != reinterpret_cast<uint32_t>(ff7_externals.chocobo_draw_text_77941B) || !layout_matches<byte>(betting, number_bytes) || !layout_matches<uint32_t>(betting, number_dwords) || !layout_matches<uint32_t>(prizes, prize_dwords))
    {
        ffnx_error("FF7 PSX Chocobo: native betting layout does not match executable version %u.\n", version);
        return;
    }
    if (!layout_matches<byte>(setup, viewport_bytes) || !layout_matches<uint32_t>(setup, viewport_dwords) || get_absolute_value(setup, 0x15D) != reinterpret_cast<uint32_t>(ff7_externals.chocobo_ui_y_adjustment))
    {
        ffnx_error("FF7 PSX Chocobo: native viewport does not match executable version %u.\n", version);
        return;
    }
    for (const uint32_t offset : {0x5ECu, 0x63Eu, 0x667u})
        if (call_target(betting + offset) != reinterpret_cast<uint32_t>(ff7_externals.chocobo_submit_ui_quad))
        {
            ffnx_error("FF7 PSX Chocobo: native betting submission does not match executable version %u.\n", version);
            return;
        }

    auto *labels = reinterpret_cast<chocobo_ui_quad *>(get_absolute_value(setup, 0xDF));
    auto *panels = reinterpret_cast<chocobo_ui_quad *>(get_absolute_value(setup, 0xF3));
    auto *racer_numbers = reinterpret_cast<chocobo_ui_quad *>(get_absolute_value(setup, 0x107));
    bool compatible = labels[0].corners[0][1] == 14 && labels[1].corners[0][1] == 10 && labels[9].corners[0][1] == 10 && panels[0].corners[0][1] == 3 && panels[1].corners[0][1] == 3 && labels[6].corners[0][1] == 48 && labels[7].corners[0][1] == 218 && labels[8].corners[0][1] == 192 && panels[6].corners[0][1] == 105 && panels[7].corners[0][1] == 105;
    for (int i = 0; i < 6; ++i)
        compatible &= racer_numbers[i].corners[0][1] == 181;
    for (int i : {6, 7})
    {
        const auto &quad = panels[i];
        compatible &= quad.texture == 3 && quad.u == 0 && quad.v == (i == 6 ? 204 : 219) && quad.width == 20 && quad.height == 11 && quad.normalized_u == 0.0f && quad.normalized_v == (i == 6 ? 0.797f : 0.8555f) && quad.normalized_width == 0.08f && quad.normalized_height == 0.043f;
    }
    for (int i : {5, 8})
    {
        const auto &quad = panels[i];
        compatible &= quad.texture == 3 && quad.u == 128 && quad.v == (i == 5 ? 115 : 218) && quad.width == 122 && quad.height == (i == 5 ? 101 : 22) && quad.normalized_u == 0.5f && quad.normalized_v == (i == 5 ? 0.45f : 0.851f) && quad.normalized_width == 0.48f && quad.normalized_height == (i == 5 ? 0.39f : 0.08593f);
    }
    for (int i : {0, 2, 3, 4, 9})
    {
        const auto &quad = panels[i];
        const bool wide = i == 0 || i == 9;
        compatible &= quad.texture == (wide ? 2 : 3) && quad.u == (wide ? 16 : 128) && quad.v == (i == 0 ? 0 : i == 9 ? 100 : 16 + (i - 2) * 33) && quad.width == (i == 0 ? 232 : i == 9 ? 174 : 122) && quad.height == (i == 0 ? 34 : i == 9 ? 79 : 22);
        compatible &= quad.normalized_u == (i == 0 ? 0.0625f : i == 9 ? 0.06f : 0.5f) && quad.normalized_v == (i == 0 ? 0.0f : i == 9 ? 0.39f : i == 2 ? 0.06f : i == 3 ? 0.19f : 0.32f) && quad.normalized_width == (i == 0 ? 0.90625f : i == 9 ? 0.68f : 0.48f) && quad.normalized_height == (i == 0 ? 0.13f : i == 9 ? 0.31f : 0.09f);
    }
    if (!compatible)
    {
        ffnx_error("FF7 PSX Chocobo: native betting sprites do not match executable version %u.\n", version);
        return;
    }

    // Keep the betting overlay's inset consistent across sprites, numbers and text.
    patch_layout_bytes(setup, viewport_bytes);
    patch_layout_dwords(setup, viewport_dwords);
    patch_layout_bytes(betting, number_bytes);
    patch_layout_dwords(betting, number_dwords);
    patch_layout_dwords(prizes, prize_dwords);
    replace_call_function(ff7_externals.chocobo_name_text_call_776B76, draw_chocobo_betting_text);
    for (uint32_t address : ff7_externals.chocobo_gift_text_call_addresses)
        replace_call_function(address, draw_chocobo_betting_text);
    for (const uint32_t offset : {0x5ECu, 0x63Eu, 0x667u})
        replace_call_function(betting + offset, submit_chocobo_betting_quad);
    for (int i : {0, 1})
        patch_code_word(reinterpret_cast<uint32_t>(&panels[i].corners[0][1]), 4);
    for (int i : {0, 2, 3, 4, 5, 6, 7, 8, 9})
    {
        auto &quad = panels[i];
        if (i == 6 || i == 7)
            patch_code_word(reinterpret_cast<uint32_t>(&quad.corners[0][1]), 107);
        else if (i == 5 || i == 8)
            patch_code_word(reinterpret_cast<uint32_t>(&quad.v), i == 5 ? 112 : 216);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_u), quad.u / 256.0f);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_v), quad.v / 256.0f);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_width), quad.width / 256.0f);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_height), quad.height / 256.0f);
    }
}

void install_chocobo_results_layout()
{
    if (!ff7_psx_mode)
        return;

    const uint32_t setup = ff7_externals.chocobo_init_viewport_values_76D320;
    const uint32_t race = call_target(ff7_externals.chocobo_main_loop + 0x5E);
    const uint32_t results = race ? call_target(race + 0x849) : 0;
    const uint32_t prizes = ff7_externals.chocobo_gift_text_call_addresses[0] - 0x1B;
    if (!results || *reinterpret_cast<const uint16_t *>(setup + 0xE3) != 0x05C7 || *reinterpret_cast<const uint16_t *>(setup + 0xF7) != 0x05C7 || *reinterpret_cast<const uint16_t *>(results + 0x73) != 0x048B || *reinterpret_cast<const byte *>(results + 0x75) != 0x95 || *reinterpret_cast<const uint16_t *>(results + 0x1D1) != 0xC281 || call_target(results + 0x1D8) != reinterpret_cast<uint32_t>(ff7_externals.chocobo_submit_ui_quad) || call_target(results + 0x92) != reinterpret_cast<uint32_t>(ff7_externals.chocobo_draw_text_77941B) || call_target(results + 0x65D) != prizes)
    {
        ffnx_error("FF7 PSX Chocobo: native results layout does not match executable version %u.\n", version);
        return;
    }

    auto *labels = reinterpret_cast<chocobo_ui_quad *>(get_absolute_value(setup, 0xE9));
    auto *panels = reinterpret_cast<chocobo_ui_quad *>(get_absolute_value(setup, 0xFD));
    auto *digits = reinterpret_cast<chocobo_ui_quad *>(get_absolute_value(results, 0x1D3));
    const uint32_t rows = get_absolute_value(results, 0x76);
    constexpr LayoutOperand name_rows[] = {{0, 56, 56}, {4, 89, 90}, {8, 120, 123}, {12, 149, 153}, {16, 179, 183}, {20, 209, 213}};
    constexpr int panel_y[] = {3, 3, 49, 82, 115, 145, 175, 205, 152};
    constexpr int panel_width[] = {232, 76, 128, 128, 122, 122, 122, 122, 174};
    constexpr int panel_v[] = {0, 48, 16, 49, 82, 115, 148, 181, 100};
    constexpr int label_texture[] = {6, 12, 12, 10, 10, 10, 10, 6, 11, 11, 13};
    constexpr int label_y[] = {155, 36, 68, 108, 139, 168, 198, 10, 37, 70, 15};
    bool compatible = layout_matches<uint32_t>(rows, name_rows);
    for (int i = 0; i < 9; ++i)
        compatible &= panels[i].texture == (i < 2 || i == 8 ? 2 : 3) && panels[i].corners[0][1] == panel_y[i] && panels[i].width == panel_width[i] && panels[i].height == (i < 2 ? 34 : i == 8 ? 79 : i == 7 ? 23 : 26) && panels[i].u == (i < 2 || i == 8 ? 16 : 0) && panels[i].v == panel_v[i];
    for (int i = 0; i < 11; ++i)
        compatible &= labels[i].texture == label_texture[i] && labels[i].corners[0][1] == label_y[i];
    compatible &= labels[1].u == 0 && labels[1].v == 0 && labels[2].u == 0 && labels[2].v == 26;
    for (int i = 0; i < 6; ++i)
        compatible &= digits[i].texture == 11 && digits[i].u == 48 + 16 * i && digits[i].v == 0 && digits[i].width == 15 && digits[i].height == 16;
    if (!compatible)
    {
        ffnx_error("FF7 PSX Chocobo: native results sprites do not match executable version %u.\n", version);
        return;
    }

    patch_layout_dwords(rows, name_rows);
    for (int i = 0; i < 9; ++i)
    {
        auto &quad = panels[i];
        if (i >= 2 && i <= 7)
        {
            patch_code_word(reinterpret_cast<uint32_t>(&quad.v), 16 + (i - 2) * 32);
            if (i == 7)
                patch_code_uint(reinterpret_cast<uint32_t>(&quad.height), 26);
        }
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_u), quad.u / 256.0f);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_v), quad.v / 256.0f);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_width), quad.width / 256.0f);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_height), quad.height / 256.0f);
    }
    for (int i = 0; i < 11; ++i)
    {
        auto &quad = labels[i];
        if (i == 2)
            patch_code_word(reinterpret_cast<uint32_t>(&quad.v), 31);
        const float texture_width = quad.texture == 12 ? 32.0f : 256.0f;
        const float texture_height = quad.texture == 12 ? 64.0f : quad.texture == 13 ? 32.0f : quad.texture == 10 ? 256.0f : 128.0f;
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_u), quad.u / texture_width);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_v), quad.v / texture_height);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_width), quad.width / texture_width);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_height), quad.height / texture_height);
    }
    for (int i = 0; i < 6; ++i)
    {
        auto &quad = digits[i];
        patch_code_uint(reinterpret_cast<uint32_t>(&quad.width), 16);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_u), quad.u / 256.0f);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_v), 0.0f);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_width), 16.0f / 256.0f);
        patch_code_float(reinterpret_cast<uint32_t>(&quad.normalized_height), 16.0f / 128.0f);
    }
    draw_chocobo_prizes = reinterpret_cast<decltype(draw_chocobo_prizes)>(prizes);
    replace_call_function(results + 0x92, draw_chocobo_results_text);
    replace_call_function(results + 0x65D, draw_chocobo_results_prizes);
}

struct ChocoboTexture
{
    ff7_graphics_object *object;
    uint32_t unused[6];
};

const ChocoboTexture *chocobo_textures;

int submit_chocobo_balloon(chocobo_ui_quad *quad)
{
    auto balloon = *quad;
    balloon.normalized_u = balloon.u / 256.0f;
    balloon.normalized_v = balloon.v / 32.0f;
    balloon.normalized_width = balloon.width / 256.0f;
    balloon.normalized_height = balloon.height / 32.0f;
    return ff7_externals.chocobo_submit_ui_quad(&balloon);
}

int submit_chocobo_minimap(chocobo_ui_quad *quad)
{
    const int result = ff7_externals.chocobo_submit_ui_quad(quad);
    if (result)
    {
        // The CLUT supplies the black backing's alpha; the course itself is opaque.
        auto *vertices = chocobo_textures[quad->texture].object->vertex_transform;
        for (int i = 0; i < 4; ++i)
            vertices[i].color.a = 255;
    }
    return result;
}

void install_chocobo_race_hud()
{
    if (!ff7_psx_mode)
        return;

    const uint32_t race = call_target(ff7_externals.chocobo_main_loop + 0x5E);
    const uint32_t hud = race ? call_target(race + 0x644) : 0;
    const uint32_t submit = reinterpret_cast<uint32_t>(ff7_externals.chocobo_submit_ui_quad);
    if (!hud || !submit || call_target(hud + 0x8E1) != submit || call_target(hud + 0xB47) != submit || *reinterpret_cast<const uint16_t *>(submit + 0xE) != 0x918B || *reinterpret_cast<const byte *>(submit + 0xD) != sizeof(ChocoboTexture))
    {
        ffnx_error("FF7 PSX Chocobo: native race HUD does not match executable version %u.\n", version);
        return;
    }

    chocobo_textures = reinterpret_cast<const ChocoboTexture *>(get_absolute_value(submit, 0x10));
    replace_call_function(hud + 0x8E1, submit_chocobo_balloon);
    replace_call_function(hud + 0xB47, submit_chocobo_minimap);
}

void install_highway_layout()
{
    if (!ff7_psx_mode)
        return;

    const uint32_t step = call_target(ff7_externals.highway_loop_sub_650F36 + 0xF2);
    const uint32_t hud = step ? call_target(step + 9) : 0;
    const uint32_t score = hud ? call_target(hud + 0x13) : 0;
    const uint32_t number = score ? call_target(score + 0x130) : 0;
    constexpr LayoutOperand score_dwords[] = {{0x122, 253, 248}};
    constexpr LayoutOperand number_bytes[] = {{0x11C, 10, 12}, {0x1A4, 10, 12}};
    if (!number || !layout_matches<uint32_t>(score, score_dwords) || !layout_matches<byte>(number, number_bytes) || *reinterpret_cast<const uint16_t *>(number + 0x11A) != 0xC96B || *reinterpret_cast<const uint16_t *>(number + 0x1A2) != 0xD26B || call_target(score + 0x8B) != call_target(number + 0x137) || call_target(number + 0x137) != call_target(number + 0x1BF))
    {
        ffnx_error("FF7 PSX G-Bike: native score layout does not match executable version %u.\n", version);
        return;
    }

    patch_layout_dwords(score, score_dwords);
    patch_layout_bytes(number, number_bytes);
}

struct CondorTexture
{
    ff7_graphics_object *object;
    uint32_t queued;
    uint32_t blend;
};

const CondorTexture *condor_textures;
int (*draw_condor_quad)(int, int, int, int, int, int, int, int, uint32_t, uint32_t, float, float, ff7_graphics_object *);

void flush_condor_buttons(ff7_game_obj *game_object)
{
    universal_buttons_draw(game_object);
    universal_buttons_reset();
    ff7_externals.chocobo_end_scene_660EEB(game_object);
}

int draw_condor_ui_quad(int x, int y, int width, int height, int u, int v, int u_size, int v_size, uint32_t color, uint32_t flags, float depth, float rhw, ff7_graphics_object *object)
{
    // HUD and window CLUTs already encode PSX transparency; do not halve their alpha again.
    if (object == condor_textures[2].object || object == condor_textures[3].object || object == condor_textures[4].object)
        color |= 0xFF000000u;

    if (object == condor_textures[1].object && width == 16 && height == 16 && (u == 224 || u == 240) && (v == 168 || v == 184))
    {
        const int inset = v == 168 ? 2 : 3;
        const int size = 17 - 2 * inset;
        if (universal_buttons_draw_psx_prompt(u == 240 ? 5 : 6, x + inset, y + inset, depth, size) != x + inset)
            return 0;
        return draw_condor_quad(x, y, width, height, u, v, u_size, v_size, color, flags, depth, rhw, object);
    }

    const bool command = object == condor_textures[2].object && width == 48 && height == 16 && u == 192 && v >= 0 && v <= 80 && v % 16 == 0;
    // Native command text shares depth 0.5 with its translucent window.
    if (command)
        depth = 0.4f;

    const bool answer = object == condor_textures[5].object && width == 40 && height == 16 && v == 224 && (u == 0 || u == 40);
    if (answer)
        y += 3;

    if (!use_psx_japanese_font())
    {
        if ((object == condor_textures[6].object && height == 16 && ((width == 64 && v >= 32 && v <= 112) || (width == 8 && u >= 128 && v == 0))) || (object == condor_textures[5].object && width == 256 && height == 16 && u == 0 && v == 0))
            --y;
        return draw_condor_quad(x, y, width, height, u, v, u_size, v_size, color, flags, depth, rhw, object);
    }

    if (object == condor_textures[6].object)
    {
        if (width == 8 && u >= 128 && ((height == 8 && v == 16) || (height == 7 && v == 25)))
        {
            y += 2;
            // The Japanese atlas packs both complete digit rows above the PC UVs.
            v = height == 8 ? 15 : 23;
            height = v_size = 8;
        }
        else if (height == 16 && ((width == 64 && v >= 32 && v <= 112) || (width == 8 && u >= 128 && v == 0)))
        {
            if (width == 64)
            {
                --y;
                --v;
            }
            else
            {
                --height;
                --v_size;
            }
        }
    }
    else if (object == condor_textures[5].object)
    {
        if (answer)
        {
            --v;
        }
        else if (width == 256 && height == 16 && u == 0 && v >= 0 && v <= 208 && v % 16 == 0)
        {
            if (v == 208)
                ++y;
            if (v > 0)
            {
                --y;
                --v;
            }
            else
            {
                --height;
                --v_size;
            }
        }
    }
    else if (object == condor_textures[8].object && width == 80 && height == 32)
        --y;
    else if (object == condor_textures[2].object)
    {
        if (width == 32 && height == 16 && u == 32 && v == 16)
        {
            --height;
            --v_size;
        }
        else if (width == 32 && height == 16 && u == 32 && v == 32)
        {
            --y;
            --v;
        }
        else if (command)
            y += v == 32 || v == 48 || v == 80 ? 1 : 2;
    }
    else if (object == condor_textures[1].object)
    {
        if (width == 48 && height == 16 && u == 208 && (v == 80 || v == 96))
            x -= 8;
        else if (width == 16 && height == 16 && u == 240 && v == 120)
            x += 8;
    }

    return draw_condor_quad(x, y, width, height, u, v, u_size, v_size, color, flags, depth, rhw, object);
}

void install_condor_layout()
{
    if (!ff7_psx_mode)
        return;

    const uint32_t render = call_target(ff7_externals.sub_5F5042 + 0x15);
    const uint32_t update = call_target(ff7_externals.sub_5F5042 + 0xC0);
    const uint32_t active = update ? call_target(update + 0x1F) : 0;
    const uint32_t ui = active ? call_target(active + 0x160) : 0;
    const uint32_t sprite = ui ? call_target(ui + 0x16C) : 0;
    const uint32_t resources = call_target(ff7_externals.sub_5F342C + 0xA6B);
    const uint32_t quad = sprite ? call_target(sprite + 0x9C4) : 0;
    if (!quad || !resources || !render || call_target(render + 0x3C8) != reinterpret_cast<uint32_t>(ff7_externals.chocobo_end_scene_660EEB) || call_target(sprite + 0x91B) != quad || *reinterpret_cast<const byte *>(resources + 0x9) != 0xA3 || *reinterpret_cast<const uint16_t *>(sprite + 0x94F) != 0x888B || get_absolute_value(resources, 0xA) != get_absolute_value(sprite, 0x951))
    {
        ffnx_error("FF7 PSX Fort Condor: native sprite layout does not match executable version %u.\n", version);
        return;
    }

    if (use_psx_japanese_font())
    {
        const uint32_t hud = call_target(ui + 0x234);
        const uint32_t summary = call_target(ui + 0x311);
        constexpr LayoutOperand counter_bytes[] = {{0x15B, 66, 63}, {0x539, 21, 19}, {0x55E, 33, 31}};
        constexpr LayoutOperand counter_dwords[] = {{0x13F, 189, 186}, {0x61C, 159, 157}, {0x66C, 172, 170}, {0x6B3, 185, 183}};
        constexpr LayoutOperand summary_bytes[] = {{0x66, 21, 19}};
        if (!hud || !summary || call_target(ui + 0x46D) != hud || call_target(ui + 0x460) != summary || !layout_matches<byte>(hud, counter_bytes) || !layout_matches<uint32_t>(hud, counter_dwords) || !layout_matches<byte>(summary, summary_bytes))
        {
            ffnx_error("FF7 PSX Fort Condor: native HUD layout does not match executable version %u.\n", version);
            return;
        }

        patch_layout_bytes(hud, counter_bytes);
        patch_layout_dwords(hud, counter_dwords);
        patch_layout_bytes(summary, summary_bytes);
    }

    condor_textures = reinterpret_cast<const CondorTexture *>(get_absolute_value(resources, 0xA));
    draw_condor_quad = reinterpret_cast<decltype(draw_condor_quad)>(quad);
    replace_call_function(render + 0x3C8, flush_condor_buttons);
    replace_call_function(sprite + 0x9C4, draw_condor_ui_quad);
}

void install_battle_window_layout()
{
    const uint32_t battle_init = call_target(ff7_externals.battle_enter + 0x261);
    const uint32_t window_init = battle_init ? call_target(battle_init + 0x340) : 0;
    const uint32_t low_table_load = window_init + 0x2E;
    if (!window_init || *reinterpret_cast<const uint16_t *>(low_table_load) != 0x05C7 || get_absolute_value(low_table_load, 2) != reinterpret_cast<uint32_t>(ff7_externals.battle_menu_data_DC3630))
    {
        ffnx_error("FF7 PSX battle menu: native window table does not match executable version %u.\n", version);
        return;
    }

    auto *windows = reinterpret_cast<battle_menu_data *>(get_absolute_value(low_table_load, 6));
    const auto patch_word = [](unsigned short &value, unsigned short replacement) { patch_code_word(reinterpret_cast<uint32_t>(&value), replacement); };
    if (!windows || windows[0].offset_y != 166 || windows[0].menu_width != legacy_width || windows[19].offset_x != 40 || windows[22].offset_y != 8 || windows[25].offset_y != 8)
    {
        ffnx_error("FF7 PSX battle menu: native secondary window positions do not match executable version %u.\n", version);
        return;
    }

    constexpr struct
    {
        size_t index;
        unsigned short pc_width;
        unsigned short psx_width;
    } japanese_widths[] = {
        {2, 56, 48},
        {3, 56, 48},
        {21, 190, 160},
        {24, 136, 107},
    };
    if (ff7_japanese_edition)
        for (const auto &layout : japanese_widths)
        {
            const auto &window = windows[layout.index];
            if (window.n_boxes != 1 || window.menu_width != layout.pc_width || window.box_data[0].final_x != layout.pc_width)
            {
                ffnx_error("FF7 PSX battle menu: native Japanese window width does not match executable version %u.\n", version);
                return;
            }
        }

    patch_word(windows[19].offset_x, 50);
    patch_word(windows[22].offset_y, 16);
    patch_word(windows[25].offset_y, 16);

    if (ff7_japanese_edition)
        for (const auto &layout : japanese_widths)
        {
            auto &window = windows[layout.index];
            patch_word(window.menu_width, layout.psx_width);
            patch_word(window.box_data[0].final_x, layout.psx_width);
        }
}
} // namespace

bool ff7_psx_is_portrait_texture(const char *name)
{
    if (!ff7_psx_mode || !portrait_sampling_enabled)
        return false;

    constexpr const char *portraits[] = {
        "menu/cloud_l", "menu/barre_l", "menu/tifa_l", "menu/earith_l", "menu/red_l", "menu/yufi_l", "menu/ketc_l", "menu/bins_l", "menu/cido_l", "menu/pcloud_l", "menu/pcefi_l", "menu/choco_l",
    };
    for (const char *portrait : portraits)
        if (_stricmp(name, portrait) == 0)
            return true;
    return false;
}

int ff7_psx_draw_small_menu_text(int x, int y, uint8_t *text, uint8_t color, float depth)
{
    return draw_small_menu_text(x, y, text, color, depth);
}

bool ff7_psx_menu_handles_small_text(uint32_t call)
{
    if (shop_handles_small_text(call))
        return true;
    if (party_layout_enabled && call_target(call) == reinterpret_cast<uint32_t>(draw_party_equipment_label))
        return true;
    if (materia_layout_enabled && (call_target(call) == reinterpret_cast<uint32_t>(draw_materia_master) || call_target(call) == reinterpret_cast<uint32_t>(draw_materia_support_text)))
        return true;
    if (!config_layout_enabled)
        return false;
    const uint32_t target = call_target(call);
    return target == reinterpret_cast<uint32_t>(draw_config_atb_option) || target == reinterpret_cast<uint32_t>(draw_config_atb_wait) || target == reinterpret_cast<uint32_t>(draw_config_fast_label) || target == reinterpret_cast<uint32_t>(draw_config_magic_order_label);
}

void ff7_psx_restore_chocobo_panels(ff7_tex_header *header)
{
    if (!ff7_psx_mode || ff7_is_replacement_texture(reinterpret_cast<const tex_header *>(header)))
        return;

    constexpr struct
    {
        const char *name;
        const char *image_hash;
    } panels[] = {
        {"chocobo/ax", "2e29b8d29c069bb38f18872b7d681410"}, {"chocobo/an", "ef0b3613359e40a5fb97671064984193"}, {"chocobo/ad", "5e39cac6f91fbc836396a1dc8b93cb21"}, {"chocobo/bh", "f5e20b69888eb4557b9b088b176f88c7"}, {"chocobo/aw", "1b6f1bc2899f965549024c5c1068e26c"}, {"chocobo/am", "06afc1dfc9d1412ec3b5c5e16f47de57"}, {"chocobo/ac", "c4f7c995b9bc1dbdceb30e76ac9e9a23"}, {"chocobo/bg", "18c3e3a1e46c9047f7d087c7c2788d79"},
    };
    for (size_t i = 0; i < std::size(panels); ++i)
    {
        if (_stricmp(header->file.pc_name, panels[i].name))
            continue;

        auto &format = header->tex_format;
        // Stock TEX headers leave bytesperrow unset; the loader reads tightly packed pixels.
        if (!header->image_data || !format.use_palette || !format.palette_data || header->palettes != 1 || header->palette_entries != 256 || format.palette_size != 256 || format.width != 256 || format.height != 256 || format.bytesperpixel != 1 || !header->color_key || header->use_palette_colorkey || md5_hash(header->image_data, 256 * 256) != panels[i].image_hash)
        {
            if (trace_all || trace_loaders)
                ffnx_trace("FF7 PSX Chocobo: preserving custom %s texture.\n", panels[i].name);
            return;
        }

        constexpr struct
        {
            size_t x, y, width, height;
        } regions[] = {{0, 204, 20, 11}, {0, 219, 20, 11}, {128, 112, 122, 101}, {128, 216, 122, 22}, {128, 16, 122, 22}, {128, 49, 122, 22}, {128, 82, 122, 22}, {0, 16, 128, 26}, {0, 48, 128, 26}, {0, 80, 122, 26}, {0, 112, 122, 26}, {0, 144, 122, 26}, {0, 176, 122, 26}, {16, 0, 232, 34}, {16, 100, 174, 79}};
        constexpr size_t class_size = 2 * 20 * 11 + 122 * 101 + 4 * 122 * 22 + 2 * 128 * 26 + 4 * 122 * 26;
        constexpr size_t wide_size = 232 * 34 + 174 * 79;
        const auto artwork = cmrc::FFNx::get_filesystem().open("misc/psx/chocobo_betting.bin");
        if (artwork.size() != 4 * (class_size + wide_size))
        {
            ffnx_error("FF7 PSX Chocobo: embedded betting artwork has an incompatible size.\n");
            return;
        }

        // Index zero is keyed out; slot 237 is unused in all eight stock images.
        format.palette_data[237] = format.palette_data[0];
        auto source = artwork.begin() + (i < 4 ? i * class_size : 4 * class_size + (i - 4) * wide_size);
        for (size_t region_index = i < 4 ? 0 : 13; region_index < (i < 4 ? 13 : std::size(regions)); ++region_index)
        {
            const auto &region = regions[region_index];
            for (size_t y = 0; y < region.height; ++y)
            {
                std::copy_n(source, region.width, header->image_data + (region.y + y) * 256 + region.x);
                source += region.width;
            }
        }
        return;
    }

    if (!_stricmp(header->file.pc_name, "chocobo/bp"))
    {
        auto &format = header->tex_format;
        if (!header->image_data || !format.use_palette || !format.palette_data || header->palettes != 1 || header->palette_entries != 16 || format.palette_size != 16 || format.width != 256 || format.height != 128 || format.bytesperpixel != 1 || !header->color_key || header->use_palette_colorkey || md5_hash(header->image_data, 256 * 128) != "e543eb48a0f16d8f2915454bb4c37637")
        {
            if (trace_all || trace_loaders)
                ffnx_trace("FF7 PSX Chocobo: preserving custom results digits.\n");
            return;
        }

        const auto artwork = cmrc::FFNx::get_filesystem().open("misc/psx/chocobo_results_digits.bin");
        if (artwork.size() != 16 * sizeof(uint32_t) + 6 * 16 * 16)
        {
            ffnx_error("FF7 PSX Chocobo: embedded results digits have an incompatible size.\n");
            return;
        }
        const bool stock_palette = md5_hash(reinterpret_cast<const byte *>(format.palette_data), 16 * sizeof(uint32_t)) == "ffb51eb92acc1006bb2b2c73f65445d8";
        if (stock_palette)
        {
            auto *palette = static_cast<uint32_t *>(external_malloc(32 * sizeof(uint32_t)));
            if (!palette)
            {
                ffnx_error("FF7 PSX Chocobo: could not allocate the results digit palette.\n");
                return;
            }
            std::copy_n(format.palette_data, 16, palette);
            std::memcpy(palette + 16, &*artwork.begin(), 16 * sizeof(uint32_t));
            external_free(format.palette_data);
            format.palette_data = palette;
            format.palette_size = 32;
            format.palettes = 32;
            header->palette_entries = 32;
        }
        auto source = artwork.begin() + 16 * sizeof(uint32_t);
        for (size_t digit = 0; digit < 6; ++digit)
            for (size_t y = 0; y < 16; ++y)
                for (size_t x = 0; x < 16; ++x)
                {
                    const byte index = *source++;
                    header->image_data[y * 256 + 48 + digit * 16 + x] = stock_palette && index ? index + 16 : index == 15 ? 14 : index;
                }
    }
}

void ff7_psx_restore_highway_hud(ff7_tex_header *header)
{
    if (!ff7_psx_mode || ff7_is_replacement_texture(reinterpret_cast<const tex_header *>(header)))
        return;

    constexpr struct
    {
        const char *name;
        const char *image_hash;
        uint32_t height;
    } textures[] = {
        {"high/juaa", "819059b66b28077b10f2fccabd0d527f", 128},
        {"high/kuaa", "f34332dd641d55f12599ed6d0fb2c1fa", 64},
        {"high/luaa", "2699575dde2479ee1865e831cab3f0d6", 32},
    };
    for (size_t i = 0; i < std::size(textures); ++i)
    {
        if (_stricmp(header->file.pc_name, textures[i].name))
            continue;

        auto &format = header->tex_format;
        if (!header->image_data || !format.use_palette || !format.palette_data || header->palettes != 1 || header->palette_entries != 256 || format.palette_size != 256 || format.width != 256 || format.height != textures[i].height || format.bytesperpixel != 1 || !header->color_key || header->use_palette_colorkey || md5_hash(header->image_data, 256 * textures[i].height) != textures[i].image_hash)
        {
            if (trace_all || trace_loaders)
                ffnx_trace("FF7 PSX G-Bike: preserving custom or localized %s artwork.\n", textures[i].name);
            return;
        }

        const auto artwork = cmrc::FFNx::get_filesystem().open("misc/psx/highway_hud.bin");
        if (artwork.size() != 8943)
        {
            ffnx_error("FF7 PSX G-Bike: embedded HUD artwork has an incompatible size.\n");
            return;
        }
        constexpr struct
        {
            size_t texture, x, y, width, height, count, columns;
        } regions[] = {{0, 0, 0, 109, 27, 1, 1}, {0, 0, 32, 108, 20, 1, 1}, {1, 0, 0, 16, 16, 10, 5}, {2, 0, 0, 8, 16, 10, 10}};
        auto source = artwork.begin();
        for (const auto &region : regions)
        {
            if (region.texture != i)
            {
                source += region.width * region.height * region.count;
                continue;
            }
            // Retain the PC's 2x atlas coordinates without changing the original PSX pixels.
            for (size_t tile = 0; tile < region.count; ++tile)
                for (size_t y = 0; y < region.height; ++y)
                    for (size_t x = 0; x < region.width; ++x)
                    {
                        auto *target = header->image_data + 2 * (region.y + tile / region.columns * region.height + y) * 256 + 2 * (region.x + tile % region.columns * region.width + x);
                        target[0] = target[1] = target[256] = target[257] = *source++;
                    }
        }
        return;
    }
}

void ff7_psx_restore_chocobo_minimap(ff7_tex_header *header)
{
    if (!ff7_psx_mode || ff7_is_replacement_texture(reinterpret_cast<const tex_header *>(header)))
        return;

    constexpr struct
    {
        const char *name;
        const char *image_hash;
        const char *palette_hash;
        uint32_t first_translucent;
    } maps[] = {
        {"chocobo/sb", "d0dd3ad9c0f01ad865a5b0e96c75dd3e", "23211ab05e4c862804eb1470e3b9f6f5", 14},
        {"chocobo/sc", "a0a4075bb51e7b3dbb38b50fa69049b6", "00a99de534320b40477bc6b52692e50f", 15},
    };
    for (const auto &map : maps)
    {
        if (_stricmp(header->file.pc_name, map.name))
            continue;

        auto &format = header->tex_format;
        if (!header->image_data || !format.use_palette || !format.palette_data || header->palettes != 1 || header->palette_entries != 16 || format.palette_size != 16 || format.width != 64 || format.height != 32 || format.bytesperpixel != 1 || header->color_key || header->use_palette_colorkey || md5_hash(header->image_data, 64 * 32) != map.image_hash || md5_hash(reinterpret_cast<const unsigned char *>(format.palette_data), 16 * sizeof(uint32_t)) != map.palette_hash)
        {
            if (trace_all || trace_loaders)
                ffnx_trace("FF7 PSX Chocobo: preserving custom %s minimap.\n", map.name);
            return;
        }

        for (uint32_t i = map.first_translucent; i < 16; ++i)
            format.palette_data[i] = 0x80000000u;
        return;
    }
}

void ff7_psx_restore_condor_palette(ff7_tex_header *header, file_context *context)
{
    if (!ff7_psx_mode || !ff7_japanese_edition || _stricmp(header->file.pc_name, "condor/eunit01") || ff7_is_replacement_texture(reinterpret_cast<const tex_header *>(header)))
        return;

    auto &format = header->tex_format;
    if (!format.use_palette || !format.palette_data || header->palettes != 1 || header->palette_entries != 16 || format.palette_size != 16 || header->use_palette_colorkey)
    {
        if (trace_all || trace_loaders)
            ffnx_trace("FF7 PSX Fort Condor: preserving custom eunit01 palette layout.\n");
        return;
    }

    char source_name[] = "eunit01a.tex";
    auto *source = load_tex_file(context, source_name);
    if (!source)
    {
        ffnx_error("FF7 PSX Fort Condor: cannot load %s for the missing cursor palettes.\n", source_name);
        return;
    }

    const auto &source_format = source->tex_format;
    if (!source_format.use_palette || !source_format.palette_data || source->palettes != 16 || source->palette_entries != 16 || source_format.palette_size != 256)
    {
        ffnx_error("FF7 PSX Fort Condor: %s has an incompatible palette layout.\n", source_name);
        destroy_tex_header(source);
        return;
    }

    // The low-resolution export truncates the CLUT and stores its colors as RGB555 << 3.
    for (uint32_t i = 0; i < 16; ++i)
        if (format.palette_data[i] != (0xFF000000u | (source_format.palette_data[i] & 0x00F8F8F8u)))
        {
            if (trace_all || trace_loaders)
                ffnx_trace("FF7 PSX Fort Condor: preserving custom eunit01 colors.\n");
            destroy_tex_header(source);
            return;
        }

    auto *palettes = static_cast<uint32_t *>(external_malloc(source_format.palette_size * sizeof(uint32_t)));
    std::copy_n(source_format.palette_data, source_format.palette_size, palettes);
    std::copy_n(format.palette_data, format.palette_size, palettes);
    external_free(format.palette_data);
    format.palette_data = palettes;
    format.palette_size = source_format.palette_size;
    header->palettes = source->palettes;
    destroy_tex_header(source);

    // The stock export also merges cursor index 5 into the identical white index 1.
    if (header->image_data && format.width == 256 && format.height == 256 && format.bytesperrow == 256 && format.bytesperpixel == 1 && md5_hash(header->image_data, 256 * 256) == "3c763e866df837359ded67cf35dd4f6a")
    {
        for (uint32_t y = 48; y < 80; ++y)
            for (uint32_t x = 64; x < 96; ++x)
            {
                auto &index = header->image_data[y * format.bytesperrow + x];
                if (index == 1)
                    index = 5;
            }
    }
    else if (trace_all || trace_loaders)
        ffnx_trace("FF7 PSX Fort Condor: preserving custom eunit01 cursor indices.\n");
}

void ff7_init_psx_menu()
{
    newRenderer.setStableFramebufferSampling(true);
    install_chocobo_layout();
    install_chocobo_results_layout();
    install_chocobo_race_hud();
    install_highway_layout();
    install_condor_layout();
    install_title_layout();
    install_battle_command_layout();
    install_battle_item_layout();
    install_battle_gil_layout();
    install_battle_window_layout();
    const uint32_t main_page = ff7_externals.timer_menu_sub;
    const uint32_t sidebar_call = main_page + 0xC2C;
    const uint32_t sidebar = call_target(sidebar_call);
    const uint32_t sidebar_window_call = sidebar + 0x3E7;
    const uint32_t sidebar_fade_call = sidebar + 0x436;
    const uint32_t window_rect = call_target(main_page + 0x115A);
    const uint32_t gil_call = main_page + 0xDEE;
    const uint32_t number = call_target(gil_call);
    const uint32_t portrait = call_target(main_page + 0xF1E);
    const uint32_t identity = call_target(main_page + 0xEFB);
    constexpr uint32_t portrait_width_adds[] = {0x13A, 0x1A0};
    constexpr LayoutOperand sidebar_dwords[] = {
        {0x51, 262, 294}, {0xD0, 262, 294}, {0x14B, 262, 294}, {0x1CD, 262, 294}, {0x29F, 262, 294}, {0x317, 262, 294}, {0x39A, 262, 294},
    };
    constexpr LayoutOperand sidebar_bytes[] = {
        {0x4F, 7, 11}, {0xCD, 7, 11}, {0x149, 7, 11}, {0x1CB, 7, 11}, {0x29C, 7, 11}, {0x315, 7, 11}, {0x397, 7, 11},
    };
    const LayoutOperand level_label_y = {0x10C5, version == VERSION_FF7_102_SP ? 14u : 17u, ff7_japanese_edition ? 17u : 16u};
    const LayoutOperand limit_label_y = {0x10EA, 37, ff7_japanese_edition ? 38u : 37u};
    uint32_t save_sidebar_offset = 0x669;
    switch (version)
    {
    case VERSION_FF7_102_FR:
    case VERSION_FF7_102_DE:
        save_sidebar_offset = 0x67B;
        break;
    case VERSION_FF7_102_SP:
        save_sidebar_offset = 0x69D;
        break;
    }

    bool compatible = ff7_externals.menu_subs_call_table[0] == main_page && sidebar && sidebar == call_target(ff7_externals.menu_sub_6FEDB0 + save_sidebar_offset) && window_rect && call_target(sidebar_window_call) == window_rect;
    compatible = compatible && call_target(sidebar_fade_call) == ff7_externals.menu_submit_draw_fade_quad_6CD64E;
    compatible &= number && number == call_target(main_page + 0xCF7) && portrait && identity;
    compatible &= sidebar && layout_matches<uint32_t>(sidebar, sidebar_dwords) && layout_matches<byte>(sidebar, sidebar_bytes);
    if (portrait)
        for (const uint32_t offset : portrait_width_adds)
        {
            const uint32_t instruction = portrait + offset;
            compatible &= *reinterpret_cast<const uint16_t *>(instruction) == 0x05D8 && *reinterpret_cast<const float *>(get_absolute_value(instruction, 2)) == pc_portrait_width;
        }
    for (uint32_t slot : ff7_externals.psx_menu_enter_callbacks)
        compatible &= get_absolute_value(slot, 0) == ff7_externals.menu_start;
    for (uint32_t slot : ff7_externals.psx_menu_exit_callbacks)
        compatible &= get_absolute_value(slot, 0) == ff7_externals.psx_menu_exit;
    for (uint32_t call : ff7_externals.psx_menu_update_calls)
        compatible &= call_target(call) == ff7_externals.menu_sub_6CDA83;
    for (const auto &operand : panel_dwords)
        compatible &= get_absolute_value(main_page, operand.offset) == operand.pc;
    for (const auto &operand : panel_bytes)
        compatible &= *reinterpret_cast<const byte *>(main_page + operand.offset) == operand.pc;
    for (const auto &operand : {level_label_y, limit_label_y})
        compatible &= *reinterpret_cast<const byte *>(main_page + operand.offset) == operand.pc;
    if (!compatible)
    {
        ffnx_error("FF7 PSX system menu: native menu patch sites do not match executable version %u.\n", version);
        return;
    }

    draw_number = reinterpret_cast<decltype(draw_number)>(number);
    install_number_spacing(number, false);
    set_window_rect = reinterpret_cast<decltype(set_window_rect)>(window_rect);
    for (uint32_t slot : ff7_externals.psx_menu_enter_callbacks)
        patch_code_uint(slot, reinterpret_cast<uint32_t>(enter_menu));
    for (uint32_t slot : ff7_externals.psx_menu_exit_callbacks)
        patch_code_uint(slot, reinterpret_cast<uint32_t>(exit_menu));
    for (uint32_t call : ff7_externals.psx_menu_update_calls)
        replace_call_function(call, update_menu);
    patch_code_uint(reinterpret_cast<uint32_t>(ff7_externals.menu_subs_call_table), reinterpret_cast<uint32_t>(draw_main_page));
    replace_call_function(sidebar_window_call, sidebar_window);
    replace_call_function(gil_call, draw_menu_number);
    patch_layout_dwords(sidebar, sidebar_dwords);
    patch_layout_bytes(sidebar, sidebar_bytes);
    for (const uint32_t offset : portrait_width_adds)
        patch_code_uint(portrait + offset + 2, reinterpret_cast<uint32_t>(&portrait_width));
    for (const auto &operand : panel_dwords)
        patch_code_uint(main_page + operand.offset, operand.psx);
    for (const auto &operand : panel_bytes)
        patch_code_byte(main_page + operand.offset, static_cast<byte>(operand.psx));
    for (const auto &operand : {level_label_y, limit_label_y})
        patch_code_byte(main_page + operand.offset, static_cast<byte>(operand.psx));

    install_status_layout(main_page, portrait);
    install_character_layout(identity);
    install_change_layout();
    install_equipment_layout(portrait, call_target(main_page + 0xEFB));
    install_item_layout(portrait, call_target(main_page + 0xEFB));
    install_config_layout();
    install_magic_layout(portrait, call_target(main_page + 0xEFB));
    install_materia_layout(portrait, call_target(main_page + 0xEFB));
    install_shop_layout();
    install_limit_layout(portrait);
    install_party_layout(call_target(main_page + 0xEFB));
    install_battle_results_layout(portrait);
    install_save_layout();
    install_portrait_sampling(portrait);
    install_naming_layout();
    install_psx_window_ui(number, reinterpret_cast<uint32_t>(save_clock_number), reinterpret_cast<uint32_t>(draw_menu_cursor), call_target(identity + 0x37D));
    newRenderer.reserveFramebufferWidth(draw_width);
}
