#include "scene.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace
{
constexpr int kMaxCube = 5000;
constexpr float kSphereRadius = 36.f;

glm::vec3 ColorOf(int index)
{
    float h = std::fmod(index * 0.6180339887f, 1.f);
    float s = 0.55f + 0.25f * std::fmod(index * 0.37f, 1.f);
    float v = 0.75f + 0.2f * std::fmod(index * 0.17f, 1.f);
    float c = v * s;
    float x = c * (1.f - std::fabs(std::fmod(h * 6.f, 2.f) - 1.f));
    float m = v - c;
    glm::vec3 rgb(0.f);
    int sector = (int)(h * 6.f);
    if(sector == 0) rgb = glm::vec3(c, x, 0.f);
    else if(sector == 1) rgb = glm::vec3(x, c, 0.f);
    else if(sector == 2) rgb = glm::vec3(0.f, c, x);
    else if(sector == 3) rgb = glm::vec3(0.f, x, c);
    else if(sector == 4) rgb = glm::vec3(x, 0.f, c);
    else rgb = glm::vec3(c, 0.f, x);
    return rgb + glm::vec3(m);
}

// 立方体排在水晶球外面的几层球壳上，动画时绕球心转
void BuildOrbits(int count, std::vector<glm::vec3>& out)
{
    out.clear();
    int shells = 1 + count / 250;
    if(shells > 8)
    {
        shells = 8;
    }
    for(int i = 0; i < count; ++i)
    {
        int shell = i % shells;
        int index = i / shells;
        int onShell = (count - shell + shells - 1) / shells;
        if(onShell < 1)
        {
            onShell = 1;
        }
        float y = 1.f - (index + 0.5f) * 2.f / (float)onShell;
        float ring = std::sqrt(std::max(0.f, 1.f - y * y));
        float theta = index * 2.399963f + shell * 0.7f;
        float radius = kSphereRadius + 8.f + shell * 7.f;
        out.push_back(glm::vec3(std::cos(theta) * ring, y, std::sin(theta) * ring) * radius);
    }
}
}

void Scene::SetCount(int count)
{
    if(count < 1)
    {
        count = 1;
    }
    if(count > kMaxCube)
    {
        count = kMaxCube;
    }
    if(count == (int)m_base.size())
    {
        return;
    }
    std::vector<glm::vec3> pos;
    BuildOrbits(count, pos);
    m_base.resize(count);
    for(int i = 0; i < count; ++i)
    {
        CubeBase& c = m_base[i];
        c.basePos = pos[i];
        float ax = std::sin(i * 12.9898f) * 0.5f + 0.5f;
        float ay = std::sin(i * 78.233f) * 0.5f + 0.5f;
        float az = std::sin(i * 37.719f) * 0.5f + 0.5f;
        c.axis = glm::normalize(glm::vec3(ax * 2.f - 1.f, ay * 2.f - 1.f, az * 2.f - 1.f + 0.15f));
        c.color = ColorOf(i);
        c.phase = std::fmod(i * 0.37f, 6.2831853f);
        c.spin = 0.35f + std::fmod(i * 0.17f, 1.1f);
        c.orbit = 0.16f + std::fmod(i * 0.013f, 0.1f);
        c.tex = i % 6;
    }
    m_instance.resize(count);
    if(m_pick.index >= count)
    {
        m_pick.index = -1;
    }
}

void Scene::Update(float time)
{
    int count = (int)m_base.size();
    m_instance.resize(count);
    for(int i = 0; i < count; ++i)
    {
        const CubeBase& c = m_base[i];
        float ang = time * c.orbit;
        float cs = std::cos(ang);
        float sn = std::sin(ang);
        glm::vec3 p = c.basePos;
        glm::vec3 pos(p.x * cs - p.z * sn,
                      p.y + std::sin(time * 0.55f + c.phase) * 1.4f,
                      p.x * sn + p.z * cs);
        float scale = 2.4f + 0.45f * std::sin(time * 1.6f + c.phase);
        glm::mat4 model(1.f);
        model = glm::translate(model, pos);
        model = glm::rotate(model, time * c.spin, c.axis);
        model = glm::scale(model, glm::vec3(scale));
        m_instance[i].model = model;
        m_instance[i].colorId = glm::vec4(c.color, (float)(i + 1));
        m_instance[i].extra = glm::vec4((float)c.tex, 0.f, 0.f, 0.f);
    }
}

