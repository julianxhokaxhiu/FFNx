#include "universal_buttons.h"

#include "../cfg.h"
#include "defs.h"
#include "../globals.h"
#include "../gl.h"
#include "../log.h"
#include "../renderer.h"
#include "../saveload.h"
#include "../sdl_gamepad.h"
#include "../utils.h"
#include "psx_japanese_font.h"
#include "psx_japanese_text.h"
#include "psx_menu.h"

#include <algorithm>
#include <cmath>
#include <string.h>

static constexpr int prompt_size = 40;
static constexpr int config_prompt_size = 32;
static constexpr int native_prompt_spacing = 2;
static constexpr int vanilla_prompt_advance = 32;
static constexpr int vanilla_prompt_x_offset = (prompt_size - vanilla_prompt_advance) / 2 + 1;

void engine_load_menu_graphics_objects_6C1468(int a1)
{
    uint32_t v1;
    uint32_t v2;
    uint32_t v3;
    uint32_t v4;
    uint32_t v5;
    uint32_t v6;
    char *menu_win_texture_path;
    char *menu_font_texture_path;
    char *battle_menu_win_d_texture_path;
    char *battle_menu_win_c_texture_path;
    char *battle_menu_win_b_texture_path;
    char *battle_menu_win_a_texture_path;
    char *menu_font_b_graphics_object;
    char *menu_font_a_texture_path;
    struc_3 a2;
    int viewport_type_404D80;
    ff7_game_obj *game_object_676578;
    int v18;

    const bool native_western_font = ff7_psx_mode && !ff7_japanese_edition && !ff7_multibyte_font;
    const bool high_font = a1 && !native_western_font;
    // PC menu entry enables narrow artwork and 5/6 advances even at native resolution.
    if (native_western_font)
        *ff7_externals.dword_DC12DC = 0;

    viewport_type_404D80 = ff7_externals.engine_get_viewport_type_404D80();
    game_object_676578 = ff7_externals.engine_get_game_object_676578();
    load_psx_window();
    universal_buttons_unload();
    if (viewport_type_404D80 == 2)
    {
        ff7_externals.sub_671082(ff7_externals.menu_font_a_graphics_object_DC100C);
        ff7_externals.sub_671082(ff7_externals.menu_font_b_graphics_object_DC1010);
        ff7_externals.sub_671082(ff7_externals.menu_win_a_blend_4_graphics_object_DC0FC8);
        ff7_externals.sub_671082(ff7_externals.menu_win_b_blend_4_graphics_object_DC0FCC);
        ff7_externals.sub_671082(ff7_externals.menu_win_c_blend_4_graphics_object_DC0FD0);
        ff7_externals.sub_671082(ff7_externals.menu_win_d_blend_4_graphics_object_DC0FD4);
        ff7_externals.sub_671082(ff7_externals.menu_win_a_blend_0_graphics_object_DC0FDC);
        ff7_externals.sub_671082(ff7_externals.menu_win_a_blend_1_graphics_object_DC0FE0);
        ff7_externals.sub_671082(ff7_externals.menu_win_b_blend_1_graphics_object_DC0FE4);
        ff7_externals.sub_671082(ff7_externals.menu_win_c_blend_1_graphics_object_DC0FE8);
        ff7_externals.sub_671082(ff7_externals.menu_win_d_blend_1_graphics_object_DC0FEC);

        if (ff7_japanese_edition)
            ff7_externals.sub_671082(&ff7_externals.menu_jafont_1_graphics_object);
    }
    else
    {
        ff7_externals.sub_671082(ff7_externals.menu_font_blend_4_graphics_object_DC1048);
        ff7_externals.sub_671082(ff7_externals.menu_win_blend_4_graphics_object_DC104C);
        ff7_externals.sub_671082(ff7_externals.menu_win_blend_0_graphics_object_DC1050);
        ff7_externals.sub_671082(ff7_externals.menu_win_blend_1_graphics_object_DC1054);
    }
    ff7_externals.sub_671082(ff7_externals.menu_win_c_blend_4_diff_graphics_object_DC0FD8);
    v18 = ff7_externals.sub_674530();
    ff7_externals.sub_67453A(0);
    ff7_externals.make_struc3(4, &a2);
    a2.file_context.use_lgp = 1;
    a2.file_context.lgp_num = 4;
    a2.file_context.name_mangler = 0;
    a2.base_directory = (uint32_t)ff7_externals.unk_DC1074;
    a2.field_0 |= 0x10u;
    a2.field_50 |= 1u;
    v1 = a2.field_70;
    v2 = MAKEWORD(LOBYTE(a2.field_70) | 0x20, HIWORD(v1));
    a2.field_70 = v1;
    load_psx_window_ui(&a2, game_object_676578);
    if (viewport_type_404D80 == 2)
    {
        if (ff7_japanese_edition)
        {
            ff7_externals.engine_set_blendmode_674659(4, &a2);
            ff7_externals.menu_jafont_1_graphics_object = ff7_externals._load_texture(1, 12, &a2, "jafont_1.tim", game_object_676578->dx_sfx_something);
            ff7_externals.engine_set_blendmode_674659(4, &a2);
            ff7_externals.engine_set_blendmode_674659(4, &a2);
            ff7_externals.menu_jafont_2_graphics_object = ff7_externals._load_texture(1, 12, &a2, "jafont_2.tim", game_object_676578->dx_sfx_something);
            ff7_externals.engine_set_blendmode_674659(4, &a2);
            ff7_externals.engine_set_blendmode_674659(4, &a2);
            ff7_externals.menu_jafont_3_graphics_object = ff7_externals._load_texture(1, 12, &a2, "jafont_3.tim", game_object_676578->dx_sfx_something);
            ff7_externals.engine_set_blendmode_674659(4, &a2);
            ff7_externals.engine_set_blendmode_674659(4, &a2);
            ff7_externals.menu_jafont_4_graphics_object = ff7_externals._load_texture(1, 12, &a2, "jafont_4.tim", game_object_676578->dx_sfx_something);
            ff7_externals.engine_set_blendmode_674659(4, &a2);
            ff7_externals.engine_set_blendmode_674659(4, &a2);
            ff7_externals.menu_jafont_5_graphics_object = ff7_externals._load_texture(1, 12, &a2, "jafont_5.tim", game_object_676578->dx_sfx_something);
            ff7_externals.engine_set_blendmode_674659(4, &a2);
            ff7_externals.engine_set_blendmode_674659(4, &a2);
            ff7_externals.menu_jafont_6_graphics_object = ff7_externals._load_texture(1, 12, &a2, "jafont_6.tim", game_object_676578->dx_sfx_something);
            ff7_externals.engine_set_blendmode_674659(4, &a2);
        }
        if (high_font)
            menu_font_a_texture_path = ff7_externals.aUsfont_a_h_tim;
        else
            menu_font_a_texture_path = ff7_externals.aUsfont_a_l_tim;
        *ff7_externals.menu_font_a_graphics_object_DC100C = ff7_externals._load_texture(1, 12, &a2, menu_font_a_texture_path, game_object_676578->dx_sfx_something);
        ff7_externals.engine_set_blendmode_674659(4, &a2);
        if (high_font)
            menu_font_b_graphics_object = ff7_externals.aUsfont_b_h_tim;
        else
            menu_font_b_graphics_object = ff7_externals.aUsfont_b_l_tim;
        *ff7_externals.menu_font_b_graphics_object_DC1010 = ff7_externals._load_texture(1, 12, &a2, menu_font_b_graphics_object, game_object_676578->dx_sfx_something);
        if (a1)
            battle_menu_win_a_texture_path = ff7_externals.aBtl_win_a_h_ti;
        else
            battle_menu_win_a_texture_path = ff7_externals.aBtl_win_a_l_ti;
        ff7_externals.engine_set_blendmode_674659(4, &a2);
        *ff7_externals.menu_win_a_blend_4_graphics_object_DC0FC8 = ff7_externals._load_texture(1, 12, &a2, battle_menu_win_a_texture_path, game_object_676578->dx_sfx_something);
        ff7_externals.engine_set_blendmode_674659(0, &a2);
        *ff7_externals.menu_win_a_blend_0_graphics_object_DC0FDC = ff7_externals._load_texture(1, 12, &a2, battle_menu_win_a_texture_path, game_object_676578->dx_sfx_something);
        ff7_externals.engine_set_blendmode_674659(1, &a2);
        *ff7_externals.menu_win_a_blend_1_graphics_object_DC0FE0 = ff7_externals._load_texture(1, 12, &a2, battle_menu_win_a_texture_path, game_object_676578->dx_sfx_something);
        if (a1)
            battle_menu_win_b_texture_path = ff7_externals.aBtl_win_b_h_ti;
        else
            battle_menu_win_b_texture_path = ff7_externals.aBtl_win_b_l_ti;
        ff7_externals.engine_set_blendmode_674659(4, &a2);
        *ff7_externals.menu_win_b_blend_4_graphics_object_DC0FCC = ff7_externals._load_texture(1, 12, &a2, battle_menu_win_b_texture_path, game_object_676578->dx_sfx_something);
        universal_buttons_load(&a2, battle_menu_win_b_texture_path, game_object_676578);
        ff7_externals.engine_set_blendmode_674659(1, &a2);
        *ff7_externals.menu_win_b_blend_1_graphics_object_DC0FE4 = ff7_externals._load_texture(1, 12, &a2, battle_menu_win_b_texture_path, game_object_676578->dx_sfx_something);
        if (a1)
            battle_menu_win_c_texture_path = ff7_externals.aBtl_win_c_h_ti;
        else
            battle_menu_win_c_texture_path = ff7_externals.aBtl_win_c_l_ti;
        ff7_externals.engine_set_blendmode_674659(4, &a2);
        *ff7_externals.menu_win_c_blend_4_graphics_object_DC0FD0 = ff7_externals._load_texture(1, 12, &a2, battle_menu_win_c_texture_path, game_object_676578->dx_sfx_something);
        ff7_externals.engine_set_blendmode_674659(1, &a2);
        *ff7_externals.menu_win_c_blend_1_graphics_object_DC0FE8 = ff7_externals._load_texture(1, 12, &a2, battle_menu_win_c_texture_path, game_object_676578->dx_sfx_something);
        v2 = a2.field_70;
        v2 = MAKEWORD(a2.field_70 & 0xDF, HIWORD(v2));
        v3 = v2;
        v3 = MAKEWORD(a2.field_70 & 0x5F | 0x80, HIWORD(v3));
        a2.field_70 = v3;
        ff7_externals.engine_set_blendmode_674659(4, &a2);
        *ff7_externals.menu_win_c_blend_4_diff_graphics_object_DC0FD8 = ff7_externals._load_texture(1, 12, &a2, battle_menu_win_c_texture_path, game_object_676578->dx_sfx_something);
        v4 = a2.field_70;
        v4 = MAKEWORD(a2.field_70 & 0x7F, HIWORD(v4));
        a2.field_70 = v4 | 0x20;
        if (a1)
            battle_menu_win_d_texture_path = ff7_externals.aBtl_win_d_h_ti;
        else
            battle_menu_win_d_texture_path = ff7_externals.aBtl_win_d_l_ti;
        ff7_externals.engine_set_blendmode_674659(4, &a2);
        *ff7_externals.menu_win_d_blend_4_graphics_object_DC0FD4 = ff7_externals._load_texture(1, 12, &a2, battle_menu_win_d_texture_path, game_object_676578->dx_sfx_something);
        ff7_externals.engine_set_blendmode_674659(1, &a2);
        *ff7_externals.menu_win_d_blend_1_graphics_object_DC0FEC = ff7_externals._load_texture(1, 12, &a2, battle_menu_win_d_texture_path, game_object_676578->dx_sfx_something);
    }
    else
    {
        ff7_externals.engine_set_blendmode_674659(4, &a2);
        if (high_font)
            menu_font_texture_path = ff7_externals.aUsfont_h_tim;
        else
            menu_font_texture_path = ff7_externals.aUsfont_l_tim;
        *ff7_externals.menu_font_blend_4_graphics_object_DC1048 = native_western_font ? load_psx_window_graphics(&a2, game_object_676578, true) : ff7_externals._load_texture(1, 12, &a2, menu_font_texture_path, game_object_676578->dx_sfx_something);
        load_psx_japanese_graphics(&a2, menu_font_texture_path, game_object_676578);
        if (a1)
            menu_win_texture_path = ff7_externals.aBtl_win_h_tim;
        else
            menu_win_texture_path = ff7_externals.aBtl_win_l_tim;
        ff7_externals.engine_set_blendmode_674659(4, &a2);
        *ff7_externals.menu_win_blend_4_graphics_object_DC104C = ff7_externals._load_texture(1, 12, &a2, menu_win_texture_path, game_object_676578->dx_sfx_something);
        universal_buttons_load(&a2, menu_win_texture_path, game_object_676578);
        ff7_externals.engine_set_blendmode_674659(0, &a2);
        *ff7_externals.menu_win_blend_0_graphics_object_DC1050 = ff7_externals._load_texture(1, 12, &a2, menu_win_texture_path, game_object_676578->dx_sfx_something);
        ff7_externals.engine_set_blendmode_674659(1, &a2);
        *ff7_externals.menu_win_blend_1_graphics_object_DC1054 = ff7_externals._load_texture(1, 12, &a2, menu_win_texture_path, game_object_676578->dx_sfx_something);
        v5 = a2.field_70;
        v5 = MAKEWORD(a2.field_70 & 0xDF, HIWORD(v5));
        v6 = v5;
        v6 = MAKEWORD(a2.field_70 & 0x5F | 0x80, HIWORD(v6));
        a2.field_70 = v6;
        ff7_externals.engine_set_blendmode_674659(4, &a2);
        *ff7_externals.menu_win_c_blend_4_diff_graphics_object_DC0FD8 = ff7_externals._load_texture(1, 12, &a2, menu_win_texture_path, game_object_676578->dx_sfx_something);
    }
    ff7_externals.sub_67453A(v18);
}

