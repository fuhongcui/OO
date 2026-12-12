#pragma once

#include "scene.h"

#include <glm/glm.hpp>

// 阴影、立方体、水晶球和拾取点
class Renderer
{
public:
    bool Init();
    void Upload(const Scene& scene);
    glm::mat4 LightMatrix(float extent) const;
    glm::vec3 LightDir() const;

    void DrawShadow(int count, float extent);
    // reflectPass 为真时走简化光照，给水晶球的立方体贴图用
    void DrawCubes(int count, const glm::mat4& view, const glm::mat4& project, const glm::vec3& camera,
                   int picked, const glm::vec3& pickCenter, float radius, bool reflectPass, float extent);
    void DrawGround(const glm::mat4& view, const glm::mat4& project, const glm::vec3& camera,
                    float extent, int picked, const glm::vec3& pickCenter, float radius);
    void DrawSphere(const glm::mat4& view, const glm::mat4& project, const glm::vec3& camera,
                    int picked, const glm::vec3& pickCenter, float radius);
    void DrawMarker(const glm::mat4& view, const glm::mat4& project, const glm::vec3& worldPos);

    void BeginCubeFace(int face);
    void EndPass();

    static constexpr int kShadowSize = 2048;
    static constexpr int kCubeSize = 256;
    static constexpr float kSphereRadius = 36.f;
};
