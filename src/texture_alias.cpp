/****************************************************************************/
//    Copyright (C) 2026 HobbitDur                                          //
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
/****************************************************************************/

#include <fstream>

#include "texture_alias.h"
#include "cfg.h"
#include "globals.h"
#include "log.h"
#include "utils.h"
#include "ff8/remaster.h"

static bool read_texture_alias(const std::string &folder, const std::string &name, std::string &target)
{
    std::ifstream file(folder + name + ".alias");

    if (!file.is_open() || !std::getline(file, target))
    {
        return false;
    }

    target.erase(target.find_last_not_of(" \t\r") + 1);
    target.erase(0, target.find_first_not_of(" \t"));

    return !target.empty();
}

bool find_texture_alias(const std::string &texturePath, const std::string &name, std::string &filename)
{
    const std::string folder = std::string(basedir) + "/" + texturePath + "/";
    std::string target, chained;

    if (!read_texture_alias(folder, name, target))
    {
        return false;
    }

    if (read_texture_alias(folder, target, chained))
    {
        if (trace_all || trace_loaders)
            ffnx_warning("Texture alias %s%s.alias points to another alias, ignored\n", folder.c_str(), name.c_str());

        return false;
    }

    for (const std::string &extension : mod_ext)
    {
        filename = folder + target + "." + extension;

        if (fileExists(filename.c_str()))
        {
            if (trace_all || trace_loaders)
                ffnx_trace("Texture alias %s%s.alias: using %s\n", folder.c_str(), name.c_str(), filename.c_str());

            return true;
        }
    }

    filename = target + ".png";

    if (ff8_remastered_edition && (target.starts_with("textures/") || target.starts_with("textures\\")) && g_FF8ZzzArchiveMain.fileExists(filename.c_str()))
    {
        filename = "zzz://" + filename;

        if (trace_all || trace_loaders)
            ffnx_trace("Texture alias %s%s.alias: using %s\n", folder.c_str(), name.c_str(), filename.c_str());

        return true;
    }

    if (trace_all || trace_loaders)
        ffnx_warning("Texture alias %s%s.alias: %s not found\n", folder.c_str(), name.c_str(), target.c_str());

    return false;
}
