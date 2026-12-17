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

#include <cmath>
#include <algorithm>
#include <string>
#include <vector>
#include <SDL3/SDL.h>

#include "cfg.h"
#include "log.h"
#include "sdl_gamepad.h"
#include "utils.h"

SDLGamepad sdlgamepad;

static constexpr Uint32 RUMBLE_DURATION_MS = 10000;
static constexpr Uint64 RUMBLE_REFRESH_INTERVAL_MS = 5000;

SDLGamepad::~SDLGamepad()
{
    closeGamepad();
    if (hapticInitialized)
        SDL_QuitSubSystem(SDL_INIT_HAPTIC);
    if (sdlInitialized)
    {
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        sdlInitialized = false;
    }
}

SDL_JoystickID SDLGamepad::GetDeviceId() const
{
    return sdlInstanceId;
}

int SDLGamepad::GetPort() const
{
    return sdlgamepad || rawJoystick ? 1 : 0;
}

bool SDLGamepad::init()
{
    if (sdlInitialized)
        return true;

    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS3, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS3_SIXAXIS_DRIVER, "1");
    if (((ff8 && ff8_always_capture_input) || (!ff8 && ff7_always_capture_input)) && !SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"))
        ffnx_warning("SDL gamepad: failed to enable background input\n");

    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
    {
        ffnx_error("SDL gamepad: failed to initialize subsystem: %s\n", SDL_GetError());
        return false;
    }
    hapticInitialized = SDL_InitSubSystem(SDL_INIT_HAPTIC);
    if (!hapticInitialized)
        ffnx_warning("SDL gamepad: failed to initialize haptics: %s\n", SDL_GetError());

    int GamepadMappingLoaded = 0;
    if (fileExists("gamecontrollerdb.txt"))
    {
        GamepadMappingLoaded = SDL_AddGamepadMappingsFromFile("gamecontrollerdb.txt");
        if (GamepadMappingLoaded < 0)
            ffnx_warning("SDL gamepad: failed to load gamecontrollerdb.txt: %s\n", SDL_GetError());
    }
    sdlInitialized = true;

    if (trace_all || trace_gamepad)
    {
        ffnx_trace("SDL gamepad: subsystem initialized\n");
        if (GamepadMappingLoaded > 0)
            ffnx_trace("SDL gamepad: loaded %d mappings from gamecontrollerdb.txt\n", GamepadMappingLoaded);
    }

    return true;
}

const char *SDLGamepad::GetName() const
{
    const char *name = sdlgamepad ? SDL_GetGamepadName(sdlgamepad) : rawJoystick ? SDL_GetJoystickName(rawJoystick) : nullptr;
    return name ? name : "";
}

bool SDLGamepad::IsXbox() const
{
    if (!sdlgamepad)
        return false;
    SDL_GamepadType type = SDL_GetGamepadType(sdlgamepad);
    return type == SDL_GAMEPAD_TYPE_XBOX360 || type == SDL_GAMEPAD_TYPE_XBOXONE;
}

bool SDLGamepad::IsSwitch() const
{
    if (!sdlgamepad)
        return false;
    SDL_GamepadType type = SDL_GetGamepadType(sdlgamepad);
    return type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO || type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT || type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT || type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR;
}

bool SDLGamepad::IsLegacyJoystick() const
{
    return rawJoystick != nullptr;
}

bool SDLGamepad::UsesXInputStyle() const
{
    if (!sdlgamepad)
        return false;
    SDL_GamepadType type = SDL_GetRealGamepadType(sdlgamepad);
    return type == SDL_GAMEPAD_TYPE_XBOX360 || type == SDL_GAMEPAD_TYPE_XBOXONE;
}

int SDLGamepad::GetButtonCount() const
{
    return rawJoystick ? SDL_GetNumJoystickButtons(rawJoystick) : 10;
}

Sint16 SDLGamepad::GetRawAxis(int axis) const
{
    return rawJoystick && axis >= 0 && axis < SDL_GetNumJoystickAxes(rawJoystick) ? SDL_GetJoystickAxis(rawJoystick, axis) : 0;
}

