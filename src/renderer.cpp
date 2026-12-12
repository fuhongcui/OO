#include "renderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <stb_image.h>

namespace
{
struct Vert
{
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    float face;
};

bool CheckShader(GLuint shader)
{
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    GLint size = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &size);
    if(size > 1)
    {
        char* info = new char[size];
        std::memset(info, 0x0, size);
        GLsizei realSize = 0;
        glGetShaderInfoLog(shader, size, &realSize, info);
        std::cout << info << std::endl;
        delete [] info;
    }
    if(!ok)
    {
        std::cout << "shader error !!!!!!!!" << std::endl;
        return false;
    }
    return true;
}

bool CheckProgram(GLuint program)
{
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    GLint size = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &size);
    if(size > 1)
    {
        char* info = new char[size];
        std::memset(info, 0x0, size);
        GLsizei realSize = 0;
        glGetProgramInfoLog(program, size, &realSize, info);
        std::cout << info << std::endl;
        delete [] info;
    }
    if(!ok)
    {
        std::cout << "program error !!!!!!!!" << std::endl;
        return false;
    }
    return true;
}

GLuint MakeProgram(const char* vss, const char* fss)
{
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(vs, 1, &vss, nullptr);
    glShaderSource(fs, 1, &fss, nullptr);
    glCompileShader(vs);
    if(!CheckShader(vs))
    {
        return 0;
    }
    glCompileShader(fs);
    if(!CheckShader(fs))
    {
        return 0;
    }
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    if(!CheckProgram(program))
    {
        return 0;
    }
    return program;
}

void AddFace(std::vector<Vert>& verts, std::vector<unsigned int>& indices, const glm::vec3& normal, const glm::vec3& tangent, const glm::vec3& bitangent, float face)
{
    glm::vec3 center = normal * 0.5f;
    glm::vec3 p0 = center - tangent * 0.5f - bitangent * 0.5f;
    glm::vec3 p1 = center + tangent * 0.5f - bitangent * 0.5f;
    glm::vec3 p2 = center + tangent * 0.5f + bitangent * 0.5f;
    glm::vec3 p3 = center - tangent * 0.5f + bitangent * 0.5f;
    unsigned int base = (unsigned int)verts.size();
    verts.push_back({p0, normal, glm::vec2(0.f, 0.f), face});
    verts.push_back({p1, normal, glm::vec2(1.f, 0.f), face});
    verts.push_back({p2, normal, glm::vec2(1.f, 1.f), face});
    verts.push_back({p3, normal, glm::vec2(0.f, 1.f), face});
    indices.push_back(base);
    indices.push_back(base + 1);
    indices.push_back(base + 2);
    indices.push_back(base);
    indices.push_back(base + 2);
    indices.push_back(base + 3);
}

void FillPattern(std::vector<unsigned char>& rgb, int size, int kind)
{
    rgb.resize(size * size * 3);
    for(int y = 0; y < size; ++y)
    {
        for(int x = 0; x < size; ++x)
        {
            unsigned char* p = &rgb[(y * size + x) * 3];
            bool on = false;
            if(kind == 0)
            {
                on = ((x / 16) + (y / 16)) % 2 == 0;
            }
            else if(kind == 1)
            {
                on = (y / 10) % 2 == 0;
            }
            else if(kind == 2)
            {
                int cx = (x % 32) - 16;
                int cy = (y % 32) - 16;
                on = cx * cx + cy * cy < 70;
            }
            else
            {
                on = ((x + y) / 12) % 2 == 0;
            }
            unsigned char v = on ? 235 : 40;
            p[0] = v;
            p[1] = (unsigned char)(on ? 180 : 50);
            p[2] = (unsigned char)(on ? 90 : 70);
        }
    }
}

bool LoadRgb(const char* path, std::vector<unsigned char>& rgb, int& w, int& h)
{
    int n = 0;
    stbi_set_flip_vertically_on_load(1);
    unsigned char* data = stbi_load(path, &w, &h, &n, 3);
    if(data == nullptr)
    {
        std::cout << "texture miss " << path << std::endl;
        return false;
    }
    rgb.assign(data, data + w * h * 3);
    stbi_image_free(data);
    return true;
}

