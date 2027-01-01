/****************************************************************************/
//    Copyright (C) 2009 Aali132                                            //
//    Copyright (C) 2018 quantumpencil                                      //
//    Copyright (C) 2018 Maxime Bacoux                                      //
//    Copyright (C) 2020 myst6re                                            //
//    Copyright (C) 2020 Chris Rizzitello                                   //
//    Copyright (C) 2020 John Pritchard                                     //
//    Copyright (C) 2026 Julian Xhokaxhiu                                   //
//    Copyright (C) 2023 Cosmos                                             //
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

// We need to set WINVER and _WIN32_WINNT to Win10 in order for DISPLAYCONFIG_SDR_WHITE_LEVEL to be defined.
// Since the relevant functions have been defined since Win7, and we're only using a johnny-come-lately *parameter*,
// the SDR-white-level-for-HDR autodetection code should fail gracefully with a bad parameter error on older versions of Windows.
// In theory at least. (Not tested yet.)
// It does fail gracefully on Wine.
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00

#include <windows.h>
#include <vector>

#include "lighting.h"
#include "ff7/widescreen.h"
#include "ff7/defs.h"
#include "ff7/world/world.h"
#include "image/image.h"
#include "gl.h"
#include "log.h"
#include "cfg.h"
#include "utils.h"
#include "renderer.h"
#include "video/ntscj.h"

CMRC_DECLARE(FFNx);

Renderer newRenderer;
RendererCallbacks bgfxCallbacks;

// BGFX CALLBACKS
void RendererCallbacks::fatal(const char *_filePath, uint16_t _line, bgfx::Fatal::Enum _code, const char *_str)
{
    std::string error;

    switch (_code)
    {
    case bgfx::Fatal::Enum::DebugCheck:
        error = "Debug Check";
        break;
    case bgfx::Fatal::Enum::InvalidShader:
        error = "Invalid Shader";
        break;
    case bgfx::Fatal::Enum::UnableToInitialize:
        error = "Unable To Initialize";
        break;
    case bgfx::Fatal::Enum::UnableToCreateTexture:
        error = "Unable To Create Texture";
        break;
    case bgfx::Fatal::Enum::DeviceLost:
        error = "Device Lost";
        break;
    default:
        error = "Unknown";
        break;
    }

    ffnx_error("[%s] %s\n", error.c_str(), _str);
}

void RendererCallbacks::traceVargs(const char *_filePath, uint16_t _line, const char *_format, va_list _argList)
{
    if (renderer_debug)
    {
        char buffer[16 * 1024];

        va_list argListCopy;
        va_copy(argListCopy, _argList);
        vsnprintf(buffer, sizeof(buffer), _format, argListCopy);
        va_end(argListCopy);

        ffnx_trace("%s", buffer);
    }
}

uint32_t RendererCallbacks::cacheReadSize(uint64_t _id)
{
    // Return 0 if shader is not found.
    return 0;
}

bool RendererCallbacks::cacheRead(uint64_t _id, void *_data, uint32_t _size)
{
    // Shader is not found in cache, needs to be rebuilt.
    return false;
}

void RendererCallbacks::cacheWrite(uint64_t _id, const void *_data, uint32_t _size)
{
}

// PRIVATE

// Via https://stackoverflow.com/a/14375308
uint32_t Renderer::createBGRA(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    return ((b & 0xff) << 24) + ((g & 0xff) << 16) + ((r & 0xff) << 8) + (a & 0xff);
}

void Renderer::setCommonUniforms()
{
    internalState.VSFlags = {(float)internalState.bIsTLVertex, (float)internalState.blendMode, (float)internalState.bIsFBTexture, (float)internalState.bIsTexture};
    if (uniform_log)
        ffnx_trace("%s: VSFlags XYZW(isTLVertex %f, blendMode %f, isFBTexture %f, isTexture %f)\n", __func__, internalState.VSFlags[0], internalState.VSFlags[1], internalState.VSFlags[2], internalState.VSFlags[3]);

    internalState.FSAlphaFlags = {(float)internalState.alphaRef, (float)internalState.alphaFunc, (float)internalState.bDoAlphaTest, (float)internalState.bFBTextureColorKey};
    if (uniform_log)
        ffnx_trace("%s: FSAlphaFlags XYZW(inAlphaRef %f, inAlphaFunc %f, bDoAlphaTest %f, fbTextureColorKey %f)\n", __func__, internalState.FSAlphaFlags[0], internalState.FSAlphaFlags[1], internalState.FSAlphaFlags[2], internalState.FSAlphaFlags[3]);

    internalState.FSMiscFlags = {NULL, NULL, (float)internalState.bModulateAlpha, (float)internalState.bIsMovie};
    if (uniform_log)
        ffnx_trace("%s: FSMiscFlags XYZW(isMovieFullRange %f, isMovieYUV %f, modulateAlpha %f, isMovie %f)\n", __func__, internalState.FSMiscFlags[0], internalState.FSMiscFlags[1], internalState.FSMiscFlags[2], internalState.FSMiscFlags[3]);

    internalState.FSHDRFlags = {(float)internalState.bIsHDR, (float)hdr_max_nits, NULL, NULL};
    if (uniform_log)
        ffnx_trace("%s: FSHDRFlags XYZW(isHDR %f, monitorNits %f, bIsOverrideGamut %f, NULL)\n", __func__, internalState.FSHDRFlags[0], internalState.FSHDRFlags[1], internalState.FSHDRFlags[2]);

    internalState.WMFlags = {(float)internalState.sphericalWorldRate, (float)internalState.bIsFogEnabled, !ff8 && !enable_worldmap_external_mesh && current_state.psx_world ? (worldTerrainTextures.count(internalState.texHandlers[RendererTextureSlot::TEX_Y].idx) ? 2.0f : 1.0f) : 0.0f, !ff8 && !enable_worldmap_external_mesh ? (current_state.psx_world_radar ? 1.0f : (current_state.psx_world_meteor && !internalState.bIsExternalTexture ? 2.0f : 0.0f)) : 0.0f};
    if (uniform_log)
        ffnx_trace("%s: WMFlags XYZW(sphericalWorldRate %f, bIsFogEnabled %f, psxWorld %f, psxWorldOverlay %f)\n", __func__, internalState.WMFlags[0], internalState.WMFlags[1], internalState.WMFlags[2], internalState.WMFlags[3]);

    const float psxPixelScale = (ff7_psx_mode ? 1.0f : 2.0f) * scalingFactor;
    internalState.PSXWorldDither = {psxPixelScale, psxPixelScale, getCaps()->originBottomLeft ? static_cast<float>(framebufferHeight) : 0.0f, static_cast<float>(!ff8 && !enable_worldmap_external_mesh ? current_state.psx_world_dither : PSXWorldDitherMode::Off)};

    internalState.FSMovieFlags = {(float)internalState.bIsMovieColorMatrix, (float)internalState.bIsMovieColorGamut, (float)internalState.bIsMovieGammaType, (float)internalState.bIsMovieFullRange};
    if (uniform_log)
        ffnx_trace("%s: FSMovieFlags XYZW(color matrix %f, color gamut %f, gamma type %f, is full range %f)\n", __func__, internalState.FSMovieFlags[0], internalState.FSMovieFlags[1], internalState.FSMovieFlags[2], internalState.FSMovieFlags[3]);

    internalState.FSMoreMovieFlags = {(float)internalState.bChromaLocation, (float)internalState.bIsMovieRGB, internalState.bIsMovieRGB ? internalState.movieRGBScaleX : (internalState.movieYUV8 ? 1020.0f / 1023.0f : 65535.0f / (1023.0f * (internalState.movieP010 ? 64.0f : 1.0f))), internalState.bIsMovieRGB ? internalState.movieRGBScaleY : (internalState.movieYUV8 ? 256.0f : 1024.0f) * (internalState.movieUVInterleaved ? -1.0f : 1.0f)};
    if (uniform_log)
        ffnx_trace("%s: FSMoreMovieFlags XYZW(chroma location %f, reserved %f, reserved %f, reserved %f)\n", __func__, internalState.FSMoreMovieFlags[0], internalState.FSMoreMovieFlags[1], internalState.FSMoreMovieFlags[2], internalState.FSMoreMovieFlags[3]);

    internalState.gameLightingFlags[0] = (float)game_lighting;
    internalState.gameLightingFlags[1] = !ff8 && current_state.psx_field_facial ? 1.0f : 0.0f;
    if (uniform_log)
        ffnx_trace("%s: gameLightingFlags XYZW(game_lighting %f, psxFieldFacial %f, useGameLighting %f, psxGameMaterial %f)\n", __func__, internalState.gameLightingFlags[0], internalState.gameLightingFlags[1], internalState.gameLightingFlags[2], internalState.gameLightingFlags[3]);

    setUniform(RendererUniform::FS_ALPHA_FLAGS, internalState.FSAlphaFlags.data());
    setUniform(RendererUniform::FS_MISC_FLAGS, internalState.FSMiscFlags.data());
    setUniform(RendererUniform::FS_HDR_FLAGS, internalState.FSHDRFlags.data());
    setTextureFlagsUniforms();
    setUniform(RendererUniform::FS_MOVIE_FLAGS, internalState.FSMovieFlags.data());
    setUniform(RendererUniform::FS_MORE_MOVIE_FLAGS, internalState.FSMoreMovieFlags.data());
    setUniform(RendererUniform::WM_FLAGS, internalState.WMFlags.data());
    setUniform(RendererUniform::PSX_WORLD_DITHER, internalState.PSXWorldDither.data());
    setUniform(RendererUniform::TIME_COLOR, internalState.TimeColor.data());
    setUniform(RendererUniform::TIME_DATA, internalState.TimeData.data());

    setUniform(RendererUniform::D3D_VIEWPORT, internalState.d3dViewMatrix);
    setUniform(RendererUniform::D3D_PROJECTION, internalState.d3dProjectionMatrix);
    setUniform(RendererUniform::WORLD_VIEW, internalState.worldViewMatrix);
    setUniform(RendererUniform::NORMAL_MATRIX, internalState.normalMatrix);
    setUniform(RendererUniform::VIEW_MATRIX, internalState.viewMatrix);
    setUniform(RendererUniform::INV_VIEW_MATRIX, internalState.invViewMatrix);

    setUniform(RendererUniform::GAME_LIGHTING_FLAGS, internalState.gameLightingFlags.data());
    setUniform(RendererUniform::GAME_GLOBAL_LIGHT_COLOR, internalState.gameGlobalLightColor);
    setUniform(RendererUniform::GAME_LIGHT_COLOR1, internalState.gameLightColor1);
    setUniform(RendererUniform::GAME_LIGHT_COLOR2, internalState.gameLightColor2);
    setUniform(RendererUniform::GAME_LIGHT_COLOR3, internalState.gameLightColor3);
    setUniform(RendererUniform::GAME_LIGHT_DIR1, internalState.gameLightDir1);
    setUniform(RendererUniform::GAME_LIGHT_DIR2, internalState.gameLightDir2);
    setUniform(RendererUniform::GAME_LIGHT_DIR3, internalState.gameLightDir3);
    setUniform(RendererUniform::GAME_SCRIPTED_LIGHT_COLOR, internalState.gameScriptedLightColor);
    setUniform(RendererUniform::KAWAI_COLOR_OFFSET, internalState.kawaiColorOffset.data());
}

void Renderer::setTextureFlagsUniforms()
{
    // isTexture
    internalState.VSFlags[3] = (float)internalState.bIsTexture;
    setUniform(RendererUniform::VS_FLAGS, internalState.VSFlags.data());

    const bool replacementTex = !ff8 && current_state.texture_set && ff7_is_replacement_texture(reinterpret_cast<const ff7_texture_set *>(current_state.texture_set)->tex_header);
    // Bit 0 identifies an external image; bit 1 identifies a direct-file native TEX replacement.
    const uint32_t textureOrigin = (internalState.bIsExternalTexture ? 1u : 0u) | (replacementTex ? 2u : 0u);
    internalState.FSTexFlags = {(float)(internalState.texHandlers[RendererTextureSlot::TEX_NML].idx != bgfx::kInvalidHandle), (float)(internalState.texHandlers[RendererTextureSlot::TEX_PBR].idx != bgfx::kInvalidHandle), (float)(specularIblTexture.idx != bgfx::kInvalidHandle && diffuseIblTexture.idx != bgfx::kInvalidHandle && envBrdfTexture.idx != bgfx::kInvalidHandle), (float)textureOrigin};
    if (uniform_log)
        ffnx_trace("%s: FSTexFlags XYZW(isNmlTextureLoaded %f, isPbrTextureLoaded %f, isIblTextureLoaded %f, textureOriginBits %f)\n", __func__, internalState.FSTexFlags[0], internalState.FSTexFlags[1], internalState.FSTexFlags[2], internalState.FSTexFlags[3]);

    setUniform(RendererUniform::FS_TEX_FLAGS, internalState.FSTexFlags.data());
}

void Renderer::setLightingUniforms()
{
    auto lightingState = lighting.getLightingState();

    setUniform(RendererUniform::LIGHTING_SETTINGS, lightingState.lightingSettings);
    setUniform(RendererUniform::LIGHT_DIR_DATA, lightingState.lightDirData);
    setUniform(RendererUniform::LIGHT_DATA, lightingState.lightData);
    setUniform(RendererUniform::AMBIENT_LIGHT_DATA, lightingState.ambientLightData);
    setUniform(RendererUniform::SHADOW_DATA, lightingState.shadowData);
    setUniform(RendererUniform::FIELD_SHADOW_DATA, lightingState.fieldShadowData);
    setUniform(RendererUniform::MATERIAL_DATA, lightingState.materialData);
    setUniform(RendererUniform::MATERIAL_SCALE_DATA, lightingState.materialScaleData);
    setUniform(RendererUniform::LIGHTING_DEBUG_DATA, lightingState.lightingDebugData);
    setUniform(RendererUniform::IBL_DATA, lightingState.iblData);

    setUniform(RendererUniform::LIGHT_VIEW_PROJ_MATRIX, lightingState.lightViewProjMatrix);
    setUniform(RendererUniform::LIGHT_VIEW_PROJ_TEX_MATRIX, lightingState.lightViewProjTexMatrix);
    setUniform(RendererUniform::LIGHT_INV_VIEW_PROJ_TEX_MATRIX, lightingState.lightInvViewProjTexMatrix);
}