Sint16 SDLGamepad::GetRawLeftStickAxis(bool horizontal) const
{
    if (rawJoystick)
        return GetRawAxis(horizontal ? 0 : 1);
    return sdlgamepad ? SDL_GetGamepadAxis(sdlgamepad, horizontal ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_LEFTY) : 0;
}

bool SDLGamepad::IsTriggerPressed(bool left) const
{
    if (rawJoystick)
    {
        int index = left ? 6 : 7;
        return index < SDL_GetNumJoystickButtons(rawJoystick) && SDL_GetJoystickButton(rawJoystick, index);
    }
    return (left ? leftTrigger : rightTrigger) > 0.85f;
}

static float applyDeadzone(float value, float deadzone)
{
    float norm = fmaxf(-1.0f, value / SDL_JOYSTICK_AXIS_MAX);
    if (fabsf(norm) <= deadzone)
        return 0.0f;
    float sign = (norm < 0.0f) ? -1.0f : 1.0f;
    return ((fabsf(norm) - deadzone) / (1.0f - deadzone)) * sign;
}

static float applyTriggerDeadzone(float value, float deadzone)
{
    float raw = SDL_clamp(value / SDL_JOYSTICK_AXIS_MAX, 0.0f, 1.0f);
    if (raw <= deadzone)
        return 0.0f;
    return (raw - deadzone) / (1.0f - deadzone);
}

void SDLGamepad::GamepadEvents()
{
    SDL_Event event;
    bool scanConnectedGamepads = false;
    while (SDL_PollEvent(&event))
    {
        switch (event.type)
        {
        case SDL_EVENT_JOYSTICK_ADDED:
        case SDL_EVENT_JOYSTICK_REMOVED:
        case SDL_EVENT_GAMEPAD_ADDED:
        case SDL_EVENT_GAMEPAD_REMOVED:
        case SDL_EVENT_GAMEPAD_REMAPPED:
            scanConnectedGamepads = true;
            break;

        default:
            break;
        }
    }

    if (scanConnectedGamepads || (deviceScanPending && SDL_GetTicks() >= nextDeviceScan))
    {
        deviceScanPending = !selectGamepad();
        if (!deviceScanPending)
            deviceOpenFailures.clear();
        nextDeviceScan = SDL_GetTicks() + 1000;
    }
}

bool SDLGamepad::selectGamepad()
{
    int count = 0;
    SDL_JoystickID *devices = SDL_GetJoysticks(&count);
    if (!devices)
    {
        if (!deviceEnumerationFailureLogged)
            ffnx_warning("SDL gamepad: failed to enumerate controllers: %s\n", SDL_GetError());
        deviceEnumerationFailureLogged = true;
        return false;
    }
    deviceEnumerationFailureLogged = false;

    struct Candidate
    {
        SDL_JoystickID id;
        bool mapped;
        int priority;
    };
    std::vector<Candidate> candidates;
    bool currentPresent = false;
    int nonXboxCount = 0;
    for (int i = 0; i < count; ++i)
    {
        SDL_JoystickID id = devices[i];
        currentPresent |= id == sdlInstanceId;
        bool mapped = SDL_IsGamepad(id);
        SDL_GamepadType type = mapped ? SDL_GetRealGamepadTypeForID(id) : SDL_GAMEPAD_TYPE_UNKNOWN;
        int priority = type == SDL_GAMEPAD_TYPE_XBOX360 || type == SDL_GAMEPAD_TYPE_XBOXONE ? 2 : 0;
        nonXboxCount += priority == 0;
        candidates.push_back({id, mapped, priority});
    }
    SDL_free(devices);

    if (currentPresent && hapticOpenFailed)
    {
        hapticAttempted = false;
        openHaptic();
    }

    bool success = !currentPresent || !hapticOpenFailed;
    if (nonXboxCount > 1)
    {
        for (Candidate &candidate : candidates)
        {
            if (candidate.priority)
                continue;
            bool failed = false;
            if (candidate.id == sdlInstanceId ? HasRumble() : probeRumble(candidate.id, candidate.mapped, failed))
                candidate.priority = 1;
            if (failed)
                success = false;
        }
    }

    if (!currentPresent)
        closeGamepad();
    std::stable_sort(candidates.begin(), candidates.end(), [this](const Candidate &a, const Candidate &b) {
        if (a.priority != b.priority)
            return a.priority > b.priority;
        return a.id == sdlInstanceId && b.id != sdlInstanceId;
    });

    for (const Candidate &candidate : candidates)
    {
        if (candidate.id == sdlInstanceId && candidate.mapped == (sdlgamepad != nullptr))
            return success;
        if (openGamepad(candidate.id, candidate.mapped))
            return success && !hapticOpenFailed;
        success = false;
    }
    return success;
}

