/****************************************************************************/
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

// This shader is never used for 2D elements.
// This shader is used for 3D elements when advanced lighting is enabled.

$input v_color0, v_texcoord0, v_position0, v_shadow0, v_normal0, v_gameLight0

#include <bgfx/bgfx_shader.sh>
#include "FFNx.lighting.sh"

// TEX_YUV
SAMPLER2D(tex_0, 0); // Y
SAMPLER2D(tex_1, 1); // U
SAMPLER2D(tex_2, 2); // V
// TEX_NML
SAMPLER2D(tex_5, 5);
// TEX_PBR
SAMPLER2D(tex_6, 6);

uniform vec4 VSFlags;
uniform vec4 FSAlphaFlags;
uniform vec4 FSMiscFlags;
uniform vec4 FSHDRFlags;
uniform vec4 FSTexFlags;
uniform vec4 WMFlags;
uniform vec4 PSXWorldDither;

uniform vec4 lightingSettings;
uniform vec4 lightingDebugData;
uniform vec4 materialData;
uniform vec4 materialScaleData;
uniform vec4 iblData;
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

// ---
#define debugOutput lightingDebugData.z
#define DEBUG_OUTPUT_DISABLED 0
#define DEBUG_OUTPUT_COLOR 1
#define DEBUG_OUTPUT_NORMAL 2
#define DEBUG_OUTPUT_ROUGHNESS 3
#define DEBUG_OUTPUT_METALLIC 4
#define DEBUG_OUTPUT_AO 5
#define DEBUG_OUTPUT_SPECULAR 6
#define DEBUG_OUTPUT_IBL_SPECULAR 7
#define DEBUG_OUTPUT_IBL_DIFFUSE 8

#define isPbrTextureEnabled lightingSettings.x > 0.0
#define isEnvironmentLightingEnabled lightingSettings.y > 0.0

#define isFogEnabled WMFlags.y > 0.0
#define isPSXWorld WMFlags.z > 0.0

#define isNmlTextureLoaded FSTexFlags.x > 0.0
#define isPbrTextureLoaded FSTexFlags.y > 0.0
#define isIblTextureLoaded FSTexFlags.z > 0.0

#define gameLightingMode gameLightingFlags.x
#define isPSXFieldFacial gameLightingFlags.y > 0.0
#define useGameLighting gameLightingFlags.z > 0.0
#define isPSXGameMaterial gameLightingFlags.w > 0.0 && !(isTLVertex)
#define isPSXFieldFacialTexture gameLightingFlags.w > 1.5 && !(isTLVertex)
#define isReplacementTexture FSTexFlags.w > 0.0
#define isReplacementTEX FSTexFlags.w > 1.5
#define GAME_LIGHTING_PER_VERTEX 1
#define GAME_LIGHTING_PER_PIXEL 2