bgfx::RendererType::Enum Renderer::getUserChosenRenderer()
{
    bgfx::RendererType::Enum ret;

    switch (renderer_backend)
    {
    case RENDERER_BACKEND_AUTO:
        if (isMacOSLauncher())
            ret = bgfx::RendererType::Vulkan;
        else
            ret = bgfx::RendererType::Count;
        break;
    case RENDERER_BACKEND_OPENGL:
        ret = bgfx::RendererType::OpenGL;
        break;
    case RENDERER_BACKEND_DIRECT3D11:
        ret = bgfx::RendererType::Direct3D11;
        break;
    case RENDERER_BACKEND_DIRECT3D12:
        ret = bgfx::RendererType::Direct3D12;
        break;
    case RENDERER_BACKEND_VULKAN:
        ret = bgfx::RendererType::Vulkan;
        break;
    default:
        ret = bgfx::RendererType::Noop;
        break;
    }

    return ret;
}

void Renderer::updateRendererShaderPaths()
{
    std::string shaderSuffix;

    switch (getCaps()->rendererType)
    {
    case bgfx::RendererType::OpenGL:
        currentRenderer = "OpenGL";
        shaderSuffix = ".gl";
        break;
    case bgfx::RendererType::Direct3D11:
        currentRenderer = "Direct3D11";
        shaderSuffix = ".d3d11";
        break;
    case bgfx::RendererType::Direct3D12:
        currentRenderer = "Direct3D12";
        shaderSuffix = ".d3d12";
        break;
    case bgfx::RendererType::Vulkan:
        currentRenderer = "Vulkan";
        shaderSuffix = ".vk";
        break;
    }

    vertexPathFlat += ".flat" + shaderSuffix + ".vert";
    fragmentPathFlat += ".flat" + shaderSuffix + ".frag";
    vertexPathSmooth += ".smooth" + shaderSuffix + ".vert";
    fragmentPathSmooth += ".smooth" + shaderSuffix + ".frag";
    vertexPostPath += ".smooth" + shaderSuffix + ".vert";
    fragmentPostPath += ".smooth" + shaderSuffix + ".frag";
    vertexPostNTSCJPath += ".smooth" + shaderSuffix + ".vert";
    fragmentPostNTSCJPath += ".smooth" + shaderSuffix + ".frag";
    vertexOverlayPath += ".smooth" + shaderSuffix + ".vert";
    fragmentOverlayPath += ".smooth" + shaderSuffix + ".frag";
    vertexLightingPathFlat += ".flat" + shaderSuffix + ".vert";
    fragmentLightingPathFlat += ".flat" + shaderSuffix + ".frag";
    vertexLightingPathSmooth += ".smooth" + shaderSuffix + ".vert";
    fragmentLightingPathSmooth += ".smooth" + shaderSuffix + ".frag";
    vertexShadowMapPath += ".smooth" + shaderSuffix + ".vert";
    fragmentShadowMapPath += ".smooth" + shaderSuffix + ".frag";
    vertexSkinnedPath += ".smooth" + shaderSuffix + ".vert";
    vertexLightingSkinnedPath += ".smooth" + shaderSuffix + ".vert";
    vertexShadowMapSkinnedPath += ".smooth" + shaderSuffix + ".vert";
    vertexFieldShadowPath += ".smooth" + shaderSuffix + ".vert";
    fragmentFieldShadowPath += ".smooth" + shaderSuffix + ".frag";
    vertexBlitPath += ".flat" + shaderSuffix + ".vert";
    fragmentBlitPath += ".flat" + shaderSuffix + ".frag";
    vertexYUVMoviePath += ".smooth" + shaderSuffix + ".vert";
    fragmentYUVMoviePath += ".smooth" + shaderSuffix + ".frag";
    vertexYUVMovieTrueColorPath += ".smooth" + shaderSuffix + ".vert";
    fragmentYUVMovieTrueColorPath += ".smooth" + shaderSuffix + ".frag";
}

// Skinned counterpart of a 3D program (smooth shaded: external meshes have real normals, so there is no flat
// variant); any other program is returned unchanged
Renderer::RendererProgram Renderer::getSkinnedProgram(RendererProgram program)
{
    switch (program)
    {
    case RendererProgram::FLAT:
    case RendererProgram::SMOOTH:
        return RendererProgram::SKINNED_SMOOTH;
    case RendererProgram::LIGHTING_FLAT:
    case RendererProgram::LIGHTING_SMOOTH:
        return RendererProgram::LIGHTING_SKINNED_SMOOTH;
    default:
        return program;
    }
}

// Via https://dev.to/pperon/hello-bgfx-4dka
bgfx::ShaderHandle Renderer::getShader(const char *filePath)
{
    bgfx::ShaderHandle handle = BGFX_INVALID_HANDLE;
    char _fullpath[MAX_PATH];

    _snprintf(_fullpath, sizeof(_fullpath), "%s/%s", basedir, filePath);

    FILE *file = fopen(_fullpath, "rb");

    if (file == NULL)
    {
        char tmp[1024]{0};

        sprintf(tmp, "Oops! Something very bad happened.\n\nCould not find shader file:\n%s\n\nMake sure all the provided files are installed correctly.", filePath);

        MessageBoxA(gameHwnd, tmp, "Error", MB_ICONERROR | MB_OK);

        exit(1);
    }

    fseek(file, 0, SEEK_END);
    long fileSize = ftell(file);
    fseek(file, 0, SEEK_SET);

    const bgfx::Memory *mem = bgfx::alloc(fileSize);
    fread(mem->data, 1, fileSize, file);
    fclose(file);

    handle = bgfx::createShader(mem);

    if (bgfx::isValid(handle))
    {
        bgfx::setName(handle, filePath);
    }

    return handle;
}

bgfx::UniformHandle Renderer::createUniform(std::string uniformName, bgfx::UniformType::Enum uniformType, uint16_t arraySize)
{
    bgfx::UniformHandle handle;
    handle = bgfx::createUniform(uniformName.c_str(), uniformType, arraySize);
    return handle;
}

bgfx::UniformHandle Renderer::setUniform(RendererUniform uniform, const void *uniformValue, int arraySize)
{
    bgfx::UniformHandle handle = bgfxUniformHandles[uniform];

    if (bgfx::isValid(handle))
    {
        bgfx::setUniform(handle, uniformValue, arraySize);
    }

    return handle;
}

void Renderer::destroyUniforms()
{
    for (const auto &handle : bgfxUniformHandles)
    {
        if (bgfx::isValid(handle))
            bgfx::destroy(handle);
    }
}

void Renderer::destroyAll()
{
    destroyUniforms();

    if (bgfx::isValid(fallbackTexture))
    {
        bgfx::destroy(fallbackTexture);
        fallbackTexture = BGFX_INVALID_HANDLE;
    }

    for (auto &handle : internalState.texHandlers)
    {
        if (bgfx::isValid(handle))
            bgfx::destroy(handle);
    }

    bgfx::destroy(vertexBufferHandle);

    bgfx::destroy(indexBufferHandle);

    bgfx::destroy(backendFrameBuffer);

    bgfx::destroy(shadowMapFrameBuffer);

    for (auto &handle : backendProgramHandles)
    {
        if (bgfx::isValid(handle))
            bgfx::destroy(handle);
    }

    overlay.destroy();
};

void Renderer::resetState()
{
    setBackgroundColor();

    doAlphaTest();
    doDepthTest();
    doDepthWrite();
    doScissorTest();
    setCullMode();
    setBlendMode();
    setAlphaRef();
    setInterpolationQualifier();
    isTLVertex();
    isFullRange();
    isFBTexture();
    isTexture();
    doModulateAlpha();
    doTextureFiltering();
    isExternalTexture();
    isSmoothSkinning();
    setColorMatrix();
    setColorGamut();
    setOverallColorGamut(ntscj_get_overall_color_gamut());
    setGammaType();
    setChromaLocationType();
    setGameLightData();

    doMirrorTextureWrap();
    setSphericalWorldRate();
    setFogEnabled();

    resetViewMatrixFlag();
};

void Renderer::renderFrame()
{
    bgfx::TextureHandle frameTexture = bgfx::getTexture(backendFrameBuffer);
    const uint16_t displayWidth = framebufferDisplayWidth ? framebufferDisplayWidth * scalingFactor : framebufferWidth;
    float rightU = static_cast<float>(displayWidth) / getFramebufferTextureWidth();
    float heightV = framebufferPresentation.sourceHeight;
    const float displayY = framebufferPresentation.sourceY;
    float topV = getCaps()->originBottomLeft ? 1.0f - displayY : displayY;
    float bottomV = getCaps()->originBottomLeft ? topV - heightV : topV + heightV;

    // Do staged down-sampling for high-quality super-sampling
    if (!downsampleTargets.empty())
    {
        const float fullWidth = widescreen_enabled ? wide_game_width : game_width;
        const float fullHeight = widescreen_enabled ? wide_game_height : game_height;
        struct nvertex downsampleVertices[] = {
            {0.0f, 0.0f, 1.0f, 1.0f, 0xff000000, 0, 0.0f, topV},
            {0.0f, fullHeight, 1.0f, 1.0f, 0xff000000, 0, 0.0f, bottomV},
            {fullWidth, 0.0f, 1.0f, 1.0f, 0xff000000, 0, rightU, topV},
            {fullWidth, fullHeight, 1.0f, 1.0f, 0xff000000, 0, rightU, bottomV},
        };
        WORD downsampleIndices[] = {0, 1, 2, 1, 3, 2};

        backendProgram = RendererProgram::BLIT;
        setCullMode(RendererCullMode::DISABLED);
        setBlendMode(RendererBlendMode::BLEND_DISABLED);
        doDepthTest(false);
        doDepthWrite(false);
        setPrimitiveType(RendererPrimitiveType::PT_TRIANGLES);

        for (const DownsampleTarget &target : downsampleTargets)
        {
            backendViewId++;
            setClearFlags(false, false);
            useTexture(frameTexture.idx);
            bgfx::setTexture(RendererTextureSlot::TEX_Y, bgfxTexUniformHandles[RendererTextureSlot::TEX_Y], frameTexture, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_MIN_ANISOTROPIC | BGFX_SAMPLER_MAG_ANISOTROPIC);
            bindVertexBuffer(downsampleVertices, 0, 4);
            bindIndexBuffer(downsampleIndices, 6);
            draw(false, true, false, target.frameBuffer, target.width, target.height);
            frameTexture = bgfx::getTexture(target.frameBuffer);
            downsampleVertices[2].u = downsampleVertices[3].u = 1.0f;
            topV = getCaps()->originBottomLeft ? 1.0f : 0.0f;
            bottomV = getCaps()->originBottomLeft ? 0.0f : 1.0f;
            downsampleVertices[0].v = downsampleVertices[2].v = topV;
            downsampleVertices[1].v = downsampleVertices[3].v = bottomV;
        }
        rightU = 1.0f;
        heightV = 1.0f;
    }

    /*  y0    y2
     x0 +-----+ x2
        |    /|
        |   / |
        |  /  |
        | /   |
        |/    |
     x1 +-----+ x3
        y1    y3
    */

    // 0
    float x0 = framebufferVertexOffsetX;
    if (aspect_ratio == AR_STRETCH)
        x0 = 0.0f;
    float y0 = aspect_ratio == AR_STRETCH ? 0.0f : float(game_height) * (window_size_y - viewHeight) / (2.0f * window_size_y);
    float u0 = 0.0f;
    float v0 = topV;
    // 1
    float x1 = x0;
    float y1 = game_height - y0;
    const float destinationHeight = y1 - y0;
    y0 += destinationHeight * framebufferPresentation.topInset;
    y1 -= destinationHeight * framebufferPresentation.bottomInset;
    float u1 = u0;
    float v1 = bottomV;
    // 2
    float x2 = x0 + framebufferVertexWidth;
    if (aspect_ratio == AR_STRETCH)
        x2 = x0 + game_width;
    float y2 = y0;
    float u2 = rightU;
    float v2 = v0;
    // 3
    float x3 = x2;
    float y3 = y1;
    float u3 = u2;
    float v3 = v1;

    struct nvertex vertices[] = {
        {x0, y0, 1.0f, 1.0f, 0xff000000, 0, u0, v0},
        {x1, y1, 1.0f, 1.0f, 0xff000000, 0, u1, v1},
        {x2, y2, 1.0f, 1.0f, 0xff000000, 0, u2, v2},
        {x3, y3, 1.0f, 1.0f, 0xff000000, 0, u3, v3},
    };
    WORD indices[] = {0, 1, 2, 1, 3, 2};

    setPostprocessingBackend();
    backendViewId++;
    {
        useTexture(frameTexture.idx);

        setClearFlags(true, true);

        bindVertexBuffer(vertices, 0, 4);
        bindIndexBuffer(indices, 6);

        setBlendMode(RendererBlendMode::BLEND_DISABLED);
        setPrimitiveType();

        float postprocessingUV[4]{};
        if (stableFramebufferSampling)
        {
            const float projectionWidth = widescreen_enabled ? wide_game_width : game_width;
            const float projectionHeight = widescreen_enabled ? wide_game_height : game_height;
            const float heightScale = heightV * projectionHeight / (y1 - y0);
            const float heightOffset = heightV * y0 / (y1 - y0);
            postprocessingUV[0] = rightU * projectionWidth / ((x2 - x0) * window_size_x);
            postprocessingUV[1] = heightScale / window_size_y;
            postprocessingUV[2] = -rightU * x0 / (x2 - x0);
            postprocessingUV[3] = getCaps()->originBottomLeft ? topV - heightScale + heightOffset : topV - heightOffset;
        }
        setUniform(RendererUniform::POSTPROCESSING_UV, postprocessingUV);

        draw();

        setBlendMode();
    }
};

void Renderer::printMatrix(const char *name, float *mat)
{
    ffnx_trace("%s: 0 [%f, %f, %f, %f]\n", name, mat[0], mat[1], mat[2], mat[3]);
    ffnx_trace("%s: 1 [%f, %f, %f, %f]\n", name, mat[4], mat[5], mat[6], mat[7]);
    ffnx_trace("%s: 2 [%f, %f, %f, %f]\n", name, mat[8], mat[9], mat[10], mat[11]);
    ffnx_trace("%s: 3 [%f, %f, %f, %f]\n", name, mat[12], mat[13], mat[14], mat[15]);
};

bool Renderer::doesItFitInMemory(size_t size)
{
    if (size <= 0)
        ffnx_glitch("Unexpected texture size while checking if it fits in memory.\n");

    // We need to check this value as much as in real time as possible, to avoid possible crashes
    GlobalMemoryStatusEx(&last_ram_state);

    return size < last_ram_state.ullAvailVirtual;
}