bool SDLGamepad::probeRumble(SDL_JoystickID id, bool mapped, bool &failed)
{
    SDL_Gamepad *gamepad = mapped ? SDL_OpenGamepad(id) : nullptr;
    SDL_Joystick *joystick = mapped ? (gamepad ? SDL_GetGamepadJoystick(gamepad) : nullptr) : SDL_OpenJoystick(id);
    if (!joystick)
    {
        if (deviceOpenFailures.insert(id).second)
            ffnx_warning("SDL gamepad: failed to probe controller %u: %s\n", id, SDL_GetError());
        if (gamepad)
            SDL_CloseGamepad(gamepad);
        failed = true;
        return false;
    }

    bool rumble = SDL_GetBooleanProperty(SDL_GetJoystickProperties(joystick), SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false);
    if (!rumble && hapticInitialized && SDL_IsJoystickHaptic(joystick))
    {
        SDL_Haptic *probe = SDL_OpenHapticFromJoystick(joystick);
        if (probe)
        {
            rumble = (SDL_GetHapticFeatures(probe) & SDL_HAPTIC_SQUARE) != 0;
            SDL_CloseHaptic(probe);
        }
        else
        {
            if (deviceOpenFailures.insert(id).second)
                ffnx_warning("SDL gamepad: failed to probe haptics for controller %u: %s\n", id, SDL_GetError());
            failed = true;
        }
    }
    if (gamepad)
        SDL_CloseGamepad(gamepad);
    else
        SDL_CloseJoystick(joystick);
    return rumble;
}

bool SDLGamepad::openGamepad(SDL_JoystickID id, bool mapped)
{
    SDL_Gamepad *gamepad = mapped ? SDL_OpenGamepad(id) : nullptr;
    SDL_Joystick *joystick = mapped ? nullptr : SDL_OpenJoystick(id);
    if (!gamepad && !joystick)
    {
        if (deviceOpenFailures.insert(id).second)
            ffnx_warning("SDL gamepad: failed to open controller %u: %s\n", id, SDL_GetError());
        return false;
    }

    closeGamepad();
    sdlgamepad = gamepad;
    rawJoystick = joystick;
    sdlInstanceId = id;
    if (trace_all || trace_gamepad)
        ffnx_trace("SDL gamepad: selected controller %u (%s, %s)\n", id, GetName(), mapped ? "mapped gamepad" : "raw joystick");
    SDL_Joystick *device = rawJoystick ? rawJoystick : SDL_GetGamepadJoystick(sdlgamepad);
    SDL_PropertiesID props = SDL_GetJoystickProperties(device);
    // SDL's DirectInput joystick rumble uses a sine effect, which may be absent on square-only devices.
    if (!UsesXInputStyle() || !SDL_GetBooleanProperty(props, SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false))
        openHaptic();
    return true;
}

bool SDLGamepad::openHaptic()
{
    if (haptic || hapticAttempted || !hapticInitialized)
        return haptic != nullptr;
    hapticAttempted = true;
    SDL_Joystick *device = rawJoystick ? rawJoystick : sdlgamepad ? SDL_GetGamepadJoystick(sdlgamepad) : nullptr;
    if (device && SDL_IsJoystickHaptic(device))
    {
        haptic = SDL_OpenHapticFromJoystick(device);
        if (!haptic)
        {
            if (!hapticOpenFailed)
                ffnx_warning("SDL gamepad: failed to open haptics for controller %u: %s\n", sdlInstanceId, SDL_GetError());
            hapticOpenFailed = true;
            deviceScanPending = true;
        }
        else if (!(SDL_GetHapticFeatures(haptic) & SDL_HAPTIC_SQUARE))
        {
            SDL_CloseHaptic(haptic);
            haptic = nullptr;
            hapticOpenFailed = false;
        }
        else
            hapticOpenFailed = false;
    }
    else
        hapticOpenFailed = false;
    return haptic != nullptr;
}