float Scene::Extent() const
{
    float extent = kSphereRadius + 12.f;
    for(const CubeBase& c : m_base)
    {
        extent = std::max(extent, std::fabs(c.basePos.x));
        extent = std::max(extent, std::fabs(c.basePos.y));
        extent = std::max(extent, std::fabs(c.basePos.z));
    }
    return extent + 8.f;
}

glm::vec3 Scene::PickedWorldPos() const
{
    if(m_pick.index < 0 || m_pick.index >= (int)m_instance.size())
    {
        return glm::vec3(0.f);
    }
    glm::vec4 w = m_instance[m_pick.index].model * glm::vec4(m_pick.hitPoint, 1.f);
    return glm::vec3(w);
}

bool Scene::PickRay(const glm::vec3& origin, const glm::vec3& direction)
{
    float best = 1e30f;
    int bestIndex = -1;
    glm::vec3 bestLocal(0.f);
    glm::vec3 bestNormal(0.f, 1.f, 0.f);
    if(glm::dot(direction, direction) < 1e-8f)
    {
        return false;
    }
    glm::vec3 dir = glm::normalize(direction);
    for(int i = 0; i < (int)m_instance.size(); ++i)
    {
        glm::mat4 inv = glm::inverse(m_instance[i].model);
        glm::vec3 o = glm::vec3(inv * glm::vec4(origin, 1.f));
        glm::vec3 d = glm::vec3(inv * glm::vec4(dir, 0.f));
        // 单位立方体是 [-0.5, 0.5]
        glm::vec3 invD(1.f / (std::fabs(d.x) < 1e-8f ? (d.x < 0.f ? -1e-8f : 1e-8f) : d.x),
                       1.f / (std::fabs(d.y) < 1e-8f ? (d.y < 0.f ? -1e-8f : 1e-8f) : d.y),
                       1.f / (std::fabs(d.z) < 1e-8f ? (d.z < 0.f ? -1e-8f : 1e-8f) : d.z));
        glm::vec3 t0 = (glm::vec3(-0.5f) - o) * invD;
        glm::vec3 t1 = (glm::vec3(0.5f) - o) * invD;
        glm::vec3 tmin = glm::min(t0, t1);
        glm::vec3 tmax = glm::max(t0, t1);
        float enter = std::max(tmin.x, std::max(tmin.y, tmin.z));
        float exit = std::min(tmax.x, std::min(tmax.y, tmax.z));
        if(exit < enter || enter < 0.f)
        {
            continue;
        }
        float t = enter;
        glm::vec3 localHit = o + d * t;
        glm::vec3 worldHit = glm::vec3(m_instance[i].model * glm::vec4(localHit, 1.f));
        float dist = glm::dot(worldHit - origin, dir);
        if(dist > 0.f && dist < best)
        {
            best = dist;
            bestIndex = i;
            bestLocal = localHit;
            glm::vec3 a = glm::abs(bestLocal);
            if(a.x >= a.y && a.x >= a.z)
            {
                bestNormal = glm::vec3(bestLocal.x > 0.f ? 1.f : -1.f, 0.f, 0.f);
            }
            else if(a.y >= a.x && a.y >= a.z)
            {
                bestNormal = glm::vec3(0.f, bestLocal.y > 0.f ? 1.f : -1.f, 0.f);
            }
            else
            {
                bestNormal = glm::vec3(0.f, 0.f, bestLocal.z > 0.f ? 1.f : -1.f);
            }
        }
    }
    if(bestIndex < 0)
    {
        m_pick.index = -1;
        return false;
    }
    m_pick.index = bestIndex;
    m_pick.hitPoint = bestLocal;
    m_pick.normal = bestNormal;
    return true;
}