void ResizeRgb(const std::vector<unsigned char>& src, int sw, int sh, std::vector<unsigned char>& dst, int size)
{
    dst.resize(size * size * 3);
    for(int y = 0; y < size; ++y)
    {
        int sy = y * sh / size;
        if(sy >= sh)
        {
            sy = sh - 1;
        }
        for(int x = 0; x < size; ++x)
        {
            int sx = x * sw / size;
            if(sx >= sw)
            {
                sx = sw - 1;
            }
            const unsigned char* s = &src[(sy * sw + sx) * 3];
            unsigned char* d = &dst[(y * size + x) * 3];
            d[0] = s[0];
            d[1] = s[1];
            d[2] = s[2];
        }
    }
}

const char* kShadowVs = R"glsl(
#version 430
layout (location = 0) in vec3 position;

struct Instance
{
    mat4 model;
    vec4 colorId;
    vec4 extra;
};

layout (std430, binding = 0) buffer CubeBuf
{
    Instance cubes[];
};

uniform mat4 matrix_light;

void main()
{
    gl_Position = matrix_light * cubes[gl_InstanceID].model * vec4(position, 1.0);
}
)glsl";

const char* kShadowFs = R"glsl(
#version 430
void main()
{
}
)glsl";

const char* kCubeVs = R"glsl(
#version 430
layout (location = 0) in vec3 position;
layout (location = 1) in vec3 normal;
layout (location = 2) in vec2 uv;
layout (location = 3) in float face;

struct Instance
{
    mat4 model;
    vec4 colorId;
    vec4 extra;
};

layout (std430, binding = 0) buffer CubeBuf
{
    Instance cubes[];
};

uniform mat4 matrix_view;
uniform mat4 matrix_project;
uniform int uGround;
uniform mat4 uModel;

out vec3 vWorld;
out vec3 vNormal;
out vec2 vUv;
flat out int vFace;
flat out int vNumber;
flat out int vTex;
flat out int vId;
out vec3 vColor;

void main()
{
    mat4 model;
    int id;
    if(uGround == 1)
    {
        model = uModel;
        id = -2;
        vColor = vec3(0.22, 0.23, 0.26);
        vNumber = 0;
        vTex = 0;
    }
    else
    {
        id = gl_InstanceID;
        model = cubes[id].model;
        vColor = cubes[id].colorId.rgb;
        vNumber = int(cubes[id].colorId.w + 0.5);
        vTex = int(cubes[id].extra.x + 0.5);
    }
    vec4 world = model * vec4(position, 1.0);
    vWorld = world.xyz;
    vNormal = mat3(model) * normal;
    vUv = uv;
    vFace = int(face + 0.5);
    vId = id;
    gl_Position = matrix_project * matrix_view * world;
}
)glsl";

const char* kCubeFs = R"glsl(
#version 430
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUv;
flat in int vFace;
flat in int vNumber;
flat in int vTex;
flat in int vId;
in vec3 vColor;

uniform sampler2D shadowMap;
uniform sampler2DArray patterns;
uniform int patternCount;
uniform mat4 matrix_light;
uniform vec3 lightDir;
uniform vec3 cameraPos;
uniform int picked;
uniform vec3 pickCenter;
uniform float pickRadius;
uniform int reflectPass;
uniform vec3 centerPos;
uniform float centerRadius;
uniform vec3 centerColor;

out vec4 fragColor;

const vec2 kPoisson[16] = vec2[](
    vec2(-0.94201624, -0.39906216),
    vec2(0.94558609, -0.76890725),
    vec2(-0.09418410, -0.92938870),
    vec2(0.34495938, 0.29387760),
    vec2(-0.91588581, 0.45771432),
    vec2(-0.81544232, -0.87912464),
    vec2(-0.38277543, 0.27676845),
    vec2(0.97484398, 0.75648379),
    vec2(0.44323325, -0.97511554),
    vec2(0.53742981, -0.47373420),
    vec2(-0.26496911, -0.41893023),
    vec2(0.79197514, 0.19090188),
    vec2(-0.24188840, 0.99706507),
    vec2(-0.81409955, 0.91437590),
    vec2(0.19984126, 0.78641367),
    vec2(0.14383161, -0.14100790)
);