bool SDLGamepad::CheckConnection()
{
    return Refresh();
}

void SDLGamepad::Shutdown()
{
    closeGamepad();
    deviceScanPending = true;
    nextDeviceScan = 0;
    deviceOpenFailures.clear();
}

void SDLGamepad::closeGamepad()
{
    if (haptic)
    {
        if (hapticEffect >= 0)
        {
            if (!SDL_StopHapticEffect(haptic, hapticEffect))
                ffnx_warning("SDL gamepad: failed to stop haptic effect: %s\n", SDL_GetError());
            SDL_DestroyHapticEffect(haptic, hapticEffect);
        }
        SDL_CloseHaptic(haptic);
        haptic = nullptr;
        hapticEffect = -1;
    }
    SDL_Joystick *device = rawJoystick ? rawJoystick : sdlgamepad ? SDL_GetGamepadJoystick(sdlgamepad) : nullptr;
    if (device && SDL_JoystickConnected(device) && HasRumble() && !SDL_RumbleJoystick(device, 0, 0, 0))
        ffnx_warning("SDL gamepad: failed to stop vibration: %s\n", SDL_GetError());
    if (sdlgamepad)
    {
        SDL_CloseGamepad(sdlgamepad);
        sdlgamepad = nullptr;
    }
    if (rawJoystick)
    {
        SDL_CloseJoystick(rawJoystick);
        rawJoystick = nullptr;
    }

    sdlInstanceId = 0;
    hapticAttempted = false;
    hapticOpenFailed = false;
    useNativeRumble = false;
    rumbleFailureLogged = false;
    nextRumbleRefresh = 0;

    leftStickX = leftStickY = rightStickX = rightStickY = 0.0f;
    leftTrigger = rightTrigger = 0.0f;
}

bool SDLGamepad::Refresh()
{
    if (!init())
        return false;

    GamepadEvents();

    if (rawJoystick)
    {
        leftStickX = fmaxf(-1.0f, (float)GetRawAxis(0) / SDL_JOYSTICK_AXIS_MAX);
        leftStickY = -fmaxf(-1.0f, (float)GetRawAxis(1) / SDL_JOYSTICK_AXIS_MAX);
        rightStickX = fmaxf(-1.0f, (float)GetRawAxis(ff8 ? 3 : 2) / SDL_JOYSTICK_AXIS_MAX);
        rightStickY = -fmaxf(-1.0f, (float)GetRawAxis(ff8 ? 4 : 5) / SDL_JOYSTICK_AXIS_MAX);
        if (SDL_GetNumJoystickAxes(rawJoystick) >= 6)
        {
            leftTrigger = SDL_clamp((1.0f + (float)GetRawAxis(3) / SDL_JOYSTICK_AXIS_MAX) * 0.5f, 0.0f, 1.0f);
            rightTrigger = SDL_clamp((1.0f + (float)GetRawAxis(4) / SDL_JOYSTICK_AXIS_MAX) * 0.5f, 0.0f, 1.0f);
        }
        else
        {
            leftTrigger = IsTriggerPressed(true) ? 1.0f : 0.0f;
            rightTrigger = IsTriggerPressed(false) ? 1.0f : 0.0f;
        }
    }
    else if (sdlgamepad)
    {
        bool xbox = UsesXInputStyle();
        leftStickX = applyDeadzone((float)SDL_GetGamepadAxis(sdlgamepad, SDL_GAMEPAD_AXIS_LEFTX), xbox ? 0.05f : 0.0f);
        leftStickY = -applyDeadzone((float)SDL_GetGamepadAxis(sdlgamepad, SDL_GAMEPAD_AXIS_LEFTY), xbox ? 0.02f : 0.0f);
        rightStickX = applyDeadzone((float)SDL_GetGamepadAxis(sdlgamepad, SDL_GAMEPAD_AXIS_RIGHTX), xbox ? 0.05f : 0.0f);
        rightStickY = -applyDeadzone((float)SDL_GetGamepadAxis(sdlgamepad, SDL_GAMEPAD_AXIS_RIGHTY), xbox ? 0.02f : 0.0f);
        leftTrigger = applyTriggerDeadzone((float)SDL_GetGamepadAxis(sdlgamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER), 0.0f);
        rightTrigger = applyTriggerDeadzone((float)SDL_GetGamepadAxis(sdlgamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER), 0.0f);
    }

    return sdlgamepad || rawJoystick;
}