void Renderer::recalcInternals()
{
    scalingFactor = ff7_psx_mode ? 1 : internal_resolution_scale;

    viewWidth = window_size_x;
    viewHeight = window_size_y;

    // aspect correction
    switch (aspect_ratio)
    {
    case AR_ORIGINAL:
        if (viewWidth * 3 != viewHeight * 4)
        {
            if (viewHeight * 4 > viewWidth * 3)
            {
                viewOffsetY = viewHeight - (viewWidth * 3) / 4;
                viewHeight = (viewWidth * 3) / 4;

                y_offset = viewOffsetY;
            }
            else if (viewWidth * 3 > viewHeight * 4)
            {
                viewOffsetX = (viewWidth - (viewHeight * 4) / 3) / 2;
                viewWidth = (viewHeight * 4) / 3;

                x_offset = viewOffsetX;
            }
        }
        break;
    case AR_WIDESCREEN_16X9:
        if (viewWidth * 9 != viewHeight * 16)
        {
            if (viewHeight * 16 > viewWidth * 9)
            {
                viewOffsetY = viewHeight - (viewWidth * 9) / 16;
                viewHeight = (viewWidth * 9) / 16;

                y_offset = viewOffsetY;
            }
            else if (viewWidth * 9 > viewHeight * 16)
            {
                viewOffsetX = (viewWidth - (viewHeight * 16) / 9) / 2;
                viewWidth = (viewHeight * 16) / 9;

                x_offset = viewOffsetX;
            }
        }
        break;
    case AR_WIDESCREEN_16X10:
        if (viewWidth * 10 != viewHeight * 16)
        {
            if (viewHeight * 16 > viewWidth * 10)
            {
                viewOffsetY = viewHeight - (viewWidth * 10) / 16;
                viewHeight = (viewWidth * 10) / 16;

                y_offset = viewOffsetY;
            }
            else if (viewWidth * 10 > viewHeight * 16)
            {
                viewOffsetX = (viewWidth - (viewHeight * 16) / 10) / 2;
                viewWidth = (viewHeight * 16) / 10;

                x_offset = viewOffsetX;
            }
        }
        break;
    }

    // If internal_resolution_scale from settings is less than one, calculate the closest fit for the output resolution, otherwise use the value directly
    if (!ff7_psx_mode && internal_resolution_scale < 1)
    {
        long scaleW = ::round(viewWidth / (float)game_width);
        long scaleH = ::round(viewHeight / (float)game_height);

        if (scaleH > scaleW)
            scaleW = scaleH;
        if (scaleW > internal_resolution_scale)
            scalingFactor = scaleW;
        if (scalingFactor < 1)
            scalingFactor = 1;
    }

    // Use the set or calculated scaling factor to determine the width and height of the framebuffer according to the original resolution
    if (widescreen_enabled)
    {
        framebufferWidth = wide_game_width * scalingFactor;
        framebufferHeight = wide_game_height * scalingFactor;

        framebufferVertexWidth = (viewWidth * wide_game_width) / window_size_x;
        framebufferVertexOffsetX = (wide_game_width - framebufferVertexWidth) / 2;
    }
    else
    {
        framebufferWidth = game_width * scalingFactor;
        framebufferHeight = game_height * scalingFactor;

        framebufferVertexWidth = (viewWidth * game_width) / window_size_x;
        framebufferVertexOffsetX = (game_width - framebufferVertexWidth) / 2;
    }

    // Let the user know about chosen resolutions
    if (widescreen_enabled)
        ffnx_info("Original resolution %ix%i, Scaling factor %ix, Internal resolution %ix%i, Output resolution %ix%i\n", wide_game_width, wide_game_height, scalingFactor, framebufferWidth, framebufferHeight, window_size_x, window_size_y);
    else
        ffnx_info("Original resolution %ix%i, Scaling factor %ix, Internal resolution %ix%i, Output resolution %ix%i\n", game_width, game_height, scalingFactor, framebufferWidth, framebufferHeight, window_size_x, window_size_y);
}

void Renderer::updateDebugTextScale()
{
    debugTextScale = static_cast<uint8_t>(std::clamp((viewHeight + 240) / 480, 1, 4));
    bgfx::setDebug(debugFlags, BGFX_INVALID_HANDLE, debugTextScale);
    bgfx::dbgTextClear();
}

void Renderer::calcBackendProjMatrix()
{
    // Used by the game
    bx::mtxOrtho(internalState.backendProjMatrix, widescreen_enabled ? wide_viewport_x : 0.0f, widescreen_enabled ? wide_viewport_width + wide_viewport_x : getGameViewportWidth(), widescreen_enabled ? wide_game_height : game_height, 0.0f, getCaps()->homogeneousDepth ? -1.0f : 0.0f, 1.0f, 0.0, getCaps()->homogeneousDepth);

    // Used by postprocessing ( rendering the game framebuffer on screen)
    bx::mtxOrtho(internalState.postprocessingProjMatrix, 0.0f, widescreen_enabled ? wide_game_width : game_width, widescreen_enabled ? wide_game_height : game_height, 0.0f, getCaps()->homogeneousDepth ? -1.0f : 0.0f, 1.0f, 0.0, getCaps()->homogeneousDepth);
}