int DigitColumn(int digit, int col)
{
    int c0 = 0;
    int c1 = 0;
    int c2 = 0;
    int c3 = 0;
    int c4 = 0;
    if(digit == 1)      { c1 = 66; c2 = 127; c3 = 64; }
    else if(digit == 2) { c0 = 121; c1 = 73; c2 = 73; c3 = 73; c4 = 79; }
    else if(digit == 3) { c0 = 65; c1 = 73; c2 = 73; c3 = 73; c4 = 54; }
    else if(digit == 4) { c0 = 15; c1 = 8; c2 = 8; c3 = 8; c4 = 127; }
    else if(digit == 5) { c0 = 79; c1 = 73; c2 = 73; c3 = 73; c4 = 121; }
    else if(digit == 6) { c0 = 127; c1 = 73; c2 = 73; c3 = 73; c4 = 121; }
    else if(digit == 7) { c0 = 1; c1 = 1; c2 = 1; c3 = 1; c4 = 127; }
    else if(digit == 8) { c0 = 127; c1 = 73; c2 = 73; c3 = 73; c4 = 127; }
    else if(digit == 9) { c0 = 79; c1 = 73; c2 = 73; c3 = 73; c4 = 127; }
    else                { c0 = 127; c1 = 65; c2 = 65; c3 = 65; c4 = 127; }
    if(col == 1) return c1;
    if(col == 2) return c2;
    if(col == 3) return c3;
    if(col == 4) return c4;
    return c0;
}

int DigitAt(int number, int place)
{
    int n = max(number, 0);
    int d0 = (n / 1000) % 10;
    int d1 = (n / 100) % 10;
    int d2 = (n / 10) % 10;
    int d3 = n % 10;
    if(place == 0) return d0;
    if(place == 1) return d1;
    if(place == 2) return d2;
    return d3;
}

float DigitMask(int digit, vec2 g)
{
    vec2 p = vec2(g.x * 5.0, (1.0 - g.y) * 7.0);
    float mask = 0.0;
    for(int col = 0; col < 5; ++col)
    {
        int bits = DigitColumn(digit, col);
        for(int row = 0; row < 7; ++row)
        {
            if(((bits >> row) & 1) == 0)
            {
                continue;
            }
            vec2 c = vec2(float(col) + 0.5, float(row) + 0.5);
            float d = length(p - c);
            float w = fwidth(d) + 0.08;
            mask = max(mask, 1.0 - smoothstep(0.55 - w, 0.55 + w, d));
        }
    }
    return mask;
}

vec3 IdAlbedo(vec2 uv, int number, vec3 color)
{
    vec3 bg = color * 0.05 + vec3(0.02);
    int n = max(number, 0);
    int start = 3;
    if(n >= 10) start = 2;
    if(n >= 100) start = 1;
    if(n >= 1000) start = 0;
    int count = 4 - start;
    float cell = 0.9 / float(count);
    float x0 = 0.5 - cell * float(count) * 0.5;
    if(uv.x < x0 || uv.x > x0 + cell * float(count) || uv.y < 0.06 || uv.y > 0.94)
    {
        return bg;
    }
    int di = int((uv.x - x0) / cell);
    if(di < 0) di = 0;
    if(di >= count) di = count - 1;
    vec2 g = vec2(fract((uv.x - x0) / cell), (uv.y - 0.06) / 0.88);
    float mask = DigitMask(DigitAt(n, start + di), g);
    return mix(bg, vec3(1.0), mask);
}

float SoftShadow(vec3 worldPos, vec3 N)
{
    vec3 recv = worldPos + N * 0.02;
    vec4 clip = matrix_light * vec4(recv, 1.0);
    vec3 uv = clip.xyz / clip.w * 0.5 + 0.5;
    if(uv.x <= 0.0 || uv.x >= 1.0 || uv.y <= 0.0 || uv.y >= 1.0)
    {
        return 1.0;
    }
    float bias = 0.0012;
    float search = 0.012;
    float blocker = 0.0;
    int blockers = 0;
    for(int i = 0; i < 16; ++i)
    {
        float z = texture(shadowMap, uv.xy + kPoisson[i] * search).r;
        if(z < uv.z - bias)
        {
            blocker += z;
            blockers += 1;
        }
    }
    if(blockers == 0)
    {
        return 1.0;
    }
    blocker /= float(blockers);
    float penumbra = clamp((uv.z - blocker) * 1.6, 0.001, 0.02);
    float vis = 0.0;
    for(int i = 0; i < 16; ++i)
    {
        float z = texture(shadowMap, uv.xy + kPoisson[i] * penumbra).r;
        vis += (z < uv.z - bias) ? 0.0 : 1.0;
    }
    return vis / 16.0;
}

int TextureLayer(int face, int baseTex)
{
    int off = 0;
    if(face == 3) off = 1;
    else if(face == 4) off = 2;
    else if(face == 5) off = 3;
    int count = max(patternCount, 1);
    return (baseTex + off) - (baseTex + off) / count * count;
}

