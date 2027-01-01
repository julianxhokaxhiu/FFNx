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

// This shader is always used for 2D elements.
// This shader is used for 3D elements when advanced lighting is disabled.

$input v_color0, v_texcoord0, v_position0, v_normal0, v_normal1, v_gameLight0, v_texBounds0

#include <bgfx/bgfx_shader.sh>
#include "FFNx.common.sh"

SAMPLER2D(tex_0, 0);
SAMPLER2D(tex_1, 1);
SAMPLER2D(tex_2, 2);

uniform mat4 invViewMatrix;

uniform vec4 VSFlags;
uniform vec4 FSAlphaFlags;
uniform vec4 FSMiscFlags;
uniform vec4 FSHDRFlags;
uniform vec4 FSTexFlags;
uniform vec4 WMFlags;
uniform vec4 PSXWorldDither;
uniform vec4 TimeColor;
uniform vec4 TimeData;
uniform vec4 gameLightingFlags;
uniform vec4 gameGlobalLightColor;
uniform vec4 gameLightColor1;
uniform vec4 gameLightColor2;
uniform vec4 gameLightColor3;
uniform vec4 gameLightDir1;
uniform vec4 gameLightDir2;
uniform vec4 gameLightDir3;
uniform vec4 gameScriptedLightColor;
uniform vec4 kawaiColorOffset;

#define isTLVertex VSFlags.x > 0.0
#define isFBTexture VSFlags.z > 0.0
#define isNotFBTexture VSFlags.z < 0.00001
#define isTexture VSFlags.w > 0.0
// ---
#define inAlphaRef FSAlphaFlags.x

#define isAlphaNever abs(FSAlphaFlags.y - 0.0) < 0.00001
#define isAlphaLess abs(FSAlphaFlags.y - 1.0) < 0.00001
#define isAlphaEqual abs(FSAlphaFlags.y - 2.0) < 0.00001
#define isAlphaLEqual abs(FSAlphaFlags.y - 3.0) < 0.00001
#define isAlphaGreater abs(FSAlphaFlags.y - 4.0) < 0.00001
#define isAlphaNotEqual abs(FSAlphaFlags.y - 5.0) < 0.00001
#define isAlphaGEqual abs(FSAlphaFlags.y - 6.0) < 0.00001

#define doAlphaTest FSAlphaFlags.z > 0.0
#define fbTextureColorKey FSAlphaFlags.w > 0.0


// ---
#define modulateAlpha FSMiscFlags.z > 0.0

#define isHDR FSHDRFlags.x > 0.0
#define monitorNits FSHDRFlags.y

#define isTimeEnabled TimeData.x > 0.0
#define isTimeFilterEnabled TimeData.x > 0.0 && TimeData.y > 0.0

#define gameLightingMode gameLightingFlags.x
#define isPSXFieldFacial gameLightingFlags.y > 0.0
#define useGameLighting gameLightingFlags.z > 0.0
#define isPSXGameMaterial gameLightingFlags.w > 0.0 && !(isTLVertex)
#define isPSXFieldFacialTexture gameLightingFlags.w > 1.5 && !(isTLVertex)
#define isReplacementTexture FSTexFlags.w > 0.0
#define isReplacementTEX FSTexFlags.w > 1.5
#define GAME_LIGHTING_PER_VERTEX 1
#define GAME_LIGHTING_PER_PIXEL 2

#define isFogEnabled WMFlags.y > 0.0
#define isPSXWorld WMFlags.z > 0.0
#define isPSXWorldRadar (WMFlags.w > 0.5 && WMFlags.w < 1.5)
#define isPSXWorldMeteor WMFlags.w > 1.5
#define hasTexBounds max(v_texBounds0.z, v_texBounds0.w) > 0.0