void Renderer::prepareFramebuffer()
{
    // If already existing, destroy
    if (bgfx::isValid(backendFrameBuffer))
        bgfx::destroy(backendFrameBuffer);

    for (const DownsampleTarget &target : downsampleTargets)
    {
        if (bgfx::isValid(target.frameBuffer))
            bgfx::destroy(target.frameBuffer);
    }
    downsampleTargets.clear();

    uint64_t fbFlags = BGFX_TEXTURE_RT;

    if (enable_antialiasing > 0)
    {
        if (enable_antialiasing <= 2)
            fbFlags = BGFX_TEXTURE_RT_MSAA_X2;
        else if (enable_antialiasing <= 4)
            fbFlags = BGFX_TEXTURE_RT_MSAA_X4;
        else if (enable_antialiasing <= 8)
            fbFlags = BGFX_TEXTURE_RT_MSAA_X8;
        else if (enable_antialiasing <= 16)
            fbFlags = BGFX_TEXTURE_RT_MSAA_X16;
    }

    const uint16_t textureWidth = getFramebufferTextureWidth();
    backendFrameBufferRT[0] = bgfx::createTexture2D(textureWidth, framebufferHeight, false, 1, internalState.bIsHDR ? bgfx::TextureFormat::RGB10A2 : bgfx::TextureFormat::RGBA16, fbFlags | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);

    backendFrameBufferRT[1] = bgfx::createTexture2D(textureWidth, framebufferHeight, false, 1, bgfx::TextureFormat::D32F, fbFlags | BGFX_TEXTURE_RT_WRITE_ONLY);

    backendFrameBuffer = bgfx::createFrameBuffer(backendFrameBufferRT.size(), backendFrameBufferRT.data(), true);

    uint16_t sourceWidth = framebufferWidth;
    uint16_t sourceHeight = framebufferHeight;
    while (viewWidth != 0 && viewHeight != 0 && (sourceWidth > static_cast<uint32_t>(viewWidth) * 2 || sourceHeight > static_cast<uint32_t>(viewHeight) * 2))
    {
        const uint16_t targetWidth = sourceWidth > static_cast<uint32_t>(viewWidth) * 2 ? static_cast<uint16_t>(std::max<uint32_t>(static_cast<uint32_t>(viewWidth) * 2, (sourceWidth + 1) / 2)) : sourceWidth;
        const uint16_t targetHeight = sourceHeight > static_cast<uint32_t>(viewHeight) * 2 ? static_cast<uint16_t>(std::max<uint32_t>(static_cast<uint32_t>(viewHeight) * 2, (sourceHeight + 1) / 2)) : sourceHeight;

        bgfx::TextureHandle texture = bgfx::createTexture2D(targetWidth, targetHeight, false, 1, internalState.bIsHDR ? bgfx::TextureFormat::RGB10A2 : bgfx::TextureFormat::RGBA16, BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        DownsampleTarget target;
        target.frameBuffer = bgfx::createFrameBuffer(1, &texture, true);
        target.width = targetWidth;
        target.height = targetHeight;
        downsampleTargets.push_back(target);

        sourceWidth = targetWidth;
        sourceHeight = targetHeight;
    }
}

void Renderer::bindTextures()
{
    if (!internalState.bTexturesBound)
    {
        for (uint32_t idx = RendererTextureSlot::TEX_Y; idx < RendererTextureSlot::COUNT; idx++)
        {
            bgfx::TextureHandle handle = internalState.texHandlers[idx];

            if (idx == RendererTextureSlot::TEX_Y && !internalState.bIsTexture && !bgfx::isValid(handle))
            {
                handle = fallbackTexture;
            }

            if (bgfx::isValid(handle))
            {
                uint32_t flags = 0;

                switch (idx)
                {
                case RendererTextureSlot::TEX_Y:
                case RendererTextureSlot::TEX_U:
                case RendererTextureSlot::TEX_V:
                    if (!internalState.bIsMovie && idx > RendererTextureSlot::TEX_Y)
                        handle = BGFX_INVALID_HANDLE;

                    if ((backendProgram == RendererProgram::POSTPROCESSING) || (backendProgram == RendererProgram::POSTPROCESSING_NTSCJ))
                    {
                        flags = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_W_CLAMP;
                        flags |= ff7_psx_mode ? BGFX_SAMPLER_POINT : BGFX_SAMPLER_MIN_ANISOTROPIC | BGFX_SAMPLER_MAG_ANISOTROPIC;
                    }
                    else
                    {
                        if (internalState.bDoMirrorTextureWrap)
                            flags |= BGFX_SAMPLER_U_MIRROR | BGFX_SAMPLER_V_MIRROR | BGFX_SAMPLER_W_CLAMP;

                        if (internalState.bIsMovie || internalState.bIsFBTexture)
                            flags |= BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_W_CLAMP;

                        // we always need chroma interpolation for YUV420 movies
                        if (internalState.bIsMovie && (idx > RendererTextureSlot::TEX_Y))
                        {
                            flags = BGFX_SAMPLER_MIN_ANISOTROPIC | BGFX_SAMPLER_MAG_ANISOTROPIC;
                        }
                        else if (idx == RendererTextureSlot::TEX_Y && worldTerrainTextures.count(handle.idx))
                        {
                            if (ff7_psx_mode)
                                flags |= BGFX_SAMPLER_POINT;
                            else if (enable_anisotropic)
                                flags |= BGFX_SAMPLER_MIN_ANISOTROPIC;
                            if (!ff7_psx_mode && !internalState.bDoTextureFiltering)
                                flags |= BGFX_SAMPLER_MAG_POINT;
                        }
                        else if (!internalState.bDoTextureFiltering)
                            flags |= BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT | BGFX_SAMPLER_MIP_POINT;
                    }
                    break;
                case RendererTextureSlot::TEX_S:
                case RendererTextureSlot::TEX_D:
                    // Specially handled, move on
                    continue;
                case RendererTextureSlot::TEX_G_LUT:
                    flags |= BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_W_CLAMP;
                    break;
                default:
                    break;
                }

                if (flags == 0)
                    flags = UINT32_MAX;

                bgfx::setTexture(idx, bgfxTexUniformHandles[idx], handle, flags);
            }
        }

        internalState.bTexturesBound = true;
    }
}

// PUBLIC

void Renderer::init()
{
    recalcInternals();

    // Init renderer
    bgfxInit.type = getUserChosenRenderer();
    bgfxInit.swapChain.nwh = gameHwnd;
    bgfxInit.swapChain.width = window_size_x;
    bgfxInit.swapChain.height = window_size_y;

    if (enable_anisotropic)
        bgfxInit.reset |= BGFX_RESET_MAXANISOTROPY;

    if (enable_vsync)
        bgfxInit.reset |= BGFX_RESET_VSYNC;

    bgfxInit.debug = renderer_debug;
    bgfxInit.videoDecode = true;
    bgfxInit.callback = &bgfxCallbacks;

    if (!bgfx::init(bgfxInit))
        exit(1);

    // If HDR support is present, make use of it
    if (getCaps()->supported & BGFX_CAPS_HDR10)
    {
        const bool detectWhiteLevel = hdr_max_nits <= 0;
        if (detectWhiteLevel)
            ffnx_info("Attempting to autodetect SDR white level for HDR...\n");

        {
            // The goal here is to autodetect "the brightness level that SDR 'white' is rendered at within an HDR monitor."
            // See: https://www.pyromuffin.com/2018/07/how-to-do-nothing-in-hdr.html
            // See also: https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-displayconfig_sdr_white_level
            // Autodetection may fail on some monitor models.
            // Older Windows and Wine versions may not implement the required display queries.

            MONITORINFOEXW monitorInfo = {};
            monitorInfo.cbSize = sizeof(monitorInfo);
            HMONITOR monitor = MonitorFromWindow(gameHwnd, MONITOR_DEFAULTTONEAREST);
            const bool gotMonitorInfo = monitor && GetMonitorInfoW(monitor, reinterpret_cast<MONITORINFO *>(&monitorInfo));
            if (!gotMonitorInfo)
                ffnx_info("Cannot identify the game window's monitor for HDR detection.\n");

            // Enumerate the DISPLAYCONFIG_PATH_INFO for the game window's monitor.
            // Code borrowed from Microsoft's example: https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-querydisplayconfig#examples
            std::vector<DISPLAYCONFIG_PATH_INFO> paths;
            std::vector<DISPLAYCONFIG_MODE_INFO> modes;
            UINT32 flags = QDC_ONLY_ACTIVE_PATHS; // | QDC_VIRTUAL_MODE_AWARE; // MS's example is wrong. Causes bad param error on WINE. See: https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdisplayconfigbuffersizes
            LONG monresult = ERROR_SUCCESS;
            bool gotbuffersizes = false;
            bool usedefaultnits = true;
            bool matchedSdr = false;
            bool matchedPossibleHdr = false;
            HMODULE ntdll = GetModuleHandleA("ntdll.dll");
            const bool isWine = ntdll && GetProcAddress(ntdll, "wine_get_version");
            while (gotMonitorInfo)
            {
                // Determine how many path and mode structures to allocate
                UINT32 pathCount, modeCount;
                monresult = GetDisplayConfigBufferSizes(flags, &pathCount, &modeCount);

                if (monresult != ERROR_SUCCESS)
                {
                    if (trace_all || trace_renderer)
                        ffnx_trace("Renderer::init(): Autodetection of SDR white level for HDR failed. Cannot enumerate monitors. GetDisplayConfigBufferSizes() failed with error code %i.\n", monresult);
                    break;
                }
                gotbuffersizes = true;

                // Allocate the path and mode arrays
                paths.resize(pathCount);
                modes.resize(modeCount);

                // Get all active paths and their modes
                monresult = QueryDisplayConfig(flags, &pathCount, paths.data(), &modeCount, modes.data(), nullptr);

                if (monresult == ERROR_INSUFFICIENT_BUFFER)
                    continue;

                if (monresult == ERROR_SUCCESS)
                    paths.resize(pathCount);
                break;
            }

            if (monresult != ERROR_SUCCESS)
            {
                if (gotbuffersizes)
                {
                    if (trace_all || trace_renderer)
                        ffnx_trace("Renderer::init(): Autodetection of SDR white level for HDR failed. Cannot enumerate monitors. QueryDisplayConfig() failed with error code %i.\n", monresult);
                }
            }
            else if (gotMonitorInfo)
            {
                // Match the monitor's GDI device name to the display path's source.
                int pathidx = -1;
                bool matchedMonitor = false;
                for (auto &path : paths)
                {
                    pathidx++;

                    DISPLAYCONFIG_SOURCE_DEVICE_NAME sourceName = {};
                    sourceName.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
                    sourceName.header.id = path.sourceInfo.id;
                    sourceName.header.adapterId = path.sourceInfo.adapterId;
                    sourceName.header.size = sizeof(sourceName);
                    monresult = DisplayConfigGetDeviceInfo(&sourceName.header);
                    if (monresult != ERROR_SUCCESS)
                    {
                        if (trace_all || trace_renderer)
                            ffnx_trace("Renderer::init(): Autodetection of SDR white level for HDR could not identify display path #%i (error code %i).\n", pathidx, monresult);
                        continue;
                    }
                    if (_wcsicmp(sourceName.viewGdiDeviceName, monitorInfo.szDevice) != 0)
                        continue;

                    matchedMonitor = true;

                    DISPLAYCONFIG_TARGET_DEVICE_NAME targetName = {};
                    targetName.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
                    targetName.header.id = path.targetInfo.id;
                    targetName.header.adapterId = path.targetInfo.adapterId;
                    targetName.header.size = sizeof(targetName);
                    LONG nameResult = DisplayConfigGetDeviceInfo(&targetName.header);
                    char friendlyName[sizeof(targetName.monitorFriendlyDeviceName) * 2] = {};
                    if (nameResult == ERROR_SUCCESS && targetName.monitorFriendlyDeviceName[0] && WideCharToMultiByte(CP_UTF8, 0, targetName.monitorFriendlyDeviceName, -1, friendlyName, sizeof(friendlyName), nullptr, nullptr))
                        ffnx_info("Game window monitor: %s (%ls).\n", friendlyName, monitorInfo.szDevice);
                    else
                    {
                        ffnx_info("Game window monitor: %ls (friendly name unavailable).\n", monitorInfo.szDevice);
                        if (nameResult != ERROR_SUCCESS && (trace_all || trace_renderer))
                            ffnx_trace("Renderer::init(): Monitor name query failed with error code %i.\n", nameResult);
                    }

                    // Check if this monitor is HDR capable and HDR enabled
                    // Borrowed from these two examples:
                    // https://forum.doom9.org/showthread.php?s=33dc0ad84a0997fce56710b3959e0415&p=1897630#post1897630
                    // https://stackoverflow.com/a/66160049
                    DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO getColorInfo = {};
                    getColorInfo.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO;
                    getColorInfo.header.id = path.targetInfo.id;
                    getColorInfo.header.adapterId = path.targetInfo.adapterId;
                    getColorInfo.header.size = sizeof(getColorInfo);
                    monresult = DisplayConfigGetDeviceInfo(&getColorInfo.header);
                    if (monresult != ERROR_SUCCESS)
                    {
                        matchedPossibleHdr = true;
                        ffnx_info("Cannot determine HDR state for display path #%i (error code %i); using bgfx's capability.\n", pathidx, monresult);
                    }
                    else if (!getColorInfo.advancedColorSupported || !getColorInfo.advancedColorEnabled)
                    {
                        matchedSdr = true;
                        if (trace_all || trace_renderer)
                            ffnx_trace("Renderer::init(): Autodetection of SDR white level for HDR determined that display path #%i does not have advanced color enabled.\n", pathidx);
                        if (!isWine)
                            continue;
                    }
                    else
                        matchedPossibleHdr = true;

                    if (!detectWhiteLevel)
                        break;

                    // Query the matched display's SDR white level.
                    // Code borrowed from Google Chrome: https://chromium.googlesource.com/chromium/src/+/c71f15ab1ace78c7efeeeda9f8552b4af9db2877/ui/display/win/screen_win.cc#112
                    DISPLAYCONFIG_SDR_WHITE_LEVEL white_level = {};
                    white_level.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL;
                    white_level.header.id = path.targetInfo.id;
                    white_level.header.adapterId = path.targetInfo.adapterId;
                    white_level.header.size = sizeof(white_level);
                    monresult = DisplayConfigGetDeviceInfo(&white_level.header);
                    if (monresult != ERROR_SUCCESS)
                    {
                        if (trace_all || trace_renderer)
                            ffnx_trace("Renderer::init(): SDR white level query for display path #%i failed with error code %i.\n", pathidx, monresult);
                        break;
                    }
                    if (white_level.SDRWhiteLevel == 0)
                    {
                        if (trace_all || trace_renderer)
                            ffnx_trace("Renderer::init(): SDR white level for display path #%i is reported as 0.\n", pathidx);
                        break;
                    }
                    // SDRWhiteLevel is a multiplier of 80 nits, scaled by 1000.
                    // See: https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-displayconfig_sdr_white_level
                    hdr_max_nits = white_level.SDRWhiteLevel * 80.0 / 1000.0;
                    ffnx_info("SDR white level for HDR successfully autodetected as %i nits.\n", (int)hdr_max_nits);
                    usedefaultnits = false;
                    break;

                } // end for (auto& path : paths)

                if (!matchedMonitor)
                    ffnx_info("No active display path matches the game window's monitor %ls.\n", monitorInfo.szDevice);

            } // end else (monresult == ERROR_SUCCESS)
            if (matchedSdr && !matchedPossibleHdr && !isWine)
            {
                ffnx_info("HDR is not enabled on the game window's monitor. Using SDR output.\n");
            }
            else
            {
                if (detectWhiteLevel && usedefaultnits)
                {
                    ffnx_info("Autodetection of SDR white level for HDR failed. Assuming default value of 200 nits.\n");
                    hdr_max_nits = 200.0;
                }

                if (matchedSdr && !matchedPossibleHdr)
                    ffnx_info("Wine did not report HDR on the game window's monitor; using bgfx's HDR capability.\n");
                else if (!matchedPossibleHdr)
                    ffnx_info("Could not verify HDR on the game window's monitor; using bgfx's HDR capability.\n");

                internalState.bIsHDR = true;
                ffnx_info("HDR output requested.\n");
                bgfxInit.swapChain.flags |= BGFX_SWAP_CHAIN_HDR10;
                bgfxInit.swapChain.formatColor = bgfx::TextureFormat::RGB10A2;
                bgfx::reset(bgfxInit.reset, &bgfxInit.swapChain);
            }
        }
    } // end if HDR

    internalState.texHandlers.resize(RendererTextureSlot::COUNT, BGFX_INVALID_HANDLE);

    updateRendererShaderPaths();

    calcBackendProjMatrix();

    prepareFramebuffer();

    prepareShadowMap();

    // Create Program
    backendProgramHandles[RendererProgram::POSTPROCESSING] = bgfx::createProgram(getShader(vertexPostPath.c_str()), getShader(fragmentPostPath.c_str()), true);

    backendProgramHandles[RendererProgram::POSTPROCESSING_NTSCJ] = bgfx::createProgram(getShader(vertexPostNTSCJPath.c_str()), getShader(fragmentPostNTSCJPath.c_str()), true);

    backendProgramHandles[RendererProgram::FLAT] = bgfx::createProgram(getShader(vertexPathFlat.c_str()), getShader(fragmentPathFlat.c_str()), true);

    backendProgramHandles[RendererProgram::SMOOTH] = bgfx::createProgram(getShader(vertexPathSmooth.c_str()), getShader(fragmentPathSmooth.c_str()), true);

    backendProgramHandles[RendererProgram::LIGHTING_FLAT] = bgfx::createProgram(getShader(vertexLightingPathFlat.c_str()), getShader(fragmentLightingPathFlat.c_str()), true);

    backendProgramHandles[RendererProgram::LIGHTING_SMOOTH] = bgfx::createProgram(getShader(vertexLightingPathSmooth.c_str()), getShader(fragmentLightingPathSmooth.c_str()), true);

    backendProgramHandles[RendererProgram::FIELD_SHADOW] = bgfx::createProgram(getShader(vertexFieldShadowPath.c_str()), getShader(fragmentFieldShadowPath.c_str()), true);

    backendProgramHandles[RendererProgram::SHADOW_MAP] = bgfx::createProgram(getShader(vertexShadowMapPath.c_str()), getShader(fragmentShadowMapPath.c_str()), true);

    // Smooth skinning variants (smooth shaded only): the same fragment shaders, vertex shaders built with
    // SMOOTH_SKINNING
    backendProgramHandles[RendererProgram::SKINNED_SMOOTH] = bgfx::createProgram(getShader(vertexSkinnedPath.c_str()), getShader(fragmentPathSmooth.c_str()), true);

    backendProgramHandles[RendererProgram::LIGHTING_SKINNED_SMOOTH] = bgfx::createProgram(getShader(vertexLightingSkinnedPath.c_str()), getShader(fragmentLightingPathSmooth.c_str()), true);

    backendProgramHandles[RendererProgram::SHADOW_MAP_SKINNED] = bgfx::createProgram(getShader(vertexShadowMapSkinnedPath.c_str()), getShader(fragmentShadowMapPath.c_str()), true);

    backendProgramHandles[RendererProgram::BLIT] = bgfx::createProgram(getShader(vertexBlitPath.c_str()), getShader(fragmentBlitPath.c_str()), true);

    backendProgramHandles[RendererProgram::YUVMOVIE] = bgfx::createProgram(getShader(vertexYUVMoviePath.c_str()), getShader(fragmentYUVMoviePath.c_str()), true);

    backendProgramHandles[RendererProgram::YUVMOVIE_TRUECOLOR] = bgfx::createProgram(getShader(vertexYUVMovieTrueColorPath.c_str()), getShader(fragmentYUVMovieTrueColorPath.c_str()), true);

    vertexLayout.begin().add(bgfx::Attrib::Position, 4, bgfx::AttribType::Float).add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true).add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float).add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float).add(bgfx::Attrib::Weight, 4, bgfx::AttribType::Float).add(bgfx::Attrib::Indices, 4, bgfx::AttribType::Uint8, false, true).end();

    updateDebugTextScale();

    bgfx::frame();

    backendProgramHandles[RendererProgram::OVERLAY] = bgfx::createProgram(getShader(vertexOverlayPath.c_str()), getShader(fragmentOverlayPath.c_str()), true);
    if (!bgfx::isValid(backendProgramHandles[RendererProgram::OVERLAY]) || !overlay.init(backendProgramHandles[RendererProgram::OVERLAY], window_size_x, window_size_y))
    {
        ffnx_error("Failed to initialize the text overlay.\n");
        exit(1);
    }

    bgfxUniformHandles[RendererUniform::VS_FLAGS] = createUniform("VSFlags", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::FS_ALPHA_FLAGS] = createUniform("FSAlphaFlags", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::FS_MISC_FLAGS] = createUniform("FSMiscFlags", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::FS_HDR_FLAGS] = createUniform("FSHDRFlags", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::POSTPROCESSING_UV] = createUniform("postprocessingUV", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::FS_TEX_FLAGS] = createUniform("FSTexFlags", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::FS_MOVIE_FLAGS] = createUniform("FSMovieFlags", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::FS_MORE_MOVIE_FLAGS] = createUniform("FSMoreMovieFlags", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::WM_FLAGS] = createUniform("WMFlags", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::PSX_WORLD_DITHER] = createUniform("PSXWorldDither", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::TIME_COLOR] = createUniform("TimeColor", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::TIME_DATA] = createUniform("TimeData", bgfx::UniformType::Vec4);

    bgfxUniformHandles[RendererUniform::D3D_VIEWPORT] = createUniform("d3dViewport", bgfx::UniformType::Mat4);
    bgfxUniformHandles[RendererUniform::D3D_PROJECTION] = createUniform("d3dProjection", bgfx::UniformType::Mat4);
    bgfxUniformHandles[RendererUniform::WORLD_VIEW] = createUniform("worldView", bgfx::UniformType::Mat4);
    bgfxUniformHandles[RendererUniform::NORMAL_MATRIX] = createUniform("normalMatrix", bgfx::UniformType::Mat4);
    bgfxUniformHandles[RendererUniform::VIEW_MATRIX] = createUniform("viewMatrix", bgfx::UniformType::Mat4);
    bgfxUniformHandles[RendererUniform::INV_VIEW_MATRIX] = createUniform("invViewMatrix", bgfx::UniformType::Mat4);

    bgfxUniformHandles[RendererUniform::LIGHTING_SETTINGS] = createUniform("lightingSettings", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::LIGHT_DIR_DATA] = createUniform("lightDirData", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::LIGHT_DATA] = createUniform("lightData", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::AMBIENT_LIGHT_DATA] = createUniform("ambientLightData", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::SHADOW_DATA] = createUniform("shadowData", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::FIELD_SHADOW_DATA] = createUniform("fieldShadowData", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::MATERIAL_DATA] = createUniform("materialData", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::MATERIAL_SCALE_DATA] = createUniform("materialScaleData", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::LIGHTING_DEBUG_DATA] = createUniform("lightingDebugData", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::IBL_DATA] = createUniform("iblData", bgfx::UniformType::Vec4);

    bgfxUniformHandles[RendererUniform::LIGHT_VIEW_PROJ_MATRIX] = createUniform("lightViewProjMatrix", bgfx::UniformType::Mat4);
    bgfxUniformHandles[RendererUniform::LIGHT_VIEW_PROJ_TEX_MATRIX] = createUniform("lightViewProjTexMatrix", bgfx::UniformType::Mat4);
    bgfxUniformHandles[RendererUniform::LIGHT_INV_VIEW_PROJ_TEX_MATRIX] = createUniform("lightInvViewProjTexMatrix", bgfx::UniformType::Mat4);
    bgfxUniformHandles[RendererUniform::VIEW_OFFSET_MATRIX] = createUniform("viewOffsetMatrix", bgfx::UniformType::Mat4);
    bgfxUniformHandles[RendererUniform::INV_VIEW_OFFSET_MATRIX] = createUniform("invViewOffsetMatrix", bgfx::UniformType::Mat4);

    bgfxUniformHandles[RendererUniform::GAME_LIGHTING_FLAGS] = createUniform("gameLightingFlags", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::GAME_GLOBAL_LIGHT_COLOR] = createUniform("gameGlobalLightColor", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::GAME_LIGHT_COLOR1] = createUniform("gameLightColor1", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::GAME_LIGHT_COLOR2] = createUniform("gameLightColor2", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::GAME_LIGHT_COLOR3] = createUniform("gameLightColor3", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::GAME_LIGHT_DIR1] = createUniform("gameLightDir1", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::GAME_LIGHT_DIR2] = createUniform("gameLightDir2", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::GAME_LIGHT_DIR3] = createUniform("gameLightDir3", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::GAME_SCRIPTED_LIGHT_COLOR] = createUniform("gameScriptedLightColor", bgfx::UniformType::Vec4);
    bgfxUniformHandles[RendererUniform::KAWAI_COLOR_OFFSET] = createUniform("kawaiColorOffset", bgfx::UniformType::Vec4);

    bgfxUniformHandles[RendererUniform::BONE_MATRICES] = createUniform("boneMatrices", bgfx::UniformType::Mat4, MAX_BONE_MATRICES);

    for (int i = 0; i < RendererTextureSlot::COUNT; ++i)
    {
        bgfxTexUniformHandles[i] = createUniform("tex_" + std::to_string(i), bgfx::UniformType::Sampler);
    }

    const uint8_t fallbackPixel[] = {255, 255, 255, 255};
    fallbackTexture = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, bgfx::copy(fallbackPixel, sizeof(fallbackPixel)));
    if (bgfx::isValid(fallbackTexture))
        bgfx::setName(fallbackTexture, "Untextured draw fallback");

    // Set defaults
    show();
};