void main()
{
    vec3 albedo = vColor;
    bool textured = vFace == 1 || vFace == 3 || vFace == 4 || vFace == 5;
    if(textured)
    {
        int layer = TextureLayer(vFace, vTex);
        albedo = texture(patterns, vec3(vUv, float(layer))).rgb;
    }
    else if(vFace == 2)
    {
        albedo = IdAlbedo(vUv, vNumber, vColor);
    }
    else if(vFace == 6)
    {
        albedo = vec3(0.16, 0.17, 0.2);
    }

    vec3 N = normalize(vNormal);
    vec3 L = normalize(-lightDir);
    float ndotl = max(dot(N, L), 0.0);
    float shadow = reflectPass == 1 ? 1.0 : SoftShadow(vWorld, N);
    float shade = 0.08 + ndotl * shadow;
    if(textured)
    {
        shade = 0.42 + 0.58 * ndotl * shadow;
    }
    else if(vFace == 2)
    {
        shade = max(0.88, 0.45 + 0.55 * ndotl);
    }
    vec3 color = albedo * shade;
    if(reflectPass == 0)
    {
        vec3 V = normalize(cameraPos - vWorld);
        vec3 H = normalize(L + V);
        color += vec3(1.0) * pow(max(dot(N, H), 0.0), 32.0) * shadow * 0.15;
    }
    vec3 toCenter = centerPos - vWorld;
    float centerDist = length(toCenter);
    float centerT = clamp(1.0 - centerDist / max(centerRadius, 0.001), 0.0, 1.0);
    float centerAtten = centerT * centerT;
    vec3 centerL = toCenter / max(centerDist, 0.0001);
    float centerNd = max(dot(N, centerL), 0.0);
    color += albedo * centerColor * centerNd * centerAtten * 6.5;
    color += centerColor * centerAtten * 0.55;
    if(picked >= 0 && pickRadius > 0.0)
    {
        vec3 toLight = pickCenter - vWorld;
        float dist = length(toLight);
        float t = clamp(1.0 - dist / pickRadius, 0.0, 1.0);
        float atten = t * t;
        vec3 Lp = toLight / max(dist, 0.0001);
        color += albedo * max(dot(N, Lp), 0.0) * atten * 1.1;
        color += vec3(1.0, 0.86, 0.45) * atten * 0.06;
    }
    if(vId == picked && reflectPass == 0)
    {
        vec3 Vpick = normalize(cameraPos - vWorld);
        float rim = pow(1.0 - max(dot(N, Vpick), 0.0), 1.6);
        color = mix(color, vec3(1.0, 0.96, 0.82), 0.62);
        color += vec3(0.9, 0.78, 0.35);
        color += vec3(1.0, 0.92, 0.55) * rim;
    }
    fragColor = vec4(color, 1.0);
}
)glsl";

const char* kSphereVs = R"glsl(
#version 430
layout (location = 0) in vec3 position;
layout (location = 1) in vec3 normal;

uniform mat4 matrix_model;
uniform mat4 matrix_view;
uniform mat4 matrix_project;

out vec3 vWorld;
out vec3 vNormal;

void main()
{
    vec4 world = matrix_model * vec4(position, 1.0);
    vWorld = world.xyz;
    vNormal = mat3(matrix_model) * normal;
    gl_Position = matrix_project * matrix_view * world;
}
)glsl";

const char* kSphereFs = R"glsl(
#version 430
in vec3 vWorld;
in vec3 vNormal;

uniform vec3 cameraPos;
uniform samplerCube envMap;
uniform int picked;
uniform vec3 pickCenter;
uniform float pickRadius;

out vec4 fragColor;

void main()
{
    vec3 N = normalize(vNormal);
    vec3 V = normalize(cameraPos - vWorld);
    vec3 R = reflect(-V, N);
    vec3 Tr = refract(-V, N, 1.0 / 1.48);
    vec3 Tg = refract(-V, N, 1.0 / 1.52);
    vec3 Tb = refract(-V, N, 1.0 / 1.56);
    vec3 refl = texture(envMap, R).rgb;
    vec3 refr = vec3(texture(envMap, Tr).r, texture(envMap, Tg).g, texture(envMap, Tb).b);
    if(dot(Tr, Tr) < 0.01)
    {
        refr = refl;
    }
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 2.4);
    fresnel = mix(0.18, 1.0, fresnel);
    vec3 color = mix(refr, refl, fresnel) * vec3(0.90, 0.95, 1.0);
    color += vec3(0.55, 0.75, 1.0) * pow(1.0 - max(dot(N, V), 0.0), 2.0) * 0.35;
    color += vec3(0.25, 0.40, 0.70);
    if(picked >= 0 && pickRadius > 0.0)
    {
        float dist = length(pickCenter - vWorld);
        float t = clamp(1.0 - dist / pickRadius, 0.0, 1.0);
        color += vec3(1.0, 0.82, 0.35) * t * t * 0.2;
    }
    fragColor = vec4(color, 1.0);
}
)glsl";

