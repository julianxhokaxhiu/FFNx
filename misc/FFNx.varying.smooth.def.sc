smooth vec4 v_color0    : COLOR0    = vec4(0.0, 0.0, 0.0, 0.0);
centroid vec2 v_texcoord0 : TEXCOORD0 = vec2(0.0, 0.0);
flat vec4 v_texBounds0 : TEXCOORD1 = vec4(0.0, 0.0, 0.0, 0.0);
vec4 v_position0 : TEXCOORD4 = vec4(0.0, 0.0, 0.0, 0.0);
vec4 v_shadow0 : TEXCOORD5 = vec4(0.0, 0.0, 0.0, 0.0);
vec3 v_normal0 : NORMAL = vec3(0.0, 0.0, 0.0);
vec3 v_normal1 : TEXCOORD6 = vec3(0.0, 0.0, 0.0);
smooth vec3 v_gameLight0 : TEXCOORD7 = vec3(1.0, 1.0, 1.0);

vec4 a_position  : POSITION;
vec4 a_color0    : COLOR0;
vec2 a_texcoord0 : TEXCOORD0;
vec3 a_normal : NORMAL;
vec4 a_weight : BLENDWEIGHT;
ivec4 a_indices : BLENDINDICES;