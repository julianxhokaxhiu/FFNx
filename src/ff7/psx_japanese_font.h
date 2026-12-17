#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace ff7
{
struct PsxJapaneseWindow
{
    std::array<std::vector<uint8_t>, 3> images;
    std::array<uint8_t, 1302> spacing;
};

struct PsxJapaneseGlyph
{
    uint8_t page;
    uint8_t character;
    uint8_t bearing;
    uint8_t advance;
};

std::optional<PsxJapaneseGlyph> psx_japanese_glyph(const PsxJapaneseWindow &window, uint16_t letter);
std::array<std::vector<uint32_t>, 6> decode_psx_japanese_font(const PsxJapaneseWindow &window);
} // namespace ff7

bool use_psx_japanese_font();
const ff7::PsxJapaneseWindow *get_psx_window();
void load_psx_window();
std::vector<uint32_t> load_psx_button_atlas();
struct ff7_graphics_object *load_psx_window_graphics(struct struc_3 *context, struct ff7_game_obj *game_object, bool text, int cursor_layer = 0);