enum class prompt_atlas
{
    keyboard,
    playstation,
    xbox,
    switch_controller,
    native_psx,
    count,
};

static prompt_atlas current_prompt_atlas = prompt_atlas::playstation;

struct prompt_resource
{
    ff7_graphics_object *graphics_object = nullptr;
    ff7_texture_set *original_texture_set = nullptr;
    ff7_texture_set *polygon_original_texture_set = nullptr;
    uint32_t texture = 0;
    uint32_t texture_width = 0;
    uint32_t texture_height = 0;
    std::string texture_path;
    bool texture_load_attempted = false;
};

static prompt_resource prompt_resources[(int)prompt_atlas::count];

static prompt_resource &resource_for(prompt_atlas atlas)
{
    return prompt_resources[(int)atlas];
}

static uint32_t atlas_reference_width(prompt_atlas atlas)
{
    if (atlas == prompt_atlas::native_psx)
        return 64;
    return atlas == prompt_atlas::keyboard ? 1000 : 512;
}

static uint32_t atlas_reference_height(prompt_atlas atlas)
{
    if (atlas == prompt_atlas::native_psx)
        return 64;
    return atlas == prompt_atlas::keyboard ? 1200 : 512;
}

static bool texture_available(const prompt_resource &resource)
{
    const bgfx::TextureHandle handle = {(uint16_t)resource.texture};
    return resource.texture_width && resource.texture_height && bgfx::isValid(handle);
}