bool SDLGamepad::hasNativeRumble() const
{
    SDL_Joystick *device = rawJoystick ? rawJoystick : sdlgamepad ? SDL_GetGamepadJoystick(sdlgamepad) : nullptr;
    if (!device)
        return false;
    SDL_PropertiesID props = SDL_GetJoystickProperties(device);
    return SDL_GetBooleanProperty(props, SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false);
}

bool SDLGamepad::HasRumble() const
{
    return (haptic && !useNativeRumble) || hasNativeRumble();
}

bool SDLGamepad::RumbleRefreshDue() const
{
    return nextRumbleRefresh && SDL_GetTicks() >= nextRumbleRefresh;
}

bool SDLGamepad::Vibrate(WORD wLeftMotorSpeed, WORD wRightMotorSpeed)
{
    if (!sdlgamepad && !rawJoystick)
        return false;

    bool success;
    if (haptic && !useNativeRumble)
    {
        if (!wLeftMotorSpeed && !wRightMotorSpeed)
        {
            success = hapticEffect < 0 || SDL_StopHapticEffect(haptic, hapticEffect);
            if (success && hapticEffect >= 0)
            {
                SDL_DestroyHapticEffect(haptic, hapticEffect);
                hapticEffect = -1;
            }
        }
        else
        {
            SDL_HapticEffect effect = {};
            effect.type = SDL_HAPTIC_SQUARE;
            effect.periodic.direction.type = SDL_HAPTIC_POLAR;
            effect.periodic.length = RUMBLE_DURATION_MS;
            effect.periodic.period = 50;
            effect.periodic.magnitude = (Sint16)(std::max(wLeftMotorSpeed, wRightMotorSpeed) / 2);
            effect.periodic.attack_length = 10;
            effect.periodic.fade_length = 3000;
            bool ready = true;
            if (hapticEffect < 0)
                hapticEffect = SDL_CreateHapticEffect(haptic, &effect);
            else
                ready = SDL_UpdateHapticEffect(haptic, hapticEffect, &effect);
            success = ready && hapticEffect >= 0 && SDL_StopHapticEffects(haptic) && SDL_RunHapticEffect(haptic, hapticEffect, 1);
        }
    }
    else if (sdlgamepad)
        success = SDL_RumbleGamepad(sdlgamepad, wLeftMotorSpeed, wRightMotorSpeed, RUMBLE_DURATION_MS);
    else
        success = SDL_RumbleJoystick(rawJoystick, wLeftMotorSpeed, wRightMotorSpeed, RUMBLE_DURATION_MS);

    if (success)
    {
        rumbleFailureLogged = false;
        nextRumbleRefresh = (wLeftMotorSpeed || wRightMotorSpeed) ? SDL_GetTicks() + RUMBLE_REFRESH_INTERVAL_MS : 0;
        return true;
    }
    std::string vibrationError = SDL_GetError();
    if (!haptic && openHaptic())
    {
        ffnx_warning("SDL gamepad: native vibration failed (%s), retrying with square haptics\n", vibrationError.c_str());
        return false;
    }
    if (haptic && !useNativeRumble && hasNativeRumble())
    {
        if (hapticEffect < 0 || SDL_StopHapticEffect(haptic, hapticEffect))
        {
            if (hapticEffect >= 0)
            {
                SDL_DestroyHapticEffect(haptic, hapticEffect);
                hapticEffect = -1;
            }
            ffnx_warning("SDL gamepad: square haptics failed (%s), retrying with native vibration\n", vibrationError.c_str());
            useNativeRumble = true;
            return false;
        }
    }
    if (!rumbleFailureLogged)
    {
        ffnx_warning("SDL gamepad: vibration failed: %s\n", SDL_GetError());
        rumbleFailureLogged = true;
    }
    return false;
}