void Renderer::reset()
{
    recalcInternals();

    calcBackendProjMatrix();

    prepareFramebuffer();

    if (!ff8 && enable_lighting)
        prepareShadowMap();

    bgfxInit.swapChain.width = window_size_x;
    bgfxInit.swapChain.height = window_size_y;
    bgfx::reset(bgfxInit.reset, &bgfxInit.swapChain);
    updateDebugTextScale();
}

#define FFNX_LOGO_PATH ".logo/logo_nobg.png"

void Renderer::prepareFFNxLogo()
{
    if (bgfx::isValid(FFNxLogoHandle))
        bgfx::destroy(FFNxLogoHandle);

    auto fs = cmrc::FFNx::get_filesystem();
    auto logo = fs.open(FFNX_LOGO_PATH);

    uint32_t width, height, mipCount = 0;
    FFNxLogoHandle = createTextureHandle(&logo, FFNX_LOGO_PATH, &width, &height, &mipCount, true);
    if (!FFNxLogoHandle.idx)
        FFNxLogoHandle = BGFX_INVALID_HANDLE;
}

void Renderer::prepareShadowMap()
{
    if (bgfx::isValid(shadowMapFrameBuffer))
        bgfx::destroy(shadowMapFrameBuffer);

    auto shadowMapResolution = lighting.getShadowMapResolution();
    shadowMapTexture = bgfx::createTexture2D(shadowMapResolution, shadowMapResolution, false, 1, bgfx::TextureFormat::D32F, BGFX_TEXTURE_RT | BGFX_SAMPLER_COMPARE_LEQUAL | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_W_CLAMP);

    shadowMapFrameBuffer = bgfx::createFrameBuffer(1, &shadowMapTexture, true);
}

void Renderer::prepareSpecularIbl(char *fullpath)
{
    if (bgfx::isValid(specularIblTexture))
        bgfx::destroy(specularIblTexture);

    uint32_t width, height, mipCount = 0;
    specularIblTexture = createTextureHandle(fullpath, &width, &height, &mipCount, false);
    if (!specularIblTexture.idx)
        specularIblTexture = BGFX_INVALID_HANDLE;
    lighting.setIblMipCount(mipCount);
}

void Renderer::prepareDiffuseIbl(char *fullpath)
{
    if (bgfx::isValid(diffuseIblTexture))
        bgfx::destroy(diffuseIblTexture);

    uint32_t width, height, mipCount = 0;
    diffuseIblTexture = createTextureHandle(fullpath, &width, &height, &mipCount, false);
    if (!diffuseIblTexture.idx)
        diffuseIblTexture = BGFX_INVALID_HANDLE;
}

void Renderer::prepareEnvBrdf()
{
    static char fullpath[MAX_PATH];

    if (bgfx::isValid(envBrdfTexture))
        bgfx::destroy(envBrdfTexture);

    sprintf(fullpath, "%s/%s/ibl/envBrdf.dds", basedir, external_lighting_path.c_str());

    uint32_t width, height, mipCount = 0;
    envBrdfTexture = createTextureHandle(fullpath, &width, &height, &mipCount, false);
    if (!envBrdfTexture.idx)
        envBrdfTexture = BGFX_INVALID_HANDLE;
}

void Renderer::shutdown()
{
    destroyAll();
    worldTerrainTextures.clear();

    bgfx::shutdown();
}

void Renderer::clearShadowMap()
{
    bgfx::setViewClear(0, BGFX_CLEAR_DEPTH, internalState.clearColorValue, 1.0f, 0);
    bgfx::touch(0);
}

void Renderer::drawToShadowMap(bool uniformsAlreadyAttached, bool texturesAlreadyAttached)
{
    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s with backendProgram %d\n", __func__, backendProgram);

    // Lighting state
    auto lightingState = lighting.getLightingState();

    // Set view to render in the framebuffer
    bgfx::setViewFrameBuffer(0, shadowMapFrameBuffer);

    // Set current view rect
    int shadowMapResolution = lighting.getShadowMapResolution();
    bgfx::setViewRect(0, 0, 0, shadowMapResolution, shadowMapResolution);

    // Set current view transform
    bgfx::setViewTransform(0, lightingState.lightViewMatrix, lightingState.lightProjMatrix);

    // Set uniforms
    if (!uniformsAlreadyAttached)
    {
        setLightingUniforms();
        setCommonUniforms();
    }

    // Bind textures in pipeline
    if (!texturesAlreadyAttached)
    {
        bindTextures();
    }

    // Set state
    internalState.state = BGFX_STATE_DEPTH_TEST_LEQUAL | BGFX_STATE_WRITE_Z;

    // Face culling
    if (lighting.isShadowFaceCullingEnabled())
    {
        switch (internalState.cullMode)
        {
        case RendererCullMode::FRONT:
            internalState.state |= BGFX_STATE_CULL_CW;
            break;
        case RendererCullMode::BACK:
            internalState.state |= BGFX_STATE_CULL_CCW;
            break;
        }
    }
    bgfx::setState(internalState.state);

    auto shadowMapProgram = internalState.bIsSmoothSkinning ? RendererProgram::SHADOW_MAP_SKINNED : RendererProgram::SHADOW_MAP;
    bgfx::submit(0, backendProgramHandles[shadowMapProgram], 0, BGFX_DISCARD_NONE);
};

void Renderer::drawWithLighting(bool uniformsAlreadyAttached, bool texturesAlreadyAttached, bool keepBindings)
{
    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s with backendProgram %d\n", __func__, backendProgram);

    // Set lighting program
    backendProgram = backendProgram == SMOOTH ? LIGHTING_SMOOTH : LIGHTING_FLAT;

    // Re-Bind shadow map with comparison sampler
    bgfx::setTexture(RendererTextureSlot::TEX_S, bgfxTexUniformHandles[RendererTextureSlot::TEX_S], bgfx::getTexture(shadowMapFrameBuffer));

    // Bind specular IBL cubemap
    if (bgfx::isValid(specularIblTexture))
    {
        bgfx::setTexture(RendererTextureSlot::TEX_IBL_SPEC, bgfxTexUniformHandles[RendererTextureSlot::TEX_IBL_SPEC], specularIblTexture);
    }

    // Bind diffuse IBL cubemap
    if (bgfx::isValid(diffuseIblTexture))
    {
        bgfx::setTexture(RendererTextureSlot::TEX_IBL_DIFF, bgfxTexUniformHandles[RendererTextureSlot::TEX_IBL_DIFF], diffuseIblTexture);
    }

    // Bind environment BRDF texture
    if (bgfx::isValid(envBrdfTexture))
    {
        bgfx::setTexture(RendererTextureSlot::TEX_BRDF, bgfxTexUniformHandles[RendererTextureSlot::TEX_BRDF], envBrdfTexture, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
    }

    // Draw with lighting
    draw(uniformsAlreadyAttached, texturesAlreadyAttached, keepBindings);
}

void Renderer::drawFieldShadow()
{
    backendProgram = RendererProgram::FIELD_SHADOW;

    // Re-Bind shadow map with comparison sampler
    bgfx::setTexture(RendererTextureSlot::TEX_S, bgfxTexUniformHandles[RendererTextureSlot::TEX_S], bgfx::getTexture(shadowMapFrameBuffer));

    // Re-Bind shadow map for direct depth sampling
    bgfx::setTexture(RendererTextureSlot::TEX_D, bgfxTexUniformHandles[RendererTextureSlot::TEX_D], bgfx::getTexture(shadowMapFrameBuffer), BGFX_TEXTURE_RT | BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_W_CLAMP);

    draw();
}

void Renderer::draw(bool uniformsAlreadyAttached, bool texturesAlreadyAttached, bool keepBindings, bgfx::FrameBufferHandle targetFrameBuffer, uint16_t targetWidth, uint16_t targetHeight)
{
    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s with backendProgram %d\n", __func__, backendProgram);

    // Set current view rect
    if (bgfx::isValid(targetFrameBuffer))
    {
        bgfx::setViewFrameBuffer(backendViewId, targetFrameBuffer);
        bgfx::setViewRect(backendViewId, 0, 0, targetWidth, targetHeight);
        bgfx::setViewTransform(backendViewId, NULL, internalState.postprocessingProjMatrix);
    }
    else if ((backendProgram == RendererProgram::POSTPROCESSING) || (backendProgram == RendererProgram::POSTPROCESSING_NTSCJ))
    {
        bgfx::setViewFrameBuffer(backendViewId, BGFX_INVALID_HANDLE);
        bgfx::setViewRect(backendViewId, 0, 0, window_size_x, window_size_y);

        // Set current view transform
        bgfx::setViewTransform(backendViewId, NULL, internalState.postprocessingProjMatrix);
    }
    else
    {
        // Set view to render in the framebuffer
        bgfx::setViewFrameBuffer(backendViewId, backendFrameBuffer);

        bgfx::setViewRect(backendViewId, 0, 0, getFramebufferDrawWidth(), framebufferHeight);

        if (internalState.bDoScissorTest)
            bgfx::setScissor(scissorOffsetX, scissorOffsetY, scissorWidth, scissorHeight);

        // Set current view transform
        bgfx::setViewTransform(backendViewId, NULL, internalState.backendProjMatrix);
    }

    // Skip uniform attachment as it has been done already
    if (!uniformsAlreadyAttached)
    {
        setCommonUniforms();
        setLightingUniforms();
    }

    // set up a gamut LUT if we need one
    AssignGamutLUT();

    // Bind textures in pipeline
    if (!texturesAlreadyAttached)
    {
        bindTextures();
    }

    // Set state
    {
        internalState.state = BGFX_STATE_LINEAA | BGFX_STATE_MSAA | BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A;

        switch (internalState.cullMode)
        {
        case RendererCullMode::FRONT:
            internalState.state |= BGFX_STATE_CULL_CW;
            break;
        case RendererCullMode::BACK:
            internalState.state |= BGFX_STATE_CULL_CCW;
            break;
        }

        switch (internalState.blendMode)
        {
        case RendererBlendMode::BLEND_AVG:
            internalState.state |= BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_ADD);
            internalState.state |= BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA);
            break;
        case RendererBlendMode::BLEND_ADD:
            internalState.state |= BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_ADD);
            internalState.state |= BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE);
            break;
        case RendererBlendMode::BLEND_SUB:
            internalState.state |= BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_REVSUB);
            internalState.state |= BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE);
            break;
        case RendererBlendMode::BLEND_25P:
            internalState.state |= BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_ADD);
            internalState.state |= BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE);
            break;
        case RendererBlendMode::BLEND_NONE:
            internalState.state |= BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_ADD);
            if (internalState.bIsExternalTexture && !ff8)
                internalState.state |= BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA);
            else
                internalState.state |= BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ZERO);
            break;
        }

        switch (internalState.primitiveType)
        {
        case RendererPrimitiveType::PT_LINES:
            internalState.state |= BGFX_STATE_PT_LINES;
            break;
        case RendererPrimitiveType::PT_POINTS:
            internalState.state |= BGFX_STATE_PT_POINTS;
            break;
        }

        if (internalState.bDoDepthTest)
            internalState.state |= BGFX_STATE_DEPTH_TEST_LEQUAL;

        if (internalState.bDoDepthWrite)
            internalState.state |= BGFX_STATE_WRITE_Z;
    }
    bgfx::setState(internalState.state);

    auto flags = keepBindings ? BGFX_DISCARD_STATE : BGFX_DISCARD_ALL;
    auto program = internalState.bIsSmoothSkinning ? getSkinnedProgram(backendProgram) : backendProgram;
    bgfx::submit(backendViewId, backendProgramHandles[program], 0, flags);

    internalState.bHasDrawBeenDone = true;
    internalState.bTexturesBound = false;
};

void Renderer::discardAllBindings()
{
    bgfx::discard(BGFX_DISCARD_ALL);
}

void Renderer::drawOverlay()
{
    overlay.draw();
}

void Renderer::drawFFNxLogo(float fade)
{
    setClearFlags(true, false);

    /*  y0    y2
     x0 +-----+ x2
        |    /|
        |   / |
        |  /  |
        | /   |
        |/    |
     x1 +-----+ x3
        y1    y3
    */

    // 0
    float x0 = 0.0f;
    float y0 = 0.0f;
    float u0 = 0.0f;
    float v0 = 0.0f;
    // 1
    float x1 = x0;
    float y1 = game_height;
    float u1 = u0;
    float v1 = 1.0f;
    // 2
    float x2 = game_width;
    float y2 = y0;
    float u2 = 1.0f;
    float v2 = v0;
    // 3
    float x3 = x2;
    float y3 = y1;
    float u3 = u2;
    float v3 = v1;

    struct nvertex vertices[] = {
        {x0, y0, 1.0f, 1.0f, 0xffffffff, 0, u0, v0},
        {x1, y1, 1.0f, 1.0f, 0xffffffff, 0, u1, v1},
        {x2, y2, 1.0f, 1.0f, 0xffffffff, 0, u2, v2},
        {x3, y3, 1.0f, 1.0f, 0xffffffff, 0, u3, v3},
    };

    for (int i = 0; i < 4; ++i)
    {
        vertices[i].color.a = 255 * fade;
    }

    WORD indices[] = {0, 1, 2, 1, 3, 2};

    bindVertexBuffer(vertices, 0, 4);
    bindIndexBuffer(indices, 6);

    resetState();
    setOverallColorGamut(COLORGAMUT_SRGB); // always draw the logo in sRGB mode. The old setting is restored in drawFFNxLogo() in common.cpp
    setPrimitiveType();
    isTLVertex(true);
    setCullMode(RendererCullMode::DISABLED);
    setBlendMode(RendererBlendMode::BLEND_AVG);
    doTextureFiltering(true);
    isExternalTexture(true);
    isTexture(true);
    doDepthTest(false);
    doDepthWrite(false);
    doModulateAlpha(true);
    useTexture(FFNxLogoHandle.idx);

    draw();
}

