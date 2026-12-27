// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace ff7::menu_font
{
class Rasterizer
{
  public:
    Rasterizer();
    ~Rasterizer();

    // FreeType references the caller's bytes until the face is closed.
    bool open(const unsigned char *bytes, size_t size, int weight);
    // A valid KFP1 table replaces any previous rules for this face.
    // Call before generating cached pages. Invalid input leaves the table intact.
    bool setProfileTable(const uint8_t *data, size_t size);
    // Return an empty tile if the complete glyph and its shadow cannot fit.
    std::vector<uint8_t> rasterize(unsigned unicode, int side);

  private:
    struct Face;
    std::unique_ptr<Face> face;
};
} // namespace ff7::menu_font