static void delete_texture(prompt_resource &resource)
{
    if (!texture_available(resource))
        return;

    if (resource.texture)
        newRenderer.deleteTexture(resource.texture);
    else
        bgfx::destroy(bgfx::TextureHandle{(uint16_t)resource.texture});
}

static bool resource_available(prompt_atlas atlas)
{
    const prompt_resource &resource = resource_for(atlas);
    return resource.graphics_object && texture_available(resource);
}

static prompt_atlas select_prompt_atlas()
{
    if (ff7_psx_mode)
        return prompt_atlas::native_psx;

    if (!sdlgamepad.CheckConnection())
        return prompt_atlas::keyboard;
    if (sdlgamepad.IsSwitch())
        return prompt_atlas::switch_controller;
    return sdlgamepad.IsXbox() ? prompt_atlas::xbox : prompt_atlas::playstation;
}

void universal_buttons_unload()
{
    unload_psx_japanese_graphics();
    for (prompt_resource &resource : prompt_resources)
    {
        ff7_texture_set *private_texture_set = nullptr;
        ff7_polygon_set *polygon_set = resource.graphics_object ? (ff7_polygon_set *)resource.graphics_object->polygon_set : nullptr;
        if (resource.graphics_object && resource.graphics_object->hundred_data && resource.original_texture_set)
        {
            private_texture_set = (ff7_texture_set *)resource.graphics_object->hundred_data->texture_set;
            resource.graphics_object->hundred_data->texture_set = (struct texture_set *)resource.original_texture_set;
        }
        if (polygon_set && polygon_set->hundred_data && resource.polygon_original_texture_set)
            polygon_set->hundred_data->texture_set = (struct texture_set *)resource.polygon_original_texture_set;

        ff7_externals.sub_671082(&resource.graphics_object);
        if (private_texture_set && private_texture_set != resource.original_texture_set)
        {
            delete private_texture_set->ogl.gl_set;
            delete[] private_texture_set->texturehandle;
            delete private_texture_set;
        }
        resource.graphics_object = nullptr;
        resource.original_texture_set = nullptr;
        resource.polygon_original_texture_set = nullptr;
    }
}