void Renderer::show()
{
    // Reset internal state
    resetState();

    const bool presentFrame = internalState.bHasDrawBeenDone || internalState.bHasColorClearBeenDone;

    if (presentFrame && !internalState.bHasDrawBeenDone)
    {
        bgfx::setViewFrameBuffer(backendViewId, backendFrameBuffer);
        bgfx::setViewRect(backendViewId, 0, 0, getFramebufferDrawWidth(), framebufferHeight);
    }

    if (presentFrame)
    {
        renderFrame();

        bgfx::update(vertexBufferHandle, 0, bgfx::copy(vertexBufferData.data(), vectorSizeOf(vertexBufferData)));

        bgfx::update(indexBufferHandle, 0, bgfx::copy(indexBufferData.data(), vectorSizeOf(indexBufferData)));
    }

    uint8_t frameFlags = doCaptureFrame ? BGFX_FRAME_DEBUG_CAPTURE : BGFX_FRAME_NONE;
    if (!presentFrame)
        frameFlags |= BGFX_FRAME_FLUSH;
    bgfx::frame(frameFlags);

    internalState.bHasDrawBeenDone = false;
    internalState.bHasColorClearBeenDone = false;

    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s\n", __func__);

    bgfx::dbgTextClear();

    if (!ff8 && getmode_cached()->driver_mode == MODE_BATTLE)
    {
        for (int i = 0; i <= backendViewId; i++)
            bgfx::resetView(i);
    }

    backendViewId = 1;

    vertexBufferData.clear();
    vertexBufferData.shrink_to_fit();

    indexBufferData.clear();
    indexBufferData.shrink_to_fit();

    bgfx::setViewMode(backendViewId, bgfx::ViewMode::Sequential);
}

void Renderer::printText(uint16_t x, uint16_t y, uint32_t color, const char *text)
{
    if (debugFlags & BGFX_DEBUG_TEXT)
        overlay.printText(x, y, static_cast<uint8_t>(color), text);
}

void Renderer::printPopupText(uint16_t x, uint16_t y, uint32_t color, const char *text)
{
    bgfx::dbgTextPrintf(x, y, color, "%s", text);
}

void Renderer::toggleCaptureFrame()
{
    doCaptureFrame = !doCaptureFrame;
}

const bgfx::Caps *Renderer::getCaps()
{
    return bgfx::getCaps();
};

const bgfx::Stats *Renderer::getStats()
{
    return bgfx::getStats();
}

const bgfx::VertexLayout &Renderer::GetVertexLayout()
{
    return vertexLayout;
}

void Renderer::bindVertexBuffer(struct nvertex *inVertex, vector3<float> *normals, uint32_t inCount, const vector4<float> *texBounds)
{
    if (!bgfx::isValid(vertexBufferHandle))
        vertexBufferHandle = bgfx::createDynamicVertexBuffer(inCount, vertexLayout, BGFX_BUFFER_ALLOW_RESIZE);

    uint32_t currentOffset = vertexBufferData.size();

    for (uint32_t idx = 0; idx < inCount; idx++)
    {
        vertexBufferData.push_back(Vertex());

        vertexBufferData[currentOffset + idx].x = inVertex[idx]._.x;
        vertexBufferData[currentOffset + idx].y = inVertex[idx]._.y;
        vertexBufferData[currentOffset + idx].z = inVertex[idx]._.z;
        vertexBufferData[currentOffset + idx].w = (::isinf(inVertex[idx].color.w) ? 1.0f : inVertex[idx].color.w);
        vertexBufferData[currentOffset + idx].bgra = inVertex[idx].color.color;
        vertexBufferData[currentOffset + idx].u = inVertex[idx].u;
        vertexBufferData[currentOffset + idx].v = inVertex[idx].v;

        if (normals)
        {
            vertexBufferData[currentOffset + idx].nx = normals[idx].x;
            vertexBufferData[currentOffset + idx].ny = normals[idx].y;
            vertexBufferData[currentOffset + idx].nz = normals[idx].z;
        }

        // Not skinned: the weights carry the texture area of the face
        if (texBounds)
        {
            vertexBufferData[currentOffset + idx].bone_weights[0] = texBounds[idx].x;
            vertexBufferData[currentOffset + idx].bone_weights[1] = texBounds[idx].y;
            vertexBufferData[currentOffset + idx].bone_weights[2] = texBounds[idx].z;
            vertexBufferData[currentOffset + idx].bone_weights[3] = texBounds[idx].w;
        }

        if (vertex_log && idx == 0)
            ffnx_trace("%s: %u [XYZW(%f, %f, %f, %f), BGRA(%08x), UV(%f, %f)]\n", __func__, idx, vertexBufferData[currentOffset + idx].x, vertexBufferData[currentOffset + idx].y, vertexBufferData[currentOffset + idx].z, vertexBufferData[currentOffset + idx].w, vertexBufferData[currentOffset + idx].bgra, vertexBufferData[currentOffset + idx].u, vertexBufferData[currentOffset + idx].v);
        if (vertex_log && idx == 1)
            ffnx_trace("%s: See the rest on RenderDoc.\n", __func__);
    }

    bgfx::setVertexBuffer(0, vertexBufferHandle, currentOffset, inCount);
};

void Renderer::bindIndexBuffer(WORD *inIndex, uint32_t inCount)
{
    if (!bgfx::isValid(indexBufferHandle))
        indexBufferHandle = bgfx::createDynamicIndexBuffer(inCount, BGFX_BUFFER_ALLOW_RESIZE);

    uint32_t currentOffset = indexBufferData.size();

    for (uint32_t idx = 0; idx < inCount; idx++)
    {
        indexBufferData.push_back(inIndex[idx]);
    }

    bgfx::setIndexBuffer(indexBufferHandle, currentOffset, inCount);
};

void Renderer::reserveFramebufferWidth(uint16_t width)
{
    reservedFramebufferWidth = width;
}

void Renderer::setFramebufferRegion(uint16_t drawWidth, uint16_t displayWidth)
{
    framebufferDrawWidth = drawWidth;
    framebufferDisplayWidth = displayWidth;
    calcBackendProjMatrix();
}

void Renderer::setFramebufferPresentation(const FramebufferPresentation &presentation)
{
    framebufferPresentation = presentation;
}

void Renderer::setStableFramebufferSampling(bool enabled)
{
    stableFramebufferSampling = enabled;
}

uint32_t Renderer::getGameViewportWidth() const
{
    return framebufferDrawWidth ? framebufferDrawWidth : game_width;
}

uint16_t Renderer::getFramebufferTextureWidth() const
{
    return std::max<uint16_t>(framebufferWidth, reservedFramebufferWidth * scalingFactor);
}

uint16_t Renderer::getFramebufferDrawWidth() const
{
    return framebufferDrawWidth ? framebufferDrawWidth * scalingFactor : framebufferWidth;
}

void Renderer::setScissor(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
    scissorOffsetX = getInternalCoordX(x);
    scissorOffsetY = getInternalCoordY(y);
    scissorWidth = getInternalCoordX(width);
    scissorHeight = getInternalCoordY(height);

    // This removes the black bars on the top and bottom of the screen
    if (enable_uncrop && !ff8)
    {
        bool is_movie_playing = *ff7_externals.word_CC1638 && !ff7_externals.modules_global_object->BGMOVIE_flag;
        if (!(is_movie_playing && widescreen.getMovieMode() == WM_DISABLED))
        {
            if (y == 16 && height == 448)
            {
                scissorOffsetY = getInternalCoordY(0.0);
                scissorHeight = getInternalCoordY(480);
            }
        }
    }

    if (!widescreen_enabled)
        return;

    struct game_mode *mode = getmode_cached();
    switch (mode->driver_mode)
    {
    case MODE_CREDITS: {
        // Keep the default scissor for credits mode
        scissorOffsetX = getInternalCoordX(x + abs(wide_viewport_x));
    }
    break;
    case MODE_FIELD: {
        // Keep the default scissor for widescreen disabled movies and fields
        bool isKeepDefaultScissor = ff8;
        if (!ff8)
        {
            bool is_movie_playing = *ff7_externals.word_CC1638 && !ff7_externals.modules_global_object->BGMOVIE_flag;
            isKeepDefaultScissor = (is_movie_playing && widescreen.getMovieMode() == WM_DISABLED) || widescreen.getMode() == WM_DISABLED;
        }

        if (isKeepDefaultScissor)
        {
            scissorOffsetX = getInternalCoordX(x + abs(wide_viewport_x));
            return;
        }

        // This changes the scissor width and makes it bigger to fit widescreen
        if (x == 0 && width == game_width)
            scissorWidth = getInternalCoordX(wide_viewport_width);
        else
            scissorOffsetX = getInternalCoordX(x + abs(wide_viewport_x));
    }
    break;
    case MODE_SWIRL: {
        // This changes the scissor width and makes it bigger to fit widescreen
        if (x == 0 && width == game_width)
            scissorWidth = getInternalCoordX(wide_viewport_width);
        else
            scissorOffsetX = getInternalCoordX(x + abs(wide_viewport_x));
    }
    break;
    case MODE_BATTLE: {
        if (x == 0 && width == game_width)
            scissorWidth = getInternalCoordX(wide_viewport_width);
        else if (ff8 || internalState.bIsTLVertex)
            scissorOffsetX = getInternalCoordX(x + abs(wide_viewport_x));

        if (ff8)
        {
            // This removes the black bars on the top and bottom of the screen
            if (y == 24 && height == 432)
            {
                scissorOffsetY = getInternalCoordY(0.0);
                scissorHeight = getInternalCoordY(480);
            }
        }
    }
    break;
    default: {
        // This changes the scissor width and makes it bigger to fit widescreen
        if (x == 0 && width == game_width)
            scissorWidth = getInternalCoordX(wide_viewport_width);
        else
            scissorOffsetX = getInternalCoordX(x + abs(wide_viewport_x));

        if (ff8)
        {
            // This removes the black bars on the top and bottom of the screen
            if (y == 16 && height == 448)
            {
                scissorOffsetY = getInternalCoordY(0.0);
                scissorHeight = getInternalCoordY(480);
            }
        }
    }
    break;
    }
}

void Renderer::setClearFlags(bool doClearColor, bool doClearDepth)
{
    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s clearColor=%d,clearDepth=%d\n", __func__, doClearColor, doClearDepth);

    uint16_t clearFlags = BGFX_CLEAR_NONE;

    if (doClearColor)
        clearFlags |= BGFX_CLEAR_COLOR;

    if (doClearDepth)
        clearFlags |= BGFX_CLEAR_DEPTH;

    bgfx::setViewClear(backendViewId, clearFlags, internalState.clearColorValue, 1.0f);
    bgfx::touch(backendViewId);

    internalState.bHasColorClearBeenDone |= doClearColor;
}

void Renderer::setBackgroundColor(float r, float g, float b, float a)
{
    internalState.clearColorValue = createBGRA(r * 255, g * 255, b * 255, a * 255);
}

uint32_t Renderer::createTexture(uint8_t *data, size_t width, size_t height, int stride, RendererTextureType type, bool isSrgb, bool copyData, const char *debugName, bool worldTerrainMipmaps)
{
    bgfx::TextureHandle ret = FFNX_RENDERER_INVALID_HANDLE;

    if (worldTerrainMipmaps && (!data || !width || !height || width > UINT16_MAX || height > UINT16_MAX || stride != 0 || type != RendererTextureType::BGRA || !copyData))
    {
        ffnx_error("Cannot generate world terrain mipmaps: invalid dimensions, format or upload ownership\n");
        return ret.idx;
    }

    // use 16-bits for movies so we can accomodate 10-bit inputs
    bgfx::TextureFormat::Enum texFormat = bgfx::TextureFormat::R16;
    bimg::TextureFormat::Enum imgFormat = bimg::TextureFormat::R16;

    if (type == RendererTextureType::BGRA)
    {
        texFormat = bgfx::TextureFormat::BGRA8;
        imgFormat = bimg::TextureFormat::BGRA8;
    }
    else if (type == RendererTextureType::YUV8)
    {
        texFormat = bgfx::TextureFormat::R8;
        imgFormat = bimg::TextureFormat::R8;
    }
    else if (type == RendererTextureType::UV8)
    {
        texFormat = bgfx::TextureFormat::RG8;
        imgFormat = bimg::TextureFormat::RG8;
    }
    else if (type == RendererTextureType::UV16)
    {
        texFormat = bgfx::TextureFormat::RG16;
        imgFormat = bimg::TextureFormat::RG16;
    }

    const bool generateWorldMipmaps = worldTerrainMipmaps && !ff7_psx_mode;
    bimg::TextureInfo texInfo;
    const uint64_t storageSize = bimg::imageGetSize(&texInfo, width, height, 0, false, generateWorldMipmaps, 1, imgFormat);
    if (worldTerrainMipmaps && storageSize > UINT32_MAX)
    {
        ffnx_error("World terrain mipmap upload exceeds supported memory size\n");
        return ret.idx;
    }
    uint32_t uploadSize = stride > 0 ? uint32_t(stride * height) : texInfo.storageSize;

    // If the texture we are going to create does not fit in memory, return an empty one.
    // Will prevent the game from crashing, while allowing the player to not loose its progress.
    if (doesItFitInMemory(uploadSize) && (data != NULL))
    {
        const bgfx::Memory *mem;

        if (copyData)
        {
            mem = bgfx::alloc(uploadSize);
            // Protect from crashes
            if (mem != NULL)
            {
                if (worldTerrainMipmaps)
                    ff7::world::buildPSXWorldMipmaps(mem->data, data, uint32_t(width), uint32_t(height), generateWorldMipmaps);
                else
                    bx::memCopy(mem->data, data, uploadSize);
            }
            else if (worldTerrainMipmaps)
            {
                ffnx_error("Cannot allocate world terrain mipmap upload (%u bytes)\n", uploadSize);
                return ret.idx;
            }
        }
        else
        {
            mem = bgfx::makeRef(data, uploadSize, RendererReleaseData, (void *)data);
        }

        uint64_t flags = BGFX_SAMPLER_NONE;

        if (isSrgb && !worldTerrainMipmaps)
            flags |= BGFX_TEXTURE_SRGB;
        else
            flags |= BGFX_TEXTURE_NONE;

        ret = bgfx::createTexture2D(width, height, generateWorldMipmaps, 1, texFormat, flags, stride > 0 ? NULL : mem);

        if (stride > 0)
            bgfx::updateTexture2D(ret, 0, 0, 0, 0, width, height, mem, stride);

        if (worldTerrainMipmaps)
        {
            if (!bgfx::isValid(ret))
                ffnx_error("Cannot create world terrain texture with mipmaps\n");
            else
                worldTerrainTextures.insert(ret.idx);
        }

        if (bgfx::isValid(ret) && debugName != nullptr && debugName[0] != '\0')
            bgfx::setName(ret, debugName);

        if (trace_all || trace_renderer)
            ffnx_trace("Renderer::%s: %u => %ux%u from data with stride %u\n", __func__, ret.idx, width, height, stride);
    }
    else if (worldTerrainMipmaps)
    {
        ffnx_error("Cannot upload world terrain mipmaps: insufficient memory for %u bytes\n", uploadSize);
    }

    return ret.idx;
};