vec4 FilterPSXWorldMeteorEdge(vec4 originalColor, vec2 coordinates)
{
    ivec2 dimensions = textureSize(tex_0, 0);
    vec2 position = coordinates * vec2(dimensions) - vec2_splat(0.5);
    ivec2 base = ivec2(floor(position));
    ivec2 maximum = dimensions - ivec2(1, 1);
    vec4 c00 = texelFetch(tex_0, clamp(base, ivec2(0, 0), maximum), 0);
    vec4 c10 = texelFetch(tex_0, clamp(base + ivec2(1, 0), ivec2(0, 0), maximum), 0);
    vec4 c01 = texelFetch(tex_0, clamp(base + ivec2(0, 1), ivec2(0, 0), maximum), 0);
    vec4 c11 = texelFetch(tex_0, clamp(base + ivec2(1, 1), ivec2(0, 0), maximum), 0);
    if (min(min(c00.a, c10.a), min(c01.a, c11.a)) > 0.0 ||
        max(max(c00.a, c10.a), max(c01.a, c11.a)) == 0.0) return originalColor;

    // Blend encoded contributions into transparent black; ADD already ignores alpha.
    vec2 weight = fract(position);
    vec3 rgb = mix(mix(toGamma(c00.rgb), toGamma(c10.rgb), weight.x),
        mix(toGamma(c01.rgb), toGamma(c11.rgb), weight.x), weight.y);
    float alpha = mix(mix(c00.a, c10.a, weight.x), mix(c01.a, c11.a, weight.x), weight.y);
    return vec4(toLinear(rgb), alpha);
}

// Averages the texels a pixel covers, without leaving the texture area of its face (bounds: min UV, max UV).
// Nearest sampling takes a single one of them, a different one at each movement.
vec4 SampleFaceTexels(vec2 coordinates, vec4 bounds, vec2 dx, vec2 dy)
{
    // The texel at the center decides the transparency, so cutouts keep their shape.
    vec4 result = texture2DGrad(tex_0, clamp(coordinates, bounds.xy, bounds.zw), dx * 0.25, dy * 0.25);
    vec2 dimensions = vec2(textureSize(tex_0, 0));
    vec2 halfPixel = (abs(dx) + abs(dy)) * 0.5;
    vec2 first = floor(clamp(coordinates - halfPixel, bounds.xy, bounds.zw) * dimensions);
    vec2 last = floor(clamp(coordinates + halfPixel, bounds.xy, bounds.zw) * dimensions);
    if (result.a == 0.0 || all(equal(first, last))) return result;

    // Two samples per texel in each direction: a tilted face has many texels per pixel in one of them
    vec2 texels = vec2(length(dx * dimensions), length(dy * dimensions));
    vec2 count = clamp(ceil(texels * 2.0), vec2_splat(4.0), vec2_splat(16.0));
    vec4 sum = vec4_splat(0.0);
    for (float y = 0.5; y < count.y; y += 1.0)
    {
        for (float x = 0.5; x < count.x; x += 1.0)
        {
            vec2 position = coordinates + dx * (x / count.x - 0.5) + dy * (y / count.y - 0.5);
            vec4 texel = texture2DGrad(tex_0, clamp(position, bounds.xy, bounds.zw), dx / count.x, dy / count.y);
            if (texel.a > 0.0) sum += vec4(texel.rgb, 1.0);
        }
    }
    if (sum.a > 0.0) result.rgb = sum.rgb / sum.a;
    return result;
}