static void load_prompt_atlas(prompt_atlas atlas, struc_3 *graphics_context, char *template_path, ff7_game_obj *game_object)
{
    char path[BASEDIR_LENGTH + 64];
    prompt_resource &resource = resource_for(atlas);
    const char *atlas_name = atlas == prompt_atlas::keyboard ? "buttons_pc_en" : atlas == prompt_atlas::xbox ? "buttons" : atlas == prompt_atlas::switch_controller ? "buttons_switch" : "buttons_ps4";
    const bool load_texture = !resource.texture_load_attempted;
    if (load_texture && atlas == prompt_atlas::native_psx)
    {
        resource.texture_load_attempted = true;
        auto pixels = load_psx_button_atlas();
        if (pixels.empty())
            return;
        resource.texture_path = "Native PSX buttons";
        resource.texture_width = 64;
        resource.texture_height = 64;
        resource.texture = newRenderer.createTexture(reinterpret_cast<uint8_t *>(pixels.data()), 64, 64, 0, RendererTextureType::BGRA, true, true, resource.texture_path.c_str());
    }
    else if (load_texture)
    {
        resource.texture_load_attempted = true;
        bool atlas_found = false;
        for (const std::string &extension : mod_ext)
        {
            _snprintf(path, sizeof(path), R"(%s\data\png\%s.%s)", basedir, atlas_name, extension.c_str());
            if (!fileExists(path))
                continue;

            atlas_found = true;
            resource.texture_path = path;
            resource.texture_width = 0;
            resource.texture_height = 0;
            resource.texture = load_texture_helper(path, &resource.texture_width, &resource.texture_height, stricmp(extension.c_str(), "png") == 0, true);
            if (texture_available(resource))
            {
                break;
            }
        }
        if (!atlas_found)
            return;
    }

    const uint32_t reference_width = atlas_reference_width(atlas);
    const uint32_t reference_height = atlas_reference_height(atlas);
    if (!texture_available(resource))
    {
        if (load_texture)
            ffnx_warning("Button prompt atlas could not be loaded: %s\n", resource.texture_path.c_str());
        return;
    }
    if ((uint64_t)resource.texture_width * reference_height != (uint64_t)resource.texture_height * reference_width)
    {
        ffnx_warning("Button prompt atlas has invalid proportions (%ux%u): %s\n", resource.texture_width, resource.texture_height, resource.texture_path.c_str());
        delete_texture(resource);
        resource.texture = 0;
        resource.texture_width = 0;
        resource.texture_height = 0;
        resource.texture_path.clear();
        return;
    }

    resource.graphics_object = ff7_externals._load_texture(1, 12, graphics_context, template_path, game_object->dx_sfx_something);
    if (!resource.graphics_object || !resource.graphics_object->hundred_data || !resource.graphics_object->hundred_data->texture_set)
    {
        resource.graphics_object = nullptr;
        return;
    }

    ff7_polygon_set *polygon_set = (ff7_polygon_set *)resource.graphics_object->polygon_set;
    if (!polygon_set || !polygon_set->hundred_data || !polygon_set->hundred_data->texture_set)
    {
        ffnx_warning("Button prompt graphics object has no render texture set\n");
        return;
    }

    resource.original_texture_set = (ff7_texture_set *)resource.graphics_object->hundred_data->texture_set;
    resource.polygon_original_texture_set = (ff7_texture_set *)polygon_set->hundred_data->texture_set;
    ff7_tex_header *texture_header = (ff7_tex_header *)resource.polygon_original_texture_set->tex_header;
    uint32_t texture_count = std::max(std::max(texture_header->palettes, texture_header->palette_index + 1), 8u);
    ff7_texture_set *private_texture_set = new ff7_texture_set(*resource.polygon_original_texture_set);
    private_texture_set->texturehandle = new uint32_t[texture_count];
    memcpy(private_texture_set->texturehandle, resource.polygon_original_texture_set->texturehandle, texture_count * sizeof(*private_texture_set->texturehandle));
    private_texture_set->texturehandle[7] = resource.texture;
    private_texture_set->ogl.gl_set = resource.polygon_original_texture_set->ogl.gl_set ? new gl_texture_set(*resource.polygon_original_texture_set->ogl.gl_set) : nullptr;
    if (private_texture_set->ogl.gl_set)
        private_texture_set->ogl.gl_set->force_filter = atlas != prompt_atlas::native_psx;
    private_texture_set->ogl.external = true;
    private_texture_set->ogl.width = resource.texture_width;
    private_texture_set->ogl.height = resource.texture_height;
    resource.graphics_object->hundred_data->texture_set = (struct texture_set *)private_texture_set;
    polygon_set->hundred_data->texture_set = (struct texture_set *)private_texture_set;
    if (trace_all || trace_gamepad)
        ffnx_info("Using button prompt atlas: %s\n", resource.texture_path.c_str());
}

void universal_buttons_load(struc_3 *graphics_context, char *template_path, ff7_game_obj *game_object)
{
    current_prompt_atlas = select_prompt_atlas();
    if (ff7_psx_mode)
    {
        load_prompt_atlas(prompt_atlas::native_psx, graphics_context, template_path, game_object);
        if (!resource_available(prompt_atlas::native_psx))
            ffnx_error("Could not initialize native PSX button prompts\n");
        return;
    }
    load_prompt_atlas(prompt_atlas::keyboard, graphics_context, template_path, game_object);
    load_prompt_atlas(prompt_atlas::playstation, graphics_context, template_path, game_object);
    load_prompt_atlas(prompt_atlas::xbox, graphics_context, template_path, game_object);
    load_prompt_atlas(prompt_atlas::switch_controller, graphics_context, template_path, game_object);
    if (!resource_available(current_prompt_atlas))
        current_prompt_atlas = prompt_atlas::playstation;
}

void universal_buttons_draw(ff7_game_obj *game_object)
{
    draw_psx_window_ui(game_object);
    for (prompt_resource &resource : prompt_resources)
        if (resource.graphics_object && texture_available(resource))
            ff7_externals.engine_draw_graphics_object(resource.graphics_object, game_object);
}

