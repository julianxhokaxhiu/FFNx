// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>
#include <string>
#include <toml++/toml.h>

struct nvertex;

namespace ff7::menu_font
{
void configure(const toml::table *config, const std::string &directory);
bool active();
void clear();
bool draw(const char *name, nvertex *vertices, uint32_t vertexCount, uint16_t *indices, uint32_t count, uint16_t texture, bool filter);
} // namespace ff7::menu_font