void main()
{
    // v_color0 is used for solid 2D colors (e.g., textbox backgrounds), solid-color polygon faces (e.g., all original FF7 models), and colorizing textures
    vec4 color = v_color0;
    if (!(isTLVertex) && useGameLighting && gameLightingMode == GAME_LIGHTING_PER_PIXEL)
    {
        vec3 worldNormal = normalize(mul(invViewMatrix, vec4(normalize(v_normal0), 0)).xyz);
        color.rgb = ApplyPSXGameLighting(color.rgb, worldNormal, gameGlobalLightColor.rgb,
            gameLightColor1.rgb, gameLightColor2.rgb, gameLightColor3.rgb,
            gameLightDir1.xyz, gameLightDir2.xyz, gameLightDir3.xyz, true) * gameScriptedLightColor.rgb;
    }
    vec3 facialColor = color.rgb;
    if (useGameLighting && !(isPSXFieldFacial) && kawaiColorOffset.w > 0.0)
    {
        facialColor = ApplyKawaiColorOffset(facialColor, kawaiColorOffset);
        color.rgb = facialColor;
    }
    float worldDither = GetPSXWorldDither(gl_FragCoord.xy, PSXWorldDither);
    if (isPSXFieldFacial)
    {
        facialColor = ApplyKawaiColorOffset(facialColor, kawaiColorOffset);
        facialColor = floor(saturate(facialColor * gameScriptedLightColor.rgb) * 255.0 + vec3_splat(0.0001)) / 255.0;
        color.rgb = toLinear(facialColor);
    }
    else if (!(isReplacementTEX) && PSXWorldDither.w > 1.5) color.rgb = ApplyPSXWorldAverageDither(color.rgb);
    else if (!(isReplacementTEX) && (isPSXWorld || PSXWorldDither.w > 0.5)) color.rgb = ApplyPSXWorldColorPrecision(color.rgb, worldDither);
    else color.rgb = toLinear(color.rgb);

    if (isTexture)
    {
        // Handling for YUV movies was moved to separate shaders

        // This stanza pertains to 2D textures (aside from YUV movies) and textures on 3D objects if advanced lighting is disabled
        vec4 texture_color = texture2D(tex_0, v_texcoord0.xy);
        vec2 texcoordDx = dFdx(v_texcoord0.xy);
        vec2 texcoordDy = dFdy(v_texcoord0.xy);
        if (isNotFBTexture && hasTexBounds) texture_color = SampleFaceTexels(v_texcoord0.xy, v_texBounds0, texcoordDx, texcoordDy);
        if (isPSXWorldMeteor) texture_color = FilterPSXWorldMeteorEdge(texture_color, v_texcoord0.xy);

        // Captured RGB surfaces have no alpha, regardless of render-target alpha.
        if (isFBTexture) texture_color.a = 1.0;

        if (doAlphaTest)
        {
            //NEVER
            if (isAlphaNever) discard;

            //LESS
            if (isAlphaLess)
            {
                if (!(texture_color.a < inAlphaRef)) discard;
            }

            //EQUAL
            if (isAlphaEqual)
            {
                if (!(texture_color.a == inAlphaRef)) discard;
            }

            //LEQUAL
            if (isAlphaLEqual)
            {
                if (!(texture_color.a <= inAlphaRef)) discard;
            }

            //GREATER
            if (isAlphaGreater)
            {
                if (!(texture_color.a > inAlphaRef)) discard;
            }

            //NOTEQUAL
            if (isAlphaNotEqual)
            {
                if (!(texture_color.a != inAlphaRef)) discard;
            }

            //GEQUAL
            if (isAlphaGEqual)
            {
                if (!(texture_color.a >= inAlphaRef)) discard;
            }
        }

        // check for some discard conditions
        if (isNotFBTexture && texture_color.a == 0.0) discard;
        if (isFBTexture)
        {
            if (fbTextureColorKey && all(equal(texture_color.rgb, vec3_splat(0.0)))) discard;

            // The original framebuffer modulation operates on encoded RGB.
            color.rgb = toLinear(v_color0.rgb * texture_color.rgb);
        }
        else if (isPSXFieldFacialTexture || (!(isReplacementTexture) && (isPSXFieldFacial || (isPSXGameMaterial && !(isPSXWorld))))) color.rgb = ApplyPSXFieldModulation(facialColor, texture_color.rgb, isReplacementTexture);
        else if (isPSXWorld && !(isReplacementTEX)) color.rgb = ApplyPSXWorldModulation(useGameLighting ? facialColor : v_color0.rgb, texture_color.rgb, worldDither, PSXWorldDither.w, WMFlags.z > 1.5);
        else color.rgb *= texture_color.rgb;

        // multiply by v_color0
        if (modulateAlpha) color.a *= texture_color.a;
        else color.a = texture_color.a;

        // PSX radar texels all use one 50% blend, including semitransparent black.
        if (isPSXWorldRadar) color.a = 0.5;

    } //end if (isTexture)

    if (isTimeFilterEnabled) color.rgb *= TimeColor.rgb;

    if (!(isTLVertex) && isFogEnabled) color.rgb = ApplyWorldFog(color.rgb, v_position0.xyz);

    // return to sRGB gamma space so we can do alpha blending the same way FF7/8 did.
    color.rgb = toGamma(color.rgb);

    if (!(isTLVertex) && !(isPSXFieldFacial) && !(useGameLighting) && kawaiColorOffset.w > 0.0)
        color.rgb = ApplyKawaiColorOffset(color.rgb, kawaiColorOffset);

    gl_FragColor = color;
}