void main()
{
    // v_color0 is used for solid-color polygon faces (e.g., all original FF7 models) and colorizing textures
    // (Not used for solid-color 2D elements b/c this shader isn't used for 2D elements.)
    vec4 color = v_color0; //previously linearized in vertex shader
    vec3 facialColor = isPSXFieldFacial || isPSXWorld ? color.rgb : toGamma(color.rgb);
    if (!(isTLVertex) && useGameLighting && gameLightingMode == GAME_LIGHTING_PER_PIXEL && debugOutput == DEBUG_OUTPUT_DISABLED)
    {
        vec3 worldNormal = normalize(mul(invViewMatrix, vec4(normalize(v_normal0), 0)).xyz);
        facialColor = ApplyPSXGameLighting(facialColor, worldNormal, gameGlobalLightColor.rgb,
            gameLightColor1.rgb, gameLightColor2.rgb, gameLightColor3.rgb,
            gameLightDir1.xyz, gameLightDir2.xyz, gameLightDir3.xyz, true) * gameScriptedLightColor.rgb;
    }
    if (useGameLighting && !(isPSXFieldFacial) && debugOutput == DEBUG_OUTPUT_DISABLED)
    {
        facialColor = ApplyKawaiColorOffset(facialColor, kawaiColorOffset);
        if (!(isPSXWorld)) color.rgb = toLinear(facialColor);
    }
    float worldDither = GetPSXWorldDither(gl_FragCoord.xy, PSXWorldDither);
    if (isPSXFieldFacial)
    {
        facialColor = ApplyKawaiColorOffset(facialColor, kawaiColorOffset);
        facialColor = floor(saturate(facialColor * gameScriptedLightColor.rgb) * 255.0 + vec3_splat(0.0001)) / 255.0;
        color.rgb = toLinear(facialColor);
    }
    else if (!(isReplacementTEX) && PSXWorldDither.w > 1.5) color.rgb = ApplyPSXWorldAverageDither(color.rgb);
    else if (isPSXWorld) color.rgb = isReplacementTEX ? toLinear(facialColor) : ApplyPSXWorldColorPrecision(facialColor, worldDither);
    vec4 color_nml = vec4(0.0, 0.0, 0.0, 0.0);
    vec4 color_pbr = vec4(0.0, 0.0, 0.0, 0.0);

    if (isTexture)
    {
        // if (isYUV) stanza removed because unreachable

        // This stanza pertains to textures on 3D objects if advanced lighting is enabled
        vec4 texture_color = texture2D(tex_0, v_texcoord0.xy);

        if (isFBTexture) texture_color.a = 1.0;

        if (isNmlTextureLoaded) color_nml = texture2D(tex_5, v_texcoord0.xy);
        if (isPbrTextureLoaded) color_pbr = texture2D(tex_6, v_texcoord0.xy);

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

            color.rgb = toLinear(toGamma(v_color0.rgb) * texture_color.rgb);
        }
        else if (isPSXFieldFacialTexture || (!(isReplacementTexture) && (isPSXFieldFacial || (isPSXGameMaterial && !(isPSXWorld))))) color.rgb = ApplyPSXFieldModulation(facialColor, texture_color.rgb, isReplacementTexture);
        else if (isPSXWorld && !(isReplacementTEX)) color.rgb = ApplyPSXWorldModulation(useGameLighting ? facialColor : v_color0.rgb, texture_color.rgb, worldDither, PSXWorldDither.w, WMFlags.z > 1.5);
        else color.rgb *= texture_color.rgb;

        // multiply by v_color0
        if (modulateAlpha) color.a *= texture_color.a;
        else color.a = texture_color.a;


    }

    vec3 normal = vec3(0.0, 0.0, 0.0);
    if(isTLVertex)
    {
        gl_FragColor = color;
        if(isTimeFilterEnabled)
        {
            gl_FragColor.rgb *= TimeColor.rgb;
        }
    }
    else
    {
        // Shadow UV
        vec3 shadowUv = v_shadow0.xyz / v_shadow0.w;

        // View Direction
        vec3 viewDir = normalize(-v_position0.xyz);

        // Normal
        normal = normalize(v_normal0);
        if(isNmlTextureLoaded && isPbrTextureEnabled) normal = perturb_normal(normal, v_position0.xyz, color_nml.rgb, v_texcoord0.xy );

        // Roughness
        float perceptualRoughness = materialData.x;
        if(isPbrTextureLoaded && isPbrTextureEnabled) perceptualRoughness = color_pbr.r * materialScaleData.x;
        float roughness = min(max(0.001, perceptualRoughness * perceptualRoughness), 1.0);

        // Metallic
        float metallic = materialData.y;
        if(isPbrTextureLoaded && isPbrTextureEnabled) metallic = color_pbr.g * materialScaleData.y;
        metallic = min(1.0, metallic);

        // Specular (dielectric)
        float specular = materialData.z;
        if(isPbrTextureLoaded && isPbrTextureEnabled) specular = color_pbr.b * materialScaleData.z;
        specular = min(1.0, specular);

        // Ambient Occlusion
        float ao = 1.0;
        if(isPbrTextureLoaded && isPbrTextureEnabled) ao = color_pbr.a;

        // Luminance
        vec3 luminance = calcLuminance(color.rgb, v_position0.xyz, viewDir, normal, perceptualRoughness, roughness, metallic, specular, shadowUv);

        // Indirect Luminance
        vec3 indirectLuminance = vec3_splat(0.0);
        vec3 specularIbl = vec3_splat(0.0);
        vec3 diffuseIbl = vec3_splat(0.0);
        if(isIblTextureLoaded && isEnvironmentLightingEnabled)
        {
            // Specular IBL
            vec3 R = mul(invViewMatrix, vec4(reflect(-viewDir, normal), 0)).xyz;
            float iblMipCount = iblData.x;
            float iblLod = CalcMipmapFromRoughness(roughness, iblMipCount);
            specularIbl = textureCubeLod(tex_7, R, iblLod).rgb;

            // Diffuse IBL
            vec3 worldNormal = mul(invViewMatrix, vec4(normal, 0)).xyz;
            diffuseIbl = textureCube(tex_8, worldNormal).rgb;

            indirectLuminance = CalcIblIndirectLuminance(color.rgb, specularIbl, diffuseIbl, viewDir, normal, roughness, metallic, specular, ao);
        }
        else
        {
            indirectLuminance = CalcConstIndirectLuminance(color.rgb);
        }

        if(debugOutput == DEBUG_OUTPUT_COLOR)
        {
            gl_FragColor = color;
        }
        else if(debugOutput == DEBUG_OUTPUT_NORMAL)
        {
            gl_FragColor = vec4(0.5 * normal + 0.5, 1.0);
        }
        else if(debugOutput == DEBUG_OUTPUT_ROUGHNESS)
        {
            gl_FragColor = vec4(vec3_splat(perceptualRoughness), 1.0);
        }
        else if(debugOutput == DEBUG_OUTPUT_METALLIC)
        {
            gl_FragColor = vec4(vec3_splat(metallic), 1.0);
        }
        else if(debugOutput == DEBUG_OUTPUT_AO)
        {
            gl_FragColor = vec4(vec3_splat(ao), 1.0);
        }
        else if(debugOutput == DEBUG_OUTPUT_SPECULAR)
        {
            gl_FragColor = vec4(vec3_splat(specular), 1.0);
        }
        else if(debugOutput == DEBUG_OUTPUT_IBL_SPECULAR)
        {
            gl_FragColor = vec4(specularIbl, 1.0);
        }
        else if(debugOutput == DEBUG_OUTPUT_IBL_DIFFUSE)
        {
            gl_FragColor = vec4(diffuseIbl, 1.0);
        }
        else
        {
            gl_FragColor = vec4(luminance + indirectLuminance, color.a);
        }

        if (isFogEnabled && debugOutput == DEBUG_OUTPUT_DISABLED ) gl_FragColor.rgb = ApplyWorldFog(gl_FragColor.rgb, v_position0.xyz);
    }

    // return to sRGB gamma space so we can do alpha blending the same way FF7/8 did.
    gl_FragColor.rgb = toGamma(gl_FragColor.rgb);
    if (!(isTLVertex) && !(isPSXFieldFacial) && !(useGameLighting) && debugOutput == DEBUG_OUTPUT_DISABLED && kawaiColorOffset.w > 0.0)
        gl_FragColor.rgb = ApplyKawaiColorOffset(gl_FragColor.rgb, kawaiColorOffset);

}