uint32_t Renderer::createTexture(char *filename, uint32_t *width, uint32_t *height, uint32_t *mipCount, bool isSrgb)
{
    bgfx::TextureHandle handle = createTextureHandle(filename, width, height, mipCount, isSrgb);
    return handle.idx;
}

bimg::ImageContainer *Renderer::createImageContainer(const char *filename, bimg::TextureFormat::Enum targetFormat)
{
    return loadImageContainer(&defaultAllocator, filename, targetFormat);
}

bimg::ImageContainer *Renderer::createImageContainer(cmrc::file *file, bimg::TextureFormat::Enum targetFormat)
{
    bimg::ImageContainer *img = nullptr;

    if (file->size() > 0)
    {
        img = bimg::imageParse(&defaultAllocator, file->begin(), file->size(), targetFormat);
    }

    return img;
}

bgfx::TextureHandle Renderer::createTextureHandle(char *filename, uint32_t *width, uint32_t *height, uint32_t *mipCount, bool isSrgb)
{
    bgfx::TextureHandle ret = FFNX_RENDERER_INVALID_HANDLE;
    bimg::ImageContainer *img = createImageContainer(filename);

    if (img != nullptr)
    {
        if (gl_check_texture_dimensions(img->m_width, img->m_height, filename) && doesItFitInMemory(img->m_size))
        {
            uint64_t flags = BGFX_SAMPLER_NONE;

            if (isSrgb)
                flags |= BGFX_TEXTURE_SRGB;
            else
                flags |= BGFX_TEXTURE_NONE;

            const bgfx::Memory *mem = bgfx::makeRef(img->m_data, img->m_size, RendererReleaseImageContainer, img);
            if (img->m_cubeMap)
            {
                ret = bgfx::createTextureCube(img->m_width, 1 < img->m_numMips, img->m_numLayers, bgfx::TextureFormat::Enum(img->m_format), flags, mem);
            }
            else
            {

                ret = bgfx::createTexture2D(img->m_width, img->m_height, 1 < img->m_numMips, img->m_numLayers, bgfx::TextureFormat::Enum(img->m_format), flags, mem);
            }

            *width = img->m_width;
            *height = img->m_height;
            *mipCount = img->m_numMips;

            if (bgfx::isValid(ret) && filename != nullptr)
                bgfx::setName(ret, filename);

            if (trace_all || trace_renderer)
                ffnx_trace("Renderer::%s: %u => %ux%u from filename %s\n", __func__, ret.idx, width, height, filename);
        }
    }

    return ret;
}

bgfx::TextureHandle Renderer::createTextureHandle(cmrc::file *file, char *filename, uint32_t *width, uint32_t *height, uint32_t *mipCount, bool isSrgb)
{
    bgfx::TextureHandle ret = FFNX_RENDERER_INVALID_HANDLE;
    bimg::ImageContainer *img = createImageContainer(file);

    if (img != nullptr)
    {
        if (gl_check_texture_dimensions(img->m_width, img->m_height, filename) && doesItFitInMemory(img->m_size))
        {
            uint64_t flags = BGFX_SAMPLER_NONE;

            if (isSrgb)
                flags |= BGFX_TEXTURE_SRGB;
            else
                flags |= BGFX_TEXTURE_NONE;

            const bgfx::Memory *mem = bgfx::makeRef(img->m_data, img->m_size, RendererReleaseImageContainer, img);
            if (img->m_cubeMap)
            {
                ret = bgfx::createTextureCube(img->m_width, 1 < img->m_numMips, img->m_numLayers, bgfx::TextureFormat::Enum(img->m_format), flags, mem);
            }
            else
            {

                ret = bgfx::createTexture2D(img->m_width, img->m_height, 1 < img->m_numMips, img->m_numLayers, bgfx::TextureFormat::Enum(img->m_format), flags, mem);
            }

            *width = img->m_width;
            *height = img->m_height;
            *mipCount = img->m_numMips;

            if (bgfx::isValid(ret) && filename != nullptr)
                bgfx::setName(ret, filename);

            if (trace_all || trace_renderer)
                ffnx_trace("Renderer::%s: %u => %ux%u from filename %s\n", __func__, ret.idx, width, height, filename);
        }
    }

    return ret;
}

uint32_t Renderer::createTextureLibPng(char *filename, uint32_t *width, uint32_t *height, bool isSrgb)
{
    bgfx::TextureHandle ret = FFNX_RENDERER_INVALID_HANDLE;
    bimg::ImageContainer *img = loadPng(&defaultAllocator, filename);

    if (img == nullptr)
    {
        return ret.idx;
    }

    const bgfx::Memory *mem = bgfx::makeRef(img->m_data, img->m_size, RendererReleaseImageContainer, img);

    uint64_t flags = BGFX_SAMPLER_NONE;

    if (isSrgb)
        flags |= BGFX_TEXTURE_SRGB;
    else
        flags |= BGFX_TEXTURE_NONE;

    ret = bgfx::createTexture2D(img->m_width, img->m_height, false, 1, bgfx::TextureFormat::Enum(img->m_format), flags, mem);

    *width = img->m_width;
    *height = img->m_height;

    if (bgfx::isValid(ret) && filename != nullptr)
        bgfx::setName(ret, filename);

    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s: %u => %ux%u from filename %s\n", __func__, ret.idx, *width, *height, filename);

    return ret.idx;
}

bool Renderer::saveTexture(const char *filename, uint32_t width, uint32_t height, const void *data)
{
    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s: %ux%u with filename %s\n", __func__, width, height, filename);

    if (bx::open(&defaultWriter, filename, false))
    {
        bimg::imageWritePng(&defaultWriter, width, height, width * 4, data, bimg::TextureFormat::BGRA8, false);

        bx::close(&defaultWriter);

        return true;
    }

    return false;
}

void Renderer::deleteTexture(uint16_t rt)
{
    worldTerrainTextures.erase(rt);
    if (rt > 0)
    {
        bgfx::TextureHandle handle = {rt};

        if (bgfx::isValid(handle))
        {
            bgfx::destroy(handle);

            if (trace_all || trace_renderer)
                ffnx_trace("Renderer::%s: %u Texture was valid and is now destroyed!\n", __func__, rt);
        }
    }
};

void Renderer::useTexture(uint16_t rt, uint32_t slot)
{
    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s: [%u] => %u\n", __func__, slot, rt);

    if (rt > 0)
    {
        internalState.texHandlers[slot] = {rt};
        if (slot == RendererTextureSlot::TEX_Y)
            isTexture(true);
    }
    else
    {
        internalState.texHandlers[slot] = BGFX_INVALID_HANDLE;
        if (slot == RendererTextureSlot::TEX_Y)
            isTexture(false);
    }
};

uint32_t Renderer::createBlitTexture(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    uint16_t newX = getInternalCoordX(x);
    uint16_t newY = getInternalCoordY(y);
    uint16_t newWidth = getInternalCoordX(width);
    uint16_t newHeight = getInternalCoordY(height);

    const auto format = internalState.bIsHDR ? bgfx::TextureFormat::RGB10A2 : bgfx::TextureFormat::RGBA16;
    bgfx::TextureInfo info;
    bgfx::calcTextureSize(info, newWidth, newHeight, 1, false, false, 1, format);
    if (!doesItFitInMemory(info.storageSize))
    {
        ffnx_error("Cannot initialize framebuffer texture %ux%u: insufficient memory for %u bytes\n", newWidth, newHeight, info.storageSize);
        return bgfx::kInvalidHandle;
    }
    const bgfx::Memory *pixels = bgfx::alloc(info.storageSize);
    if (pixels == nullptr)
    {
        ffnx_error("Cannot allocate %u bytes for framebuffer texture %ux%u\n", info.storageSize, newWidth, newHeight);
        return bgfx::kInvalidHandle;
    }
    // Native captures pad areas outside the screen with black.
    memset(pixels->data, 0, pixels->size);
    bgfx::TextureHandle ret = bgfx::createTexture2D(newWidth, newHeight, false, 1, format, BGFX_TEXTURE_BLIT_DST, pixels);

    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s: %u => XY(%u,%u) WH(%u,%u)\n", __func__, ret.idx, newX, newY, newWidth, newHeight);

    return ret.idx;
}

void Renderer::blitTexture(uint16_t dest, uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    uint16_t newX = getInternalCoordX(x);
    uint16_t newY = getInternalCoordY(y);
    uint16_t newWidth = getInternalCoordX(width);
    uint16_t newHeight = getInternalCoordY(height);

    uint16_t dstY = 0;

    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s: %u => XY(%u,%u) WH(%u,%u)\n", __func__, dest, newX, newY, newWidth, newHeight);

    if (getCaps()->originBottomLeft)
    {
        int _newY = framebufferHeight - (newY + newHeight);

        // If the new Y is a positive value, we can use it as it is
        if (_newY > 0)
        {
            newY = _newY;
            dstY = 0;
        }
        // Otherwise, it means we have to copy the whole source texture
        // but shift the result on the Y axis of the dest texture of the absolute negative difference
        else
        {
            newY = 0;
            dstY = ::abs(_newY);
        }
    }

    backendViewId++;

    bgfx::TextureHandle texHandle = {dest};
    if (newX < framebufferWidth && newY < framebufferHeight && dstY < newHeight)
    {
        const auto copyWidth = static_cast<uint16_t>(std::min<uint32_t>(newWidth, framebufferWidth - newX));
        const auto copyHeight = static_cast<uint16_t>(std::min<uint32_t>(newHeight - dstY, framebufferHeight - newY));
        bgfx::blit(backendViewId, {.handle = texHandle, .x = 0, .y = dstY}, {.handle = bgfx::getTexture(backendFrameBuffer, 0), .x = newX, .y = newY, .width = copyWidth, .height = copyHeight});
    }
    bgfx::touch(backendViewId);
    setClearFlags(false, false);

    backendViewId++;
    setClearFlags(false, false);
}

void Renderer::zoomBackendFrameBuffer(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
    if (!internalState.bHasDrawBeenDone)
        return;

    bgfx::TextureHandle textureHandle = bgfx::createTexture2D(width, height, false, 1, internalState.bIsHDR ? bgfx::TextureFormat::RGB10A2 : bgfx::TextureFormat::RGBA16, BGFX_TEXTURE_BLIT_DST);

    backendViewId++;
    bgfx::setViewClear(backendViewId, BGFX_CLEAR_NONE, internalState.clearColorValue, 1.0f);
    bgfx::touch(backendViewId);
    bgfx::blit(backendViewId, {.handle = textureHandle, .x = 0, .y = 0}, {.handle = bgfx::getTexture(backendFrameBuffer, 0), .x = x, .y = y, .width = width, .height = height});
    backendViewId++;
    bgfx::setViewClear(backendViewId, BGFX_CLEAR_NONE, internalState.clearColorValue, 1.0f);
    bgfx::touch(backendViewId);

    /*  y0    y2
     x0 +-----+ x2
        |    /|
        |   / |
        |  /  |
        | /   |
        |/    |
     x1 +-----+ x3
        y1    y3
    */

    // 0
    float x0 = wide_viewport_x;
    float y0 = wide_viewport_y;
    float u0 = 0.0f;
    float v0 = getCaps()->originBottomLeft ? 1.0f : 0.0f;
    // 1
    float x1 = x0;
    float y1 = wide_viewport_height;
    float u1 = u0;
    float v1 = getCaps()->originBottomLeft ? 0.0f : 1.0f;
    // 2
    float x2 = x0 + wide_viewport_width;
    float y2 = y0;
    float u2 = 1.0f;
    float v2 = v0;
    // 3
    float x3 = x2;
    float y3 = y1;
    float u3 = u2;
    float v3 = v1;

    struct nvertex vertices[] = {
        {x0, y0, 1.0f, 1.0f, 0xff000000, 0, u0, v0},
        {x1, y1, 1.0f, 1.0f, 0xff000000, 0, u1, v1},
        {x2, y2, 1.0f, 1.0f, 0xff000000, 0, u2, v2},
        {x3, y3, 1.0f, 1.0f, 0xff000000, 0, u3, v3},
    };
    WORD indices[] = {0, 1, 2, 1, 3, 2};

    backendProgram = RendererProgram::BLIT;

    useTexture(textureHandle.idx);

    bindVertexBuffer(vertices, 0, 4);
    bindIndexBuffer(indices, 6);

    doDepthTest(false);
    setCullMode(RendererCullMode::DISABLED);
    setBlendMode(RendererBlendMode::BLEND_DISABLED);
    setPrimitiveType();

    draw();

    if (bgfx::isValid(textureHandle))
        bgfx::destroy(textureHandle);
}

void Renderer::clearDepthBuffer()
{
    backendViewId++;
    bgfx::setViewMode(backendViewId, bgfx::ViewMode::Sequential);
    bgfx::setViewRect(backendViewId, 0, 0, getFramebufferDrawWidth(), framebufferHeight);
    bgfx::setViewFrameBuffer(backendViewId, backendFrameBuffer);
    bgfx::setViewClear(backendViewId, BGFX_CLEAR_DEPTH);
    bgfx::touch(backendViewId);

    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s: Clearing depth\n", __func__, backendViewId);
}

void Renderer::isMovie(bool flag)
{
    internalState.bIsMovie = flag;
};

void Renderer::isTLVertex(bool flag)
{
    internalState.bIsTLVertex = flag;
};

void Renderer::setBlendMode(RendererBlendMode mode)
{
    internalState.blendMode = mode;
};

void Renderer::isTexture(bool flag)
{
    internalState.bIsTexture = flag;
};

void Renderer::isFBTexture(bool flag, bool colorKey)
{
    internalState.bIsFBTexture = flag;
    internalState.bFBTextureColorKey = flag && colorKey;
};

void Renderer::isFullRange(bool flag)
{
    internalState.bIsMovieFullRange = flag;
};

void Renderer::doModulateAlpha(bool flag)
{
    internalState.bModulateAlpha = flag;
};

void Renderer::doTextureFiltering(bool flag)
{
    internalState.bDoTextureFiltering = flag;
};

void Renderer::doMirrorTextureWrap(bool flag)
{
    internalState.bDoMirrorTextureWrap = flag;
}

void Renderer::isExternalTexture(bool flag)
{
    internalState.bIsExternalTexture = flag;
}

bool Renderer::isHDR()
{
    return internalState.bIsHDR;
}