const char* kMarkerFs = R"glsl(
#version 430
out vec4 fragColor;
void main()
{
    fragColor = vec4(1.0, 0.85, 0.2, 1.0);
}
)glsl";

GLuint g_cubeVao = 0;
GLuint g_cubeVbo = 0;
GLuint g_cubeEbo = 0;
GLuint g_groundVao = 0;
GLuint g_groundVbo = 0;
GLuint g_groundEbo = 0;
GLsizei g_groundIndexCount = 0;
GLuint g_sphereVao = 0;
GLuint g_sphereVbo = 0;
GLuint g_sphereEbo = 0;
GLsizei g_cubeIndexCount = 0;
GLsizei g_sphereIndexCount = 0;
GLuint g_ssbo = 0;
GLuint g_shadowProgram = 0;
GLuint g_cubeProgram = 0;
GLuint g_sphereProgram = 0;
GLuint g_markerProgram = 0;
GLuint g_shadowFbo = 0;
GLuint g_shadowTex = 0;
GLuint g_cubeFbo = 0;
GLuint g_cubeDepth = 0;
GLuint g_env = 0;
GLuint g_patterns = 0;
int g_patternCount = 1;

void MakeMesh(GLuint& vao, GLuint& vbo, GLuint& ebo, const std::vector<Vert>& verts, const std::vector<unsigned int>& indices, bool withUv)
{
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vert), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)offsetof(Vert, pos));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)offsetof(Vert, normal));
    glEnableVertexAttribArray(1);
    if(withUv)
    {
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)offsetof(Vert, uv));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)offsetof(Vert, face));
        glEnableVertexAttribArray(3);
    }
    glBindVertexArray(0);
}

void BuildCubeMesh()
{
    std::vector<Vert> verts;
    std::vector<unsigned int> indices;
    // +Z 纯色，+Y 编号，其余四面贴 bin/res 里的纹理
    AddFace(verts, indices, glm::vec3(0.f, 0.f, 1.f), glm::vec3(1.f, 0.f, 0.f), glm::vec3(0.f, 1.f, 0.f), 0.f);
    AddFace(verts, indices, glm::vec3(0.f, 0.f, -1.f), glm::vec3(-1.f, 0.f, 0.f), glm::vec3(0.f, 1.f, 0.f), 1.f);
    AddFace(verts, indices, glm::vec3(0.f, 1.f, 0.f), glm::vec3(1.f, 0.f, 0.f), glm::vec3(0.f, 0.f, -1.f), 2.f);
    AddFace(verts, indices, glm::vec3(0.f, -1.f, 0.f), glm::vec3(1.f, 0.f, 0.f), glm::vec3(0.f, 0.f, 1.f), 3.f);
    AddFace(verts, indices, glm::vec3(1.f, 0.f, 0.f), glm::vec3(0.f, 0.f, -1.f), glm::vec3(0.f, 1.f, 0.f), 4.f);
    AddFace(verts, indices, glm::vec3(-1.f, 0.f, 0.f), glm::vec3(0.f, 0.f, 1.f), glm::vec3(0.f, 1.f, 0.f), 5.f);
    g_cubeIndexCount = (GLsizei)indices.size();
    MakeMesh(g_cubeVao, g_cubeVbo, g_cubeEbo, verts, indices, true);

    std::vector<Vert> ground;
    std::vector<unsigned int> groundIndex;
    AddFace(ground, groundIndex, glm::vec3(0.f, 1.f, 0.f), glm::vec3(1.f, 0.f, 0.f), glm::vec3(0.f, 0.f, -1.f), 6.f);
    g_groundIndexCount = (GLsizei)groundIndex.size();
    MakeMesh(g_groundVao, g_groundVbo, g_groundEbo, ground, groundIndex, true);
}