void universal_buttons_reset()
{
    reset_psx_window_ui();
    for (prompt_resource &resource : prompt_resources)
        if (resource.graphics_object)
            ff7_externals.reset_field_54_graphics_object_66E62C(resource.graphics_object);
}

void universal_buttons_flush_vanilla_field()
{
    ff7_externals.field_draw_text_boxes_and_text_graphics_object_6ECA68();
    ff7_game_obj *game_object = ff7_externals.engine_get_game_object_676578();
    universal_buttons_draw(game_object);
    universal_buttons_reset();
}

void universal_buttons_flush_menu(ff7_graphics_object *graphics_object, ff7_game_obj *game_object)
{
    ff7_externals.engine_draw_graphics_object(graphics_object, game_object);
    universal_buttons_draw(game_object);
    universal_buttons_reset();
}

struct prompt_sprite
{
    ff7_graphics_object *graphics_object;
    int u;
    int v;
    int width;
    int height;
    int texture_width;
    int texture_height;
};

static int keyboard_atlas_cell(byte key)
{
    switch (key)
    {
    case DIK_SPACE:
        return 1;
    case DIK_APOSTROPHE:
        return 2;
    case DIK_COMMA:
        return 3;
    case DIK_MINUS:
        return 4;
    case DIK_PERIOD:
        return 5;
    case DIK_SLASH:
        return 6;
    case DIK_0:
        return 7;
    case DIK_1:
        return 8;
    case DIK_2:
        return 9;
    case DIK_3:
        return 10;
    case DIK_4:
        return 11;
    case DIK_5:
        return 12;
    case DIK_6:
        return 13;
    case DIK_7:
        return 14;
    case DIK_8:
        return 15;
    case DIK_9:
        return 16;
    case DIK_SEMICOLON:
        return 17;
    case DIK_EQUALS:
        return 18;
    case DIK_A:
        return 19;
    case DIK_B:
        return 20;
    case DIK_C:
        return 21;
    case DIK_D:
        return 22;
    case DIK_E:
        return 23;
    case DIK_F:
        return 24;
    case DIK_G:
        return 25;
    case DIK_H:
        return 26;
    case DIK_I:
        return 27;
    case DIK_J:
        return 28;
    case DIK_K:
        return 29;
    case DIK_L:
        return 30;
    case DIK_M:
        return 31;
    case DIK_N:
        return 32;
    case DIK_O:
        return 33;
    case DIK_P:
        return 34;
    case DIK_Q:
        return 35;
    case DIK_R:
        return 36;
    case DIK_S:
        return 37;
    case DIK_T:
        return 38;
    case DIK_U:
        return 39;
    case DIK_V:
        return 40;
    case DIK_W:
        return 41;
    case DIK_X:
        return 42;
    case DIK_Y:
        return 43;
    case DIK_Z:
        return 44;
    case DIK_LBRACKET:
        return 45;
    case DIK_RBRACKET:
        return 46;
    case DIK_BACKSLASH:
        return 47;
    case DIK_ESCAPE:
        return 48;
    case DIK_RETURN:
        return 49;
    case DIK_TAB:
        return 50;
    case DIK_BACK:
        return 51;
    case DIK_INSERT:
        return 52;
    case DIK_DELETE:
        return 53;
    case DIK_RIGHT:
        return 54;
    case DIK_LEFT:
        return 55;
    case DIK_DOWN:
        return 56;
    case DIK_UP:
        return 57;
    case DIK_PRIOR:
        return 58;
    case DIK_NEXT:
        return 59;
    case DIK_HOME:
        return 60;
    case DIK_END:
        return 61;
    case DIK_CAPITAL:
        return 62;
    case DIK_SCROLL:
        return 63;
    case DIK_NUMLOCK:
        return 64;
    case DIK_SYSRQ:
        return 65;
    case DIK_PAUSE:
        return 66;
    case DIK_F1:
        return 67;
    case DIK_F2:
        return 68;
    case DIK_F3:
        return 69;
    case DIK_F4:
        return 70;
    case DIK_F5:
        return 71;
    case DIK_F6:
        return 72;
    case DIK_F7:
        return 73;
    case DIK_F8:
        return 74;
    case DIK_F9:
        return 75;
    case DIK_F10:
        return 76;
    case DIK_F11:
        return 77;
    case DIK_F12:
        return 78;
    case DIK_NUMPAD0:
        return 79;
    case DIK_NUMPAD1:
        return 80;
    case DIK_NUMPAD2:
        return 81;
    case DIK_NUMPAD3:
        return 82;
    case DIK_NUMPAD4:
        return 83;
    case DIK_NUMPAD5:
        return 84;
    case DIK_NUMPAD6:
        return 85;
    case DIK_NUMPAD7:
        return 86;
    case DIK_NUMPAD8:
        return 87;
    case DIK_NUMPAD9:
        return 88;
    case DIK_DECIMAL:
        return 89;
    case DIK_DIVIDE:
        return 90;
    case DIK_MULTIPLY:
        return 91;
    case DIK_SUBTRACT:
        return 92;
    case DIK_ADD:
        return 93;
    case DIK_NUMPADENTER:
        return 94;
    case DIK_LSHIFT:
        return 95;
    case DIK_LCONTROL:
        return 96;
    case DIK_LMENU:
        return 97;
    case DIK_LWIN:
        return 98;
    case DIK_RSHIFT:
        return 99;
    case DIK_RCONTROL:
        return 100;
    case DIK_RMENU:
        return 101;
    case DIK_RWIN:
        return 102;
    case DIK_APPS:
        return 103;
    case DIK_GRAVE:
        return 104;
    default:
        return -1;
    }
}