void Renderer::setMovieYUVFormat(bool eightBit, bool interleaved, bool p010)
{
    internalState.movieYUV8 = eightBit;
    internalState.movieUVInterleaved = interleaved;
    internalState.movieP010 = p010;
}

void Renderer::setMovieRGB(bool flag, float scaleX, float scaleY)
{
    internalState.bIsMovieRGB = flag;
    internalState.movieRGBScaleX = scaleX;
    internalState.movieRGBScaleY = scaleY;
}

void Renderer::setColorMatrix(ColorMatrixType cmtype)
{
    internalState.bIsMovieColorMatrix = cmtype;
}

void Renderer::setColorGamut(ColorGamutType cgtype)
{
    internalState.bIsMovieColorGamut = cgtype;
}

void Renderer::setOverallColorGamut(ColorGamutType cgtype)
{
    internalState.bIsOverallColorGamut = cgtype;
}

void Renderer::setGammaType(InverseGammaFunctionType gtype)
{
    internalState.bIsMovieGammaType = gtype;
};

void Renderer::setChromaLocationType(ChromaLocationType cltype)
{
    internalState.bChromaLocation = cltype;
};

void Renderer::setAlphaRef(RendererAlphaFunc func, float ref)
{
    internalState.alphaFunc = func;
    internalState.alphaRef = ref;
};

void Renderer::doAlphaTest(bool flag)
{
    internalState.bDoAlphaTest = flag;
};

void Renderer::setInterpolationQualifier(RendererInterpolationQualifier qualifier)
{
    switch (qualifier)
    {
    case RendererInterpolationQualifier::FLAT:
        backendProgram = RendererProgram::FLAT;
        if (trace_all || trace_renderer)
            ffnx_trace("Renderer::%s: FLAT\n", __func__);
        break;
    case RendererInterpolationQualifier::SMOOTH:
        backendProgram = RendererProgram::SMOOTH;
        if (trace_all || trace_renderer)
            ffnx_trace("Renderer::%s: SMOOTH\n", __func__);
        break;
    }
}

void Renderer::setPrimitiveType(RendererPrimitiveType type)
{
    if (trace_all || trace_renderer)
        ffnx_trace("Renderer::%s: %u\n", __func__, type);

    internalState.primitiveType = type;
};

void Renderer::setCullMode(RendererCullMode mode)
{
    internalState.cullMode = mode;
}

void Renderer::doDepthTest(bool flag)
{
    internalState.bDoDepthTest = flag;
}

void Renderer::doDepthWrite(bool flag)
{
    internalState.bDoDepthWrite = flag;
}

void Renderer::doScissorTest(bool flag)
{
    internalState.bDoScissorTest = flag;
}

void Renderer::setWireframeMode(bool flag)
{
    if (flag)
    {
        debugFlags = BGFX_DEBUG_WIREFRAME;
        bgfx::setDebug(debugFlags, BGFX_INVALID_HANDLE, debugTextScale);
    }
}

void Renderer::setViewMatrix(struct matrix *matrix)
{
    ::memcpy(internalState.viewMatrix, &matrix->m[0][0], sizeof(matrix->m));

    bx::mtxInverse(internalState.invViewMatrix, internalState.viewMatrix);

    internalState.isViewMatrixSet = true;

    if (uniform_log)
        printMatrix(__func__, internalState.viewMatrix);
}

float *Renderer::getViewMatrix()
{
    return internalState.viewMatrix;
}

float *Renderer::getInvViewMatrix()
{
    return internalState.invViewMatrix;
}

bool Renderer::isViewMatrixSet()
{
    return internalState.isViewMatrixSet;
}

void Renderer::resetViewMatrixFlag()
{
    internalState.isViewMatrixSet = false;
}

void Renderer::setWorldViewMatrix(struct matrix *matrix, bool calculateNormalMatrix)
{
    ::memcpy(internalState.worldViewMatrix, &matrix->m[0][0], sizeof(matrix->m));

    if (uniform_log)
        printMatrix(__func__, internalState.worldViewMatrix);

    if (calculateNormalMatrix)
    {
        struct matrix transpose;
        transpose_matrix(matrix, &transpose);
        struct matrix invTranspose;
        inverse_matrix(&transpose, &invTranspose);
        invTranspose._41 = 0.0;
        invTranspose._42 = 0.0;
        invTranspose._43 = 0.0;
        invTranspose._44 = 1.0;

        ::memcpy(internalState.normalMatrix, &invTranspose.m[0][0], sizeof(invTranspose.m));

        if (uniform_log)
            printMatrix(__func__, internalState.normalMatrix);
    }
}

float *Renderer::getWorldViewMatrix()
{
    return internalState.worldViewMatrix;
}

float *Renderer::getNormalMatrix()
{
    return internalState.normalMatrix;
}

void Renderer::setD3DViweport(struct matrix *matrix)
{
    ::memcpy(internalState.d3dViewMatrix, &matrix->m[0][0], sizeof(matrix->m));

    if (uniform_log)
        printMatrix(__func__, internalState.d3dViewMatrix);
};

void Renderer::setD3DProjection(struct matrix *matrix)
{
    ::memcpy(internalState.d3dProjectionMatrix, &matrix->m[0][0], sizeof(matrix->m));

    // Modify the projection matrix to prevent stretching
    if (widescreen_enabled)
    {
        float widescreenScale = round(float(game_width) / wide_viewport_width * 100) / 100.f;
        internalState.d3dProjectionMatrix[0] *= widescreenScale;
        internalState.d3dProjectionMatrix[8] *= widescreenScale;
    }

    // Modify the projection matrix to extend view distance
    if (enable_worldmap_external_mesh)
    {
        struct game_mode *mode = getmode_cached();
        if (mode->driver_mode == MODE_WORLDMAP)
        {
            const float f_offset = 0.0035f;
            const float n_offset = 0.0f;

            float a = internalState.d3dProjectionMatrix[10];
            float b = internalState.d3dProjectionMatrix[11];

            float f = b / (a + 1.0f) + f_offset;
            float n = b / (a - 1.0f) + n_offset;

            internalState.d3dProjectionMatrix[10] = -(f + n) / (f - n);
            internalState.d3dProjectionMatrix[11] = -(2 * f * n) / (f - n);
        }
    }

    if (uniform_log)
        printMatrix(__func__, internalState.d3dProjectionMatrix);
};

uint16_t Renderer::getInternalCoordX(uint16_t inX)
{
    if (widescreen_enabled)
        return (inX * framebufferWidth) / (wide_viewport_width);
    else
        return (inX * framebufferWidth) / (game_width);
}

uint16_t Renderer::getInternalCoordY(uint16_t inY)
{
    return (inY * framebufferHeight) / game_height;
}

uint16_t Renderer::getScalingFactor()
{
    return scalingFactor;
}

void Renderer::setTimeColor(bx::Vec3 color)
{
    internalState.TimeColor[0] = color.x;
    internalState.TimeColor[1] = color.y;
    internalState.TimeColor[2] = color.z;
}

void Renderer::setTimeEnabled(bool flag)
{
    internalState.TimeData[0] = static_cast<float>(flag);
}

void Renderer::setTimeFilterEnabled(bool flag)
{
    internalState.TimeData[1] = static_cast<float>(flag);
}

bool Renderer::isTimeFilterEnabled()
{
    return static_cast<bool>(internalState.TimeData[1]);
}

void Renderer::isSmoothSkinning(bool flag)
{
    internalState.bIsSmoothSkinning = flag;
}

void Renderer::setSmoothSkinningBoneMatrices(std::array<struct matrix, MAX_BONE_MATRICES> *matrix_palette, size_t joint_count)
{
    if (matrix_palette != nullptr)
    {
        // Only the joints the model actually has are copied and uploaded
        internalState.bone_matrix_count = static_cast<uint16_t>(std::clamp<size_t>(joint_count, 1, MAX_BONE_MATRICES));

        for (int i = 0; i < internalState.bone_matrix_count; ++i)
        {
            ::memcpy(&internalState.bone_matrices[16 * i], &(*matrix_palette)[i].m[0][0], sizeof((*matrix_palette)[i].m));
        }
    }
}

void Renderer::setSmoothSkinningUniforms()
{
    setUniform(RendererUniform::BONE_MATRICES, internalState.bone_matrices, internalState.bone_matrix_count);
}

void Renderer::setSphericalWorldRate(float value)
{
    internalState.sphericalWorldRate = value;
}

void Renderer::setFogEnabled(bool flag)
{
    internalState.bIsFogEnabled = flag;
}

bool Renderer::isFogEnabled()
{
    return internalState.bIsFogEnabled;
}

void Renderer::setGameLightData(light_data *lightdata)
{
    struct game_mode *mode = getmode_cached();
    internalState.kawaiColorOffset = ff7::field::kawai::post_lighting_color_uniform(current_state.kawai_effect, !ff8 && lightdata && game_lighting != GAME_LIGHTING_ORIGINAL);

    bool useGameLighting = !ff8 && game_lighting != GAME_LIGHTING_ORIGINAL && lightdata != nullptr;
    if (enable_worldmap_external_mesh && mode->driver_mode == MODE_WORLDMAP)
    {
        useGameLighting = false;
    }
    internalState.gameLightingFlags[2] = useGameLighting ? 1.0f : 0.0f;
    const bool kawaiActive = current_state.kawai_effect.kind != ff7::field::kawai::Kind::none;
    // Ordinary PC field textures use PC modulation; KAWAI and facial textures retain their PSX paths.
    internalState.gameLightingFlags[3] = !ff8 && (lightdata || kawaiActive) && (mode->driver_mode != MODE_FIELD || kawaiActive) && !(enable_worldmap_external_mesh && mode->driver_mode == MODE_WORLDMAP) ? 1.0f : 0.0f;
    // Material value 2 identifies field eyes and mouths, including replacement textures.
    if (!ff8 && current_state.psx_field_facial_texture)
        internalState.gameLightingFlags[3] = 2.0f;

    if (useGameLighting)
    {
        internalState.gameGlobalLightColor[0] = lightdata->global_light_color.r;
        internalState.gameGlobalLightColor[1] = lightdata->global_light_color.g;
        internalState.gameGlobalLightColor[2] = lightdata->global_light_color.b;
        internalState.gameGlobalLightColor[3] = 1.0f;

        internalState.gameLightColor1[0] = lightdata->light_color_1.r;
        internalState.gameLightColor1[1] = lightdata->light_color_1.g;
        internalState.gameLightColor1[2] = lightdata->light_color_1.b;
        internalState.gameLightColor1[3] = 1.0;

        internalState.gameLightColor2[0] = lightdata->light_color_2.r;
        internalState.gameLightColor2[1] = lightdata->light_color_2.g;
        internalState.gameLightColor2[2] = lightdata->light_color_2.b;
        internalState.gameLightColor2[3] = 1.0;

        internalState.gameLightColor3[0] = lightdata->light_color_3.r;
        internalState.gameLightColor3[1] = lightdata->light_color_3.g;
        internalState.gameLightColor3[2] = lightdata->light_color_3.b;
        internalState.gameLightColor3[3] = 1.0;

        if (mode->driver_mode == MODE_WORLDMAP)
        {
            internalState.gameLightDir1[0] = lightdata->light_dir_1.x;
            internalState.gameLightDir1[1] = lightdata->light_dir_1.z;
            internalState.gameLightDir1[2] = lightdata->light_dir_1.y;

            internalState.gameLightDir2[0] = lightdata->light_dir_2.x;
            internalState.gameLightDir2[1] = lightdata->light_dir_2.z;
            internalState.gameLightDir2[2] = lightdata->light_dir_2.y;

            internalState.gameLightDir3[0] = lightdata->light_dir_3.x;
            internalState.gameLightDir3[1] = lightdata->light_dir_3.z;
            internalState.gameLightDir3[2] = lightdata->light_dir_3.y;
        }
        else
        {
            internalState.gameLightDir1[0] = -lightdata->light_dir_1.x;
            internalState.gameLightDir1[1] = -lightdata->light_dir_1.y;
            internalState.gameLightDir1[2] = -lightdata->light_dir_1.z;

            internalState.gameLightDir2[0] = -lightdata->light_dir_2.x;
            internalState.gameLightDir2[1] = -lightdata->light_dir_2.y;
            internalState.gameLightDir2[2] = -lightdata->light_dir_2.z;

            internalState.gameLightDir3[0] = -lightdata->light_dir_3.x;
            internalState.gameLightDir3[1] = -lightdata->light_dir_3.y;
            internalState.gameLightDir3[2] = -lightdata->light_dir_3.z;
        }

        internalState.gameScriptedLightColor[0] = lightdata->scripted_light_color.r;
        internalState.gameScriptedLightColor[1] = lightdata->scripted_light_color.g;
        internalState.gameScriptedLightColor[2] = lightdata->scripted_light_color.b;
    }
    else
    {
        internalState.gameGlobalLightColor[0] = 1.0;
        internalState.gameGlobalLightColor[1] = 1.0;
        internalState.gameGlobalLightColor[2] = 1.0;
        internalState.gameGlobalLightColor[3] = 1;

        internalState.gameLightColor1[0] = 0;
        internalState.gameLightColor1[1] = 0;
        internalState.gameLightColor1[2] = 0;
        internalState.gameLightColor1[3] = 0;

        internalState.gameLightColor2[0] = 0;
        internalState.gameLightColor2[1] = 0;
        internalState.gameLightColor2[2] = 0;
        internalState.gameLightColor2[3] = 0;

        internalState.gameLightColor3[0] = 0;
        internalState.gameLightColor3[1] = 0;
        internalState.gameLightColor3[2] = 0;
        internalState.gameLightColor3[3] = 0;

        internalState.gameLightDir1[0] = 0;
        internalState.gameLightDir1[1] = 0;
        internalState.gameLightDir1[2] = 0;

        internalState.gameLightDir2[0] = 0;
        internalState.gameLightDir2[1] = 0;
        internalState.gameLightDir2[2] = 0;

        internalState.gameLightDir3[0] = 0;
        internalState.gameLightDir3[1] = 0;
        internalState.gameLightDir3[2] = 0;

        internalState.gameScriptedLightColor[0] = 1.0;
        internalState.gameScriptedLightColor[1] = 1.0;
        internalState.gameScriptedLightColor[2] = 1.0;
    }
    if (!ff8 && current_state.psx_field_facial)
    {
        for (size_t i = 0; i < 3; ++i)
            internalState.gameScriptedLightColor[i] = current_state.psx_field_facial_filter[i];
        if (current_state.kawai_effect.kind == ff7::field::kawai::Kind::color_offset)
        {
            for (size_t i = 0; i < 3; ++i)
                internalState.kawaiColorOffset[i] = std::floor(current_state.kawai_effect.color[i]) / 255.0f;
            internalState.kawaiColorOffset[3] = 1;
        }
    }
}