void BuildSphereMesh()
{
    std::vector<Vert> verts;
    std::vector<unsigned int> indices;
    const int stacks = 32;
    const int slices = 48;
    for(int y = 0; y <= stacks; ++y)
    {
        float v = (float)y / (float)stacks;
        float phi = v * 3.14159265f;
        for(int x = 0; x <= slices; ++x)
        {
            float u = (float)x / (float)slices;
            float theta = u * 6.2831853f;
            glm::vec3 n(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));
            verts.push_back({n, n, glm::vec2(u, v), 0.f});
        }
    }
    for(int y = 0; y < stacks; ++y)
    {
        for(int x = 0; x < slices; ++x)
        {
            unsigned int i0 = y * (slices + 1) + x;
            unsigned int i1 = i0 + slices + 1;
            indices.push_back(i0);
            indices.push_back(i1);
            indices.push_back(i0 + 1);
            indices.push_back(i0 + 1);
            indices.push_back(i1);
            indices.push_back(i1 + 1);
        }
    }
    g_sphereIndexCount = (GLsizei)indices.size();
    MakeMesh(g_sphereVao, g_sphereVbo, g_sphereEbo, verts, indices, false);
}

void UploadLayer(int layer, const std::vector<unsigned char>& rgb, int size)
{
    glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, layer, size, size, 1, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
}
}

bool Renderer::Init()
{
    static_assert(sizeof(CubeInstance) == sizeof(glm::mat4) + sizeof(glm::vec4) * 2, "instance layout");

    g_shadowProgram = MakeProgram(kShadowVs, kShadowFs);
    g_cubeProgram = MakeProgram(kCubeVs, kCubeFs);
    g_sphereProgram = MakeProgram(kSphereVs, kSphereFs);
    g_markerProgram = MakeProgram(kSphereVs, kMarkerFs);
    if(g_shadowProgram == 0 || g_cubeProgram == 0 || g_sphereProgram == 0 || g_markerProgram == 0)
    {
        return false;
    }

    BuildCubeMesh();
    BuildSphereMesh();

    glGenBuffers(1, &g_ssbo);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, g_ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(CubeInstance), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, g_ssbo);

    glGenTextures(1, &g_shadowTex);
    glBindTexture(GL_TEXTURE_2D, g_shadowTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F, kShadowSize, kShadowSize, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float border[4] = {1.f, 1.f, 1.f, 1.f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);

    glGenFramebuffers(1, &g_shadowFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, g_shadowFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, g_shadowTex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cout << "shadow fbo error !!!!!!!!" << std::endl;
        return false;
    }

    const int size = 512;
    std::vector<std::string> images;
    std::error_code ec;
    for(const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(RES_DIR, ec))
    {
        if(!entry.is_regular_file())
        {
            continue;
        }
        std::string ext = entry.path().extension().string();
        for(char& ch : ext)
        {
            if(ch >= 'A' && ch <= 'Z')
            {
                ch = (char)(ch - 'A' + 'a');
            }
        }
        if(ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp")
        {
            images.push_back(entry.path().string());
        }
    }
    std::sort(images.begin(), images.end());
    g_patternCount = (int)images.size();
    if(g_patternCount < 1)
    {
        g_patternCount = 1;
    }
    glGenTextures(1, &g_patterns);
    glBindTexture(GL_TEXTURE_2D_ARRAY, g_patterns);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGB8, size, size, g_patternCount, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    int loaded = 0;
    for(const std::string& path : images)
    {
        std::vector<unsigned char> img;
        std::vector<unsigned char> scaled;
        int w = 0;
        int h = 0;
        if(!LoadRgb(path.c_str(), img, w, h))
        {
            continue;
        }
        ResizeRgb(img, w, h, scaled, size);
        UploadLayer(loaded, scaled, size);
        ++loaded;
    }
    if(loaded == 0)
    {
        std::vector<unsigned char> rgb;
        FillPattern(rgb, size, 0);
        UploadLayer(0, rgb, size);
        g_patternCount = 1;
    }
    else
    {
        g_patternCount = loaded;
    }
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);

    glGenTextures(1, &g_env);
    glBindTexture(GL_TEXTURE_CUBE_MAP, g_env);
    for(int i = 0; i < 6; ++i)
    {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB8, kCubeSize, kCubeSize, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glGenRenderbuffers(1, &g_cubeDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, g_cubeDepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, kCubeSize, kCubeSize);

    glGenFramebuffers(1, &g_cubeFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, g_cubeFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X, g_env, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g_cubeDepth);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cout << "cube fbo error !!!!!!!!" << std::endl;
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    return true;
}

void Renderer::Upload(const Scene& scene)
{
    const std::vector<CubeInstance>& data = scene.Instances();
    if(data.empty())
    {
        return;
    }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, g_ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER, data.size() * sizeof(CubeInstance), data.data(), GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, g_ssbo);
}