static bool sprite_for_button(prompt_atlas atlas, int button, prompt_sprite *sprite)
{
    prompt_resource &resource = resource_for(atlas);
    if (!resource_available(atlas))
        return false;

    if (atlas == prompt_atlas::native_psx)
    {
        // Match the normal PlayStation atlas IDs, not the native TIM sprite order.
        static constexpr int cells[] = {6, 7, 4, 5, 2, 1, 0, 3, 9, -1, -1, 8, 10, 13, 11, 12};
        if (button < 0 || button >= std::size(cells) || cells[button] < 0)
            return false;
        const int cell = cells[button];
        *sprite = {resource.graphics_object, 16 * (cell % 4), 16 * (cell / 4), 16, 16, 64, 64};
        return true;
    }

    if (atlas == prompt_atlas::keyboard)
    {
        int cell = keyboard_atlas_cell((byte)button);
        if (cell < 0)
            return false;
        *sprite = {resource.graphics_object, cell % 10 * 100, cell / 10 * 100, 100, 100, (int)atlas_reference_width(atlas), (int)atlas_reference_height(atlas)};
        return true;
    }

    int column;
    int row;
    switch (button)
    {
    case 0:
        column = 3;
        row = 0;
        break;
    case 1:
        column = 4;
        row = 0;
        break;
    case 2:
        column = 2;
        row = 0;
        break;
    case 3:
        column = 2;
        row = 1;
        break;
    case 4:
        column = 1;
        row = 1;
        break;
    case 5:
        column = 1;
        row = 0;
        break;
    case 6:
        column = 0;
        row = 0;
        break;
    case 7:
        column = 0;
        row = 1;
        break;
    case 8:
        column = 3;
        row = 1;
        break;
    case 11:
        column = 4;
        row = 1;
        break;
    case 12:
        column = 0;
        row = 2;
        break;
    case 13:
        column = 2;
        row = 2;
        break;
    case 14:
        column = 1;
        row = 2;
        break;
    case 15:
        column = 0;
        row = 3;
        break;
    default:
        return false;
    }

    *sprite = {resource.graphics_object, column * 100, row * 100, 100, 100, (int)atlas_reference_width(atlas), (int)atlas_reference_height(atlas)};
    return true;
}

static float native_prompt_scale_x()
{
    // The 364-dot menu scanout is presented in the game's 320-dot output.
    return ff7_psx_mode && newRenderer.getGameViewportWidth() == 384 ? 364.0f / 320 : 1.0f;
}

static bool submit_prompt_quad(const prompt_sprite &sprite, float x, float y, float z, int width, int height)
{
    if (!common_externals.draw_graphics_object(1, (struct graphics_object *)sprite.graphics_object))
        return false;

    graphics_vertex *vertices = sprite.graphics_object->vertex_transform;
    vertices[0].position = {x, y, z, 1.0f};
    vertices[0].color = ff7_psx_mode ? bgra_byte{255, 255, 255, 255} : bgra_byte{230, 230, 230, 255};
    vertices[0].alpha_mask = -16777216;
    vertices[0].u = (float)sprite.u / sprite.texture_width;
    vertices[0].v = (float)sprite.v / sprite.texture_height;
    vertices[1] = vertices[0];
    vertices[1].position.y = y + height;
    vertices[1].v += (float)sprite.height / sprite.texture_height;
    vertices[2] = vertices[0];
    vertices[2].position.x = x + width * native_prompt_scale_x();
    vertices[2].u += (float)sprite.width / sprite.texture_width;
    vertices[3] = vertices[2];
    vertices[3].position.y = y + height;
    vertices[3].v += (float)sprite.height / sprite.texture_height;
    *(byte *)sprite.graphics_object->curr_total_n_shape = 7;
    sprite.graphics_object->field_7C = 7;
    return true;
}

static int controller_button_for_binding(int binding)
{
    static constexpr byte controller_button_map[] = {7, 6, 5, 4, 2, 3, 0, 1, 8, 11};
    switch (binding)
    {
    case 227:
        return 12;
    case 228:
        return 14;
    case 229:
        return 15;
    case 230:
        return 13;
    default:
        const int raw_button = binding - 235;
        return raw_button >= 0 && raw_button < sizeof(controller_button_map) ? controller_button_map[raw_button] : -1;
    }
}

static int button_for_action(prompt_atlas atlas, int button)
{
    if (atlas == prompt_atlas::keyboard)
    {
        if (!ff7_externals.input_mapping || button < 0 || button >= 25)
            return -1;
        button = ff7_externals.input_mapping[button];
    }
    else if (ff7_externals.config_input_mapping)
    {
        // Config action slots differ from the atlas button IDs.
        static constexpr byte config_indices[] = {
            1, 2, 3, 4, 5, 6, 7, 8, 9, 0xFF, 0xFF, 12, 13, 14, 15, 16,
        };
        if (button >= 0 && button < sizeof(config_indices) && config_indices[button] != 0xFF)
        {
            const int binding = ff7_externals.config_input_mapping[25 + config_indices[button]];
            const int configured_button = controller_button_for_binding(binding);
            if (configured_button >= 0)
                button = configured_button;
        }
    }
    return button;
}

struct native_prompt_metrics
{
    int offset;
    int advance;
};

static native_prompt_metrics native_prompt_layout(int button, bool line_start)
{
    int left = 0, right = 16;
    // Native atlas silhouettes; arrows use the foreground, not their drop shadows.
    switch (button)
    {
    case 8:
        left = 1;
        right = 15;
        break;
    case 11:
        left = 1;
        right = 14;
        break;
    case 12:
    case 14:
        left = 4;
        right = 11;
        break;
    case 13:
    case 15:
        left = 6;
        right = 10;
        break;
    }
    const float scale = native_prompt_scale_x();
    left = int(std::lround(left * scale));
    right = int(std::lround(right * scale));
    const int offset = line_start ? 0 : -left;
    return {offset, right + offset + native_prompt_spacing};
}