bool SDLGamepad::IsPressed(SDL_GamepadButton button) const
{
    if (sdlgamepad)
        return SDL_GetGamepadButton(sdlgamepad, button);
    if (!rawJoystick)
        return false;
    int index;
    switch (button)
    {
    case SDL_GAMEPAD_BUTTON_WEST:
        index = 0;
        break;
    case SDL_GAMEPAD_BUTTON_SOUTH:
        index = 1;
        break;
    case SDL_GAMEPAD_BUTTON_EAST:
        index = 2;
        break;
    case SDL_GAMEPAD_BUTTON_NORTH:
        index = 3;
        break;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        index = 4;
        break;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        index = 5;
        break;
    case SDL_GAMEPAD_BUTTON_BACK:
        index = 8;
        break;
    case SDL_GAMEPAD_BUTTON_START:
        index = 9;
        break;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK:
        index = 10;
        break;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
        index = 11;
        break;
    case SDL_GAMEPAD_BUTTON_GUIDE:
        index = 12;
        break;
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: {
        if (SDL_GetNumJoystickHats(rawJoystick) == 0)
            return false;
        Uint8 hat = SDL_GetJoystickHat(rawJoystick, 0);
        Uint8 direction = button == SDL_GAMEPAD_BUTTON_DPAD_UP ? SDL_HAT_UP : button == SDL_GAMEPAD_BUTTON_DPAD_DOWN ? SDL_HAT_DOWN : button == SDL_GAMEPAD_BUTTON_DPAD_LEFT ? SDL_HAT_LEFT : SDL_HAT_RIGHT;
        return ff8 ? hat == direction : (hat & direction) != 0;
    }
    default:
        return false;
    }
    return index < SDL_GetNumJoystickButtons(rawJoystick) && SDL_GetJoystickButton(rawJoystick, index);
}

bool SDLGamepad::IsIdle() const
{
    if (rawJoystick)
    {
        Uint8 hat = SDL_GetNumJoystickHats(rawJoystick) > 0 ? SDL_GetJoystickHat(rawJoystick, 0) : SDL_HAT_CENTERED;
        if (std::abs(leftStickX) > 0.5f || std::abs(leftStickY) > 0.5f || hat == SDL_HAT_UP || hat == SDL_HAT_DOWN || hat == SDL_HAT_LEFT || hat == SDL_HAT_RIGHT)
            return false;
        int count = std::min(SDL_GetNumJoystickButtons(rawJoystick), 13);
        for (int i = 0; i < count; ++i)
            if (SDL_GetJoystickButton(rawJoystick, i))
                return false;
        return true;
    }
    return !(leftStickY > 0.5f || IsPressed(SDL_GAMEPAD_BUTTON_DPAD_UP)) && !(leftStickY < -0.5f || IsPressed(SDL_GAMEPAD_BUTTON_DPAD_DOWN)) && !(leftStickX < -0.5f || IsPressed(SDL_GAMEPAD_BUTTON_DPAD_LEFT)) && !(leftStickX > 0.5f || IsPressed(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) && !IsPressed(SDL_GAMEPAD_BUTTON_WEST) && !IsPressed(SDL_GAMEPAD_BUTTON_SOUTH) && !IsPressed(SDL_GAMEPAD_BUTTON_EAST) && !IsPressed(SDL_GAMEPAD_BUTTON_NORTH) && !IsPressed(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) && !IsPressed(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) && !IsTriggerPressed(true) && !IsTriggerPressed(false) && !IsPressed(SDL_GAMEPAD_BUTTON_BACK) && !IsPressed(SDL_GAMEPAD_BUTTON_START) && !IsPressed(SDL_GAMEPAD_BUTTON_LEFT_STICK) && !IsPressed(SDL_GAMEPAD_BUTTON_RIGHT_STICK) && !IsPressed(SDL_GAMEPAD_BUTTON_GUIDE);
}