glm::vec3 Renderer::LightDir() const
{
    return glm::normalize(glm::vec3(-0.35f, -1.f, -0.28f));
}

glm::mat4 Renderer::LightMatrix(float extent) const
{
    glm::vec3 dir = LightDir();
    float dist = extent * 1.6f + 10.f;
    glm::vec3 eye = -dir * dist;
    glm::mat4 view = glm::lookAt(eye, glm::vec3(0.f), glm::vec3(0.f, 1.f, 0.f));
    float half = extent * 1.15f;
    glm::mat4 project = glm::ortho(-half, half, -half, half, 1.f, dist * 2.2f);
    return project * view;
}

void Renderer::DrawShadow(int count, float extent)
{
    if(count <= 0)
    {
        return;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, g_shadowFbo);
    glViewport(0, 0, kShadowSize, kShadowSize);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);
    glUseProgram(g_shadowProgram);
    glUniformMatrix4fv(glGetUniformLocation(g_shadowProgram, "matrix_light"), 1, GL_FALSE, glm::value_ptr(LightMatrix(extent)));
    glBindVertexArray(g_cubeVao);
    glDrawElementsInstanced(GL_TRIANGLES, g_cubeIndexCount, GL_UNSIGNED_INT, 0, count);
    glCullFace(GL_BACK);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::DrawCubes(int count, const glm::mat4& view, const glm::mat4& project, const glm::vec3& camera,
                         int picked, const glm::vec3& pickCenter, float radius, bool reflectPass, float extent)
{
    if(count <= 0)
    {
        return;
    }
    glUseProgram(g_cubeProgram);
    glUniform1i(glGetUniformLocation(g_cubeProgram, "uGround"), 0);
    glUniformMatrix4fv(glGetUniformLocation(g_cubeProgram, "matrix_view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(g_cubeProgram, "matrix_project"), 1, GL_FALSE, glm::value_ptr(project));
    glm::vec3 centerColor(0.45f, 0.68f, 1.f);
    float centerRadius = std::max(extent * 1.15f, 28.f);
    glUniformMatrix4fv(glGetUniformLocation(g_cubeProgram, "matrix_light"), 1, GL_FALSE, glm::value_ptr(LightMatrix(extent)));
    glUniform3fv(glGetUniformLocation(g_cubeProgram, "lightDir"), 1, glm::value_ptr(LightDir()));
    glUniform3fv(glGetUniformLocation(g_cubeProgram, "cameraPos"), 1, glm::value_ptr(camera));
    glUniform1i(glGetUniformLocation(g_cubeProgram, "picked"), picked);
    glUniform3fv(glGetUniformLocation(g_cubeProgram, "pickCenter"), 1, glm::value_ptr(pickCenter));
    glUniform1f(glGetUniformLocation(g_cubeProgram, "pickRadius"), radius);
    glUniform1i(glGetUniformLocation(g_cubeProgram, "reflectPass"), reflectPass ? 1 : 0);
    glUniform3fv(glGetUniformLocation(g_cubeProgram, "centerPos"), 1, glm::value_ptr(glm::vec3(0.f)));
    glUniform1f(glGetUniformLocation(g_cubeProgram, "centerRadius"), centerRadius);
    glUniform3fv(glGetUniformLocation(g_cubeProgram, "centerColor"), 1, glm::value_ptr(centerColor));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_shadowTex);
    glUniform1i(glGetUniformLocation(g_cubeProgram, "shadowMap"), 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D_ARRAY, g_patterns);
    glUniform1i(glGetUniformLocation(g_cubeProgram, "patterns"), 1);
    glUniform1i(glGetUniformLocation(g_cubeProgram, "patternCount"), g_patternCount);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glBindVertexArray(g_cubeVao);
    glDrawElementsInstanced(GL_TRIANGLES, g_cubeIndexCount, GL_UNSIGNED_INT, 0, count);
    glActiveTexture(GL_TEXTURE0);
}

void Renderer::DrawGround(const glm::mat4& view, const glm::mat4& project, const glm::vec3& camera,
                          float extent, int picked, const glm::vec3& pickCenter, float radius)
{
    float groundY = -(extent + 4.f);
    glm::mat4 model = glm::translate(glm::mat4(1.f), glm::vec3(0.f, groundY, 0.f));
    model = glm::scale(model, glm::vec3(extent * 3.f, 1.f, extent * 3.f));
    glm::vec3 centerColor(0.45f, 0.68f, 1.f);
    float centerRadius = std::max(extent * 1.15f, 28.f);
    glUseProgram(g_cubeProgram);
    glUniform1i(glGetUniformLocation(g_cubeProgram, "uGround"), 1);
    glUniformMatrix4fv(glGetUniformLocation(g_cubeProgram, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(g_cubeProgram, "matrix_view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(g_cubeProgram, "matrix_project"), 1, GL_FALSE, glm::value_ptr(project));
    glUniformMatrix4fv(glGetUniformLocation(g_cubeProgram, "matrix_light"), 1, GL_FALSE, glm::value_ptr(LightMatrix(extent)));
    glUniform3fv(glGetUniformLocation(g_cubeProgram, "lightDir"), 1, glm::value_ptr(LightDir()));
    glUniform3fv(glGetUniformLocation(g_cubeProgram, "cameraPos"), 1, glm::value_ptr(camera));
    glUniform1i(glGetUniformLocation(g_cubeProgram, "picked"), picked);
    glUniform3fv(glGetUniformLocation(g_cubeProgram, "pickCenter"), 1, glm::value_ptr(pickCenter));
    glUniform1f(glGetUniformLocation(g_cubeProgram, "pickRadius"), radius);
    glUniform1i(glGetUniformLocation(g_cubeProgram, "reflectPass"), 0);
    glUniform3fv(glGetUniformLocation(g_cubeProgram, "centerPos"), 1, glm::value_ptr(glm::vec3(0.f)));
    glUniform1f(glGetUniformLocation(g_cubeProgram, "centerRadius"), centerRadius);
    glUniform3fv(glGetUniformLocation(g_cubeProgram, "centerColor"), 1, glm::value_ptr(centerColor));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_shadowTex);
    glUniform1i(glGetUniformLocation(g_cubeProgram, "shadowMap"), 0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glBindVertexArray(g_groundVao);
    glDrawElements(GL_TRIANGLES, g_groundIndexCount, GL_UNSIGNED_INT, 0);
}

void Renderer::DrawSphere(const glm::mat4& view, const glm::mat4& project, const glm::vec3& camera,
                          int picked, const glm::vec3& pickCenter, float radius)
{
    glm::mat4 model = glm::scale(glm::mat4(1.f), glm::vec3(kSphereRadius));
    glUseProgram(g_sphereProgram);
    glUniformMatrix4fv(glGetUniformLocation(g_sphereProgram, "matrix_model"), 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(g_sphereProgram, "matrix_view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(g_sphereProgram, "matrix_project"), 1, GL_FALSE, glm::value_ptr(project));
    glUniform3fv(glGetUniformLocation(g_sphereProgram, "cameraPos"), 1, glm::value_ptr(camera));
    glUniform1i(glGetUniformLocation(g_sphereProgram, "picked"), picked);
    glUniform3fv(glGetUniformLocation(g_sphereProgram, "pickCenter"), 1, glm::value_ptr(pickCenter));
    glUniform1f(glGetUniformLocation(g_sphereProgram, "pickRadius"), radius);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_CUBE_MAP, g_env);
    glUniform1i(glGetUniformLocation(g_sphereProgram, "envMap"), 2);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(g_sphereVao);
    glDrawElements(GL_TRIANGLES, g_sphereIndexCount, GL_UNSIGNED_INT, 0);
    glEnable(GL_CULL_FACE);
    glActiveTexture(GL_TEXTURE0);
}

void Renderer::DrawMarker(const glm::mat4& view, const glm::mat4& project, const glm::vec3& worldPos)
{
    glm::mat4 model = glm::translate(glm::mat4(1.f), worldPos);
    model = glm::scale(model, glm::vec3(0.14f));
    glUseProgram(g_markerProgram);
    glUniformMatrix4fv(glGetUniformLocation(g_markerProgram, "matrix_model"), 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(g_markerProgram, "matrix_view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(g_markerProgram, "matrix_project"), 1, GL_FALSE, glm::value_ptr(project));
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(g_sphereVao);
    glDrawElements(GL_TRIANGLES, g_sphereIndexCount, GL_UNSIGNED_INT, 0);
    glEnable(GL_CULL_FACE);
}

void Renderer::BeginCubeFace(int face)
{
    glBindFramebuffer(GL_FRAMEBUFFER, g_cubeFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, g_env, 0);
    glViewport(0, 0, kCubeSize, kCubeSize);
    glClearColor(0.05f, 0.06f, 0.09f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::EndPass()
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
