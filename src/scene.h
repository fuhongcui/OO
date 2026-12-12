#pragma once

#include <vector>
#include <glm/glm.hpp>

// 一个立方体的基准数据。动画每帧在这些值上叠加位移、旋转和缩放
struct CubeBase
{
    glm::vec3 basePos;
    glm::vec3 axis;
    glm::vec3 color;
    float phase;
    float spin;
    float orbit;
    int tex;
};

// 拾取结果。hitPoint 是立方体局部空间里的点，法线也是局部空间
struct Pick
{
    int index = -1;
    glm::vec3 hitPoint = glm::vec3(0.f);
    glm::vec3 normal = glm::vec3(0.f, 1.f, 0.f);
};

// 每帧上传给 GPU 的实例。模型矩阵同时给绘制和拾取用，两边不会各算各的
struct CubeInstance
{
    glm::mat4 model;
    glm::vec4 colorId; // xyz 颜色, w 是编号 + 1
    glm::vec4 extra;   // x 纹理编号
};

class Scene
{
public:
    void SetCount(int count);
    void Update(float time);
    // 射线从 origin 出发，direction 不要求单位长度。命中返回 true
    bool PickRay(const glm::vec3& origin, const glm::vec3& direction);

    int Count() const { return (int)m_base.size(); }
    float Extent() const;
    const std::vector<CubeInstance>& Instances() const { return m_instance; }
    const Pick& GetPick() const { return m_pick; }
    glm::vec3 PickedWorldPos() const;

private:
    std::vector<CubeBase> m_base;
    std::vector<CubeInstance> m_instance;
    Pick m_pick;
};
