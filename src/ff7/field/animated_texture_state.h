/****************************************************************************/
//    Copyright (C) 2026 Julian Xhokaxhiu                                   //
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
//                                                                          //
//    You should have received a copy of the GNU General Public License     //
//    along with FFNx.  If not, see <http://www.gnu.org/licenses/>.         //
/****************************************************************************/

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

class AnimatedTextureState
{
  public:
    bool prepare(const void *header, const char *name, const uint8_t *pixels, size_t size, uint32_t width, uint32_t height)
    {
        if (!header || !name || !pixels || !size)
            return false;

        if (header != header_ || name_ != name || width_ != width || height_ != height || pixels_.size() != size || std::memcmp(pixels_.data(), pixels, size) != 0)
        {
            header_ = header;
            name_ = name;
            width_ = width;
            height_ = height;
            pixels_.assign(pixels, pixels + size);
            max_index_ = *std::max_element(pixels_.begin(), pixels_.end());
            palettes_.clear();
        }
        return true;
    }

    bool matches(uint32_t index, const uint32_t *palette, uint32_t palette_size, uint32_t offset, uint32_t color_key, uint32_t reference_alpha, uint32_t handle, uint32_t external, uint32_t &width, uint32_t &height) const
    {
        if (!handle || !palette || offset >= palette_size || max_index_ >= palette_size - offset || index >= palettes_.size())
            return false;

        const Palette &state = palettes_[index];
        const size_t count = size_t(max_index_) + 1;
        if (state.handle != handle || state.external != external || state.offset != offset || state.color_key != color_key || state.reference_alpha != reference_alpha || state.colors.size() != count || std::memcmp(state.colors.data(), palette + offset, count * sizeof(uint32_t)) != 0)
            return false;
        if (external)
        {
            width = state.width;
            height = state.height;
        }
        return true;
    }

    void remember(uint32_t index, const uint32_t *palette, uint32_t palette_size, uint32_t offset, uint32_t color_key, uint32_t reference_alpha, uint32_t handle, uint32_t external, uint32_t width, uint32_t height)
    {
        if (!handle || !palette || offset >= palette_size || max_index_ >= palette_size - offset)
            return;

        if (index >= palettes_.size())
            palettes_.resize(size_t(index) + 1);
        Palette &state = palettes_[index];
        state.colors.assign(palette + offset, palette + offset + size_t(max_index_) + 1);
        state.offset = offset;
        state.color_key = color_key;
        state.reference_alpha = reference_alpha;
        state.handle = handle;
        state.external = external;
        state.width = width;
        state.height = height;
    }

    void clear()
    {
        header_ = nullptr;
        pixels_.clear();
        palettes_.clear();
        name_.clear();
    }

  private:
    struct Palette
    {
        std::vector<uint32_t> colors;
        uint32_t offset = 0;
        uint32_t color_key = 0;
        uint32_t reference_alpha = 0;
        uint32_t handle = 0;
        uint32_t external = 0;
        uint32_t width = 0;
        uint32_t height = 0;
    };

    const void *header_ = nullptr;
    std::string name_;
    std::vector<uint8_t> pixels_;
    std::vector<Palette> palettes_;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    uint8_t max_index_ = 0;
};