int universal_buttons_draw_field_prompt(int button, int x, int y, float z, bool line_start)
{
    prompt_sprite sprite;
    button = button_for_action(current_prompt_atlas, button);
    if (!sprite_for_button(current_prompt_atlas, button, &sprite))
        return x;

    const bool native = ff7_psx_mode;
    const int size = native ? 16 : prompt_size;
    const auto layout = native_prompt_layout(button, line_start);
    if (!submit_prompt_quad(sprite, float(x + (native ? layout.offset : 0)), (float)y - (native ? 2.0f : size / 4.0f), z, size, size))
    {
        static bool logged_submit_failure = false;
        if (!logged_submit_failure)
        {
            ffnx_warning("Failed to submit field button prompt for button %d\n", button);
            logged_submit_failure = true;
        }
        return x;
    }
    return x + (native ? layout.advance : size);
}

int universal_buttons_submit_chocobo_quad(chocobo_ui_quad *quad)
{
    chocobo_ui_quad *quads = *ff7_externals.chocobo_betting_ui_quads;
    const bool left = quad == quads + 6;
    if (!left && quad != quads + 7)
        return ff7_externals.chocobo_submit_ui_quad(quad);

    prompt_atlas atlas = select_prompt_atlas();
    if (!ff7_psx_mode && !resource_available(atlas))
        atlas = prompt_atlas::playstation;
    prompt_sprite sprite;
    if (!sprite_for_button(atlas, button_for_action(atlas, left ? 2 : 3), &sprite))
        return ff7_externals.chocobo_submit_ui_quad(quad);

    const int scale = *ff7_externals.chocobo_ui_scale;
    // The 2026 renderer retains the label rectangle and moves R1 eight screen pixels left.
    const float x = scale * quad->corners[0][0] + *ff7_externals.chocobo_ui_x_offset - (left ? 0 : 8);
    const float y = scale * quad->corners[0][1] + *ff7_externals.chocobo_ui_y_offset + *ff7_externals.chocobo_ui_y_adjustment;
    if (!submit_prompt_quad(sprite, x, y, quad->z, scale * quad->width, scale * quad->height))
    {
        ffnx_warning("Failed to submit Chocobo %s button prompt\n", left ? "L1" : "R1");
        return ff7_externals.chocobo_submit_ui_quad(quad);
    }
    for (int i = 0; i < 4; ++i)
        sprite.graphics_object->vertex_transform[i].color = {255, 255, 255, 128};
    return 0;
}

void universal_buttons_flush_chocobo(ff7_game_obj *game_object)
{
    ff7_externals.engine_gfx_draw_predefined_polygon_set_field_84_sub_660E95(0, game_object);
    ff7_externals.engine_gfx_set_single_renderstate_sub_660C3A(2, 0, game_object);
    universal_buttons_draw(game_object);
    universal_buttons_reset();
    ff7_externals.chocobo_end_scene_660EEB(game_object);
}

int universal_buttons_draw_psx_prompt(int button, int x, int y, float z, int size)
{
    if (!ff7_psx_mode)
        return x;

    prompt_sprite sprite;
    if (!sprite_for_button(prompt_atlas::native_psx, button, &sprite))
    {
        ffnx_warning("Could not find PSX button prompt %d\n", button);
        return x;
    }
    if (!submit_prompt_quad(sprite, float(x), float(y), z, size, size))
    {
        ffnx_warning("Could not submit PSX button prompt %d\n", button);
        return x;
    }
    return x + size;
}

int universal_buttons_draw_menu_prompt(int button, int x, int y, float z, bool line_start)
{
    prompt_sprite sprite;
    if (ff7_psx_mode)
        button = button_for_action(current_prompt_atlas, button);
    else if (current_prompt_atlas == prompt_atlas::keyboard)
    {
        if (!ff7_externals.input_mapping || button < 0 || button >= 25)
            return x;
        button = ff7_externals.input_mapping[button];
    }
    if (!sprite_for_button(current_prompt_atlas, button, &sprite))
        return x;

    const int size = ff7_psx_mode ? 16 : config_prompt_size;
    const auto layout = native_prompt_layout(button, line_start);
    if (!submit_prompt_quad(sprite, float(x + (ff7_psx_mode ? layout.offset : 0)), (float)y - (ff7_psx_mode ? 2.0f : size / 4.0f), z, size, size))
        return x;
    return x + (ff7_psx_mode ? layout.advance : size);
}

static int button_for_jp_control(int control)
{
    static constexpr int buttons[] = {
        6, 5, 4, 12, 14, 13, 15, 11, 7, 2, 3, 1, 8, 0,
    };
    if (control < 0 || control >= sizeof(buttons) / sizeof(buttons[0]))
        return -1;
    return buttons[control];
}

int universal_buttons_draw_field_jp_control(int control, int x, int y, float z, bool line_start)
{
    return universal_buttons_draw_field_prompt(button_for_jp_control(control), x, y, z, line_start);
}

int universal_buttons_draw_menu_jp_control(int control, int x, int y, float z, bool line_start)
{
    return universal_buttons_draw_menu_prompt(button_for_jp_control(control), x, y, z, line_start);
}

int universal_buttons_jp_control_width(int control, bool line_start)
{
    return universal_buttons_field_prompt_width(false, false, button_for_jp_control(control), line_start);
}

