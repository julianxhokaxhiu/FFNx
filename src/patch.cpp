/****************************************************************************/
//    Copyright (C) 2009 Aali132                                            //
//    Copyright (C) 2018 quantumpencil                                      //
//    Copyright (C) 2018 Maxime Bacoux                                      //
//    Copyright (C) 2020 myst6re                                            //
//    Copyright (C) 2020 Chris Rizzitello                                   //
//    Copyright (C) 2020 John Pritchard                                     //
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
/****************************************************************************/
#include "patch.h"

#include <windows.h>
#include <stdint.h>
#include <vector>

#include "log.h"

#ifdef PATCH_VALIDATE_ADDRESSES
static bool is_mapped_address(uint32_t address)
{
    if (address < 0x10000)
    {
        return true;
    }

    MEMORY_BASIC_INFORMATION memory_info{};
    if (!VirtualQuery(reinterpret_cast<const void *>(static_cast<uintptr_t>(address)), &memory_info, sizeof(memory_info)) || memory_info.State != MEM_COMMIT || (memory_info.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
    {
        return false;
    }

    return true;
}

static void check_address(const char *name, uint32_t base, uint32_t offset, uint32_t address)
{
    if (address >= 0x10000 && !is_mapped_address(address))
    {
        ffnx_warning("%s: Unmapped address at 0x%X + 0x%X (0x%X): 0x%X\n", name, base, offset, base + offset, address);
    }
}
#endif

struct ReplacedFunction
{
    uint32_t instruction;
    uint32_t operand;
    uint32_t offset;
};

static std::vector<ReplacedFunction> replaced_functions;

uint8_t check_is_call(const char *name, uint32_t base, uint32_t offset, uint16_t instruction)
{
    if ((instruction & 0xFF) != 0xE8 && (instruction & 0xFF) != 0xE9 && instruction != 0x15FF)
    {
        // Warning to diagnose errors faster
        ffnx_warning("%s: Unrecognized call/jmp instruction at 0x%X + 0x%X (0x%X): 0x%X\n", name, base, offset, base + offset, instruction);
    }

    return instruction == 0x15FF ? 2 : 1;
}

uint32_t replace_function(uint32_t offset, void *func)
{
    DWORD dummy;

    VirtualProtect((void *)offset, 5, PAGE_EXECUTE_READWRITE, &dummy);

    replaced_functions.push_back({*(unsigned char *)offset, *(uint32_t *)(offset + 1), offset});

    *(unsigned char *)offset = 0xE9;
    *(uint32_t *)(offset + 1) = ((uint32_t)func - offset) - 5;

    return static_cast<uint32_t>((replaced_functions.size() - 1) * 3);
}

void unreplace_function(uint32_t func)
{
    ReplacedFunction &replacement = replaced_functions[func / 3];
    uint32_t offset = replacement.offset, value = replacement.operand, instr = replacement.instruction;
    DWORD dummy;

    VirtualProtect((void *)offset, 5, PAGE_EXECUTE_READWRITE, &dummy);

    // Remember previous state to rereplace later
    replacement.operand = *(uint32_t *)(offset + 1);
    replacement.instruction = *(unsigned char *)offset;

    *(uint32_t *)(offset + 1) = value;
    *(unsigned char *)offset = instr;
}

void rereplace_function(uint32_t func)
{
    // In fact this is the same operation than unreplace_function
    unreplace_function(func);
}

void unreplace_functions()
{
    while (!replaced_functions.empty())
    {
        const ReplacedFunction &replacement = replaced_functions.back();
        uint32_t offset = replacement.offset;
        DWORD dummy;

        VirtualProtect((void *)offset, 5, PAGE_EXECUTE_READWRITE, &dummy);
        *(uint32_t *)(offset + 1) = replacement.operand;
        *(unsigned char *)offset = replacement.instruction;
        replaced_functions.pop_back();
    }
}

void replace_call(uint32_t offset, void *func)
{
    DWORD dummy;

    uint8_t size = check_is_call(__func__, offset, 0, *((uint16_t *)(offset)));

    VirtualProtect((void *)offset, size + 4, PAGE_EXECUTE_READWRITE, &dummy);

    *(uint32_t *)(offset + size) = ((uint32_t)func - offset) - (size + 4);
}

uint32_t replace_call_function(uint32_t offset, void *func)
{
    DWORD dummy;

    VirtualProtect((void *)offset, 5, PAGE_EXECUTE_READWRITE, &dummy);

    replaced_functions.push_back({*(unsigned char *)offset, *(uint32_t *)(offset + 1), offset});

    *(unsigned char *)offset = 0xE8;
    *(uint32_t *)(offset + 1) = ((uint32_t)func - offset) - 5;

    return static_cast<uint32_t>((replaced_functions.size() - 1) * 3);
}

uint32_t get_relative_call(uint32_t base, uint32_t offset)
{
    uint16_t instruction = *((uint16_t *)(base + offset));

    uint8_t size = check_is_call(__func__, base, offset, instruction);

    uint32_t ret = base + *((uint32_t *)(base + offset + size)) + offset + 4 + size;

#ifdef PATCH_VALIDATE_ADDRESSES
    check_address(__func__, base, offset, ret);
#endif

    return ret;
}

uint32_t get_absolute_value(uint32_t base, uint32_t offset)
{
    const uint32_t address = *((uint32_t *)(base + offset));

#ifdef PATCH_VALIDATE_ADDRESSES
    check_address(__func__, base, offset, address);
#endif

    return address;
}

void patch_code_byte(uint32_t offset, unsigned char r)
{
    DWORD dummy;

    VirtualProtect((void *)offset, sizeof(r), PAGE_EXECUTE_READWRITE, &dummy);

    *(unsigned char *)offset = r;
}

void patch_code_char(uint32_t offset, char r)
{
    DWORD dummy;

    VirtualProtect((void *)offset, sizeof(r), PAGE_EXECUTE_READWRITE, &dummy);

    *(char *)offset = r;
}

void patch_code_word(uint32_t offset, WORD r)
{
    DWORD dummy;

    VirtualProtect((void *)offset, sizeof(r), PAGE_EXECUTE_READWRITE, &dummy);

    *(WORD *)offset = r;
}

void patch_code_short(uint32_t offset, short r)
{
    DWORD dummy;

    VirtualProtect((void *)offset, sizeof(r), PAGE_EXECUTE_READWRITE, &dummy);

    *(short *)offset = r;
}

void patch_code_dword(uint32_t offset, DWORD r)
{
    DWORD dummy;

    VirtualProtect((void *)offset, sizeof(r), PAGE_EXECUTE_READWRITE, &dummy);

    *(DWORD *)offset = r;
}

void patch_code_int(uint32_t offset, int r)
{
    DWORD dummy;

    VirtualProtect((void *)offset, sizeof(r), PAGE_EXECUTE_READWRITE, &dummy);

    *(int *)offset = r;
}

void patch_code_uint(uint32_t offset, uint32_t r)
{
    DWORD dummy;

    VirtualProtect((void *)offset, sizeof(r), PAGE_EXECUTE_READWRITE, &dummy);

    *(uint32_t *)offset = r;
}

void patch_code_float(uint32_t offset, float r)
{
    DWORD dummy;

    VirtualProtect((void *)offset, sizeof(r), PAGE_EXECUTE_READWRITE, &dummy);

    *(float *)offset = r;
}

void patch_code_double(uint32_t offset, double r)
{
    DWORD dummy;

    VirtualProtect((void *)offset, sizeof(r), PAGE_EXECUTE_READWRITE, &dummy);

    *(double *)offset = r;
}

void memcpy_code(uint32_t offset, const void *data, uint32_t size)
{
    DWORD dummy;

    VirtualProtect((void *)offset, size, PAGE_EXECUTE_READWRITE, &dummy);

    memcpy((void *)offset, data, size);
}

void memset_code(uint32_t offset, uint32_t val, uint32_t size)
{
    DWORD dummy;

    VirtualProtect((void *)offset, size, PAGE_EXECUTE_READWRITE, &dummy);

    memset((void *)offset, val, size);
}

// From https://stackoverflow.com/a/21636483
void *member_func_to_ptr(char i, ...)
{
    va_list v;
    va_start(v, i);
    void *ret = va_arg(v, void *);
    va_end(v);
    return ret;
}