int universal_buttons_draw_config_binding(int x, int y, byte *buffer, byte color, float z)
{
    static constexpr byte binding_indices[] = {6, 7, 5, 8, 3, 4, 1, 2, 9, 12, 13, 15, 16, 14};
    const bool native = ff7_psx_mode;
    if (native && !ff7_externals.g_get_do_render_menu_6CDBF2())
        return x;
    const int row_height = native ? 12 : 24;
    const int first_row_y = native ? 50 : 124;
    const int row = (y - first_row_y) / row_height;
    const int controller_column_x = native ? 150 : 300;
    const int column = x >= controller_column_x ? 1 : 0;
    auto draw_text = [=]() {
        if (native)
            return ff7_psx_draw_small_menu_text(x, y, buffer, color, z);
        return ff7_japanese_edition ? common_submit_draw_text_from_buffer_jp(x, y, buffer, color, z) : ff7_externals.draw_string_from_buffer_sub_6F5B03(x, y, buffer, color, z);
    };
    if (!ff7_externals.config_input_mapping || row < 0 || row >= sizeof(binding_indices))
        return draw_text();
    if (native && column == 0)
        return draw_text();

    const int binding = ff7_externals.config_input_mapping[25 * column + binding_indices[row]];
    const prompt_atlas connected_atlas = select_prompt_atlas();
    const prompt_atlas atlas = column == 0 ? prompt_atlas::keyboard : native ? prompt_atlas::native_psx : resource_available(connected_atlas) && connected_atlas != prompt_atlas::keyboard ? connected_atlas : prompt_atlas::playstation;
    int button = binding;
    if (column == 1)
        button = controller_button_for_binding(binding);
    prompt_sprite sprite;
    if (!sprite_for_button(atlas, button, &sprite))
        return draw_text();

    const int size = native ? row_height : config_prompt_size;
    const float prompt_x = (float)x + (native ? *ff7_externals.menu_viewport_x_DC105C : 0);
    const float prompt_y = (float)y + (native ? *ff7_externals.menu_viewport_y_DC1060 : 0);
    if (!submit_prompt_quad(sprite, prompt_x, prompt_y - (native ? 0.0f : size / 4.0f), z, size, size))
        return draw_text();
    return x + int(std::lround(size * native_prompt_scale_x()));
}

bool universal_buttons_parse_field_prompt(const byte *buffer, int *button, int *byte_count)
{
    *byte_count = 1;
    byte extension = buffer[0] == 0xF6 ? buffer[1] : 0xFF;
    if (buffer[0] == 0xF6 && extension == 0xFF && ff7_externals.text_box_window_data_array_CFF5B8)
    {
        const uint32_t mode = getmode()->driver_mode;
        const DWORD *dialog_pointers = mode == MODE_FIELD ? ff7_externals.current_dialog_string_pointer : mode == MODE_WORLDMAP ? ff7_externals.world_current_dialog_string_pointer : nullptr;
        for (int window_index = 0; dialog_pointers && window_index < 4; ++window_index)
        {
            const text_box_data &window = ff7_externals.text_box_window_data_array_CFF5B8[window_index];
            const uintptr_t buffer_address = reinterpret_cast<uintptr_t>(buffer);
            const uintptr_t window_buffer_address = reinterpret_cast<uintptr_t>(window.text_buffer);
            if (!window.window_mode || !window.text_buffer || buffer_address < window_buffer_address || buffer_address - window_buffer_address >= 255)
                continue;

            const byte *source = reinterpret_cast<const byte *>(dialog_pointers[window_index]);
            if (source && source[-1] == 0xF6)
                extension = source[0];
            break;
        }
    }
    switch (buffer[0])
    {
    case 0xF6:
        switch (extension)
        {
        case 0x10:
            *button = 5;
            break;
        case 0x11:
            *button = 2;
            break;
        case 0x12:
            *button = 0;
            break;
        case 0x13:
            *button = 3;
            break;
        case 0x14:
            *button = 1;
            break;
        case 0x15:
            *button = 11;
            break;
        case 0x16:
            *button = 8;
            break;
        case 0x17:
            *button = 12;
            break;
        case 0x18:
            *button = 14;
            break;
        case 0x19:
            *button = 15;
            break;
        case 0x1A:
            *button = 13;
            break;
        case 0x33:
            *button = 5;
            break;
        case 0x34:
            *button = 2;
            break;
        case 0x35:
            *button = 0;
            break;
        case 0x36:
            *button = 3;
            break;
        case 0x37:
            *button = 1;
            break;
        case 0x38:
            *button = 11;
            break;
        case 0x39:
            *button = 8;
            break;
        case 0x3A:
            *button = 12;
            break;
        case 0x3B:
            *button = 14;
            break;
        case 0x3C:
            *button = 15;
            break;
        case 0x3D:
            *button = 13;
            break;
        default:
            *button = 5;
            return true;
        }
        *byte_count = buffer[1] == 0xFF ? 1 : 2;
        return true;
    case 0xF7:
        *button = 4;
        return true;
    case 0xF8:
        *button = 7;
        return true;
    case 0xF9:
        *button = 6;
        return true;
    default:
        return false;
    }
}

int universal_buttons_field_prompt_width(bool follows_prompt, bool precedes_prompt, int button, bool line_start)
{
    if (ff7_psx_mode)
        return native_prompt_layout(button_for_action(current_prompt_atlas, button), line_start).advance;
    if (precedes_prompt)
        return prompt_size * 3 / 4;
    return follows_prompt ? prompt_size : prompt_size / 2;
}

int universal_buttons_submit_vanilla_prompt(void *caller_frame, int use_alpha, struct graphics_object *graphics_object)
{
    byte *&buffer = *(byte **)((byte *)caller_frame + 0x14);
    int button;
    int byte_count;
    if (!universal_buttons_parse_field_prompt(buffer, &button, &byte_count))
        return 0;

    int16_t &x = *(int16_t *)((byte *)caller_frame + 0x08);
    int16_t y = *(int16_t *)((byte *)caller_frame + 0x0C);
    float z = *(float *)((byte *)caller_frame + 0x18);
    const int prompt_x = ff7_psx_mode ? x : x - vanilla_prompt_x_offset;
    const bool line_start = ff7_psx_mode && x == *ff7_externals.field_current_window_pos_x_DC3CB4 + *ff7_externals.menu_viewport_x_DC105C + 8;
    const int next_x = universal_buttons_draw_field_prompt(button, prompt_x, y, z, line_start);
    if (next_x == prompt_x)
        return common_externals.draw_graphics_object(use_alpha, graphics_object);

    // The native renderer still adds its original 16-pixel prompt advance.
    if (ff7_psx_mode)
        x += next_x - prompt_x - 16;

    if (byte_count == 2)
    {
        ++buffer;
        ++(*ff7_externals.field_text_box_curr_n_characters_DC3CB0);
    }
    *ff7_externals.field_do_draw_text_boxes_DC3CE8 = 1;
    return 0;
}