#include <cmath>
#include <cstdio>
#include <iostream>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "renderer.h"
#include "scene.h"

constexpr float window_width = 1920.f;
constexpr float window_heigth = 1080.f;

struct App
{
    GLFWwindow* window = nullptr;
    Scene scene;
    Renderer renderer;
    glm::vec3 eye = glm::vec3(52.f, 26.f, 70.f);
    float yaw = -2.5f;
    float pitch = -0.29f;
    float lightRadius = 24.f;
    bool looking = false;
    double lastMouseX = 0.0;
    double lastMouseY = 0.0;
};

bool InitWindow(App& app);
bool InitUi(App& app);
void DrawUi(App& app);
void UpdateCamera(App& app, glm::mat4& view, glm::mat4& project, glm::vec3& eye);
void PickIfClicked(App& app, const glm::mat4& view, const glm::mat4& project, const glm::vec3& eye);
glm::vec3 PickCenter(const Scene& scene);

int main(int argc, char* agrv[])
{
    (void)argc;
    (void)agrv;
    App app;
    if(!InitWindow(app))
    {
        return 0;
    }
    if(!app.renderer.Init())
    {
        glfwTerminate();
        return 0;
    }
    if(!InitUi(app))
    {
        glfwTerminate();
        return 0;
    }
    app.scene.SetCount(256);

    while(!glfwWindowShouldClose(app.window))
    {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        DrawUi(app);

        float time = (float)glfwGetTime();
        app.scene.Update(time);

        glm::mat4 view(1.f);
        glm::mat4 project(1.f);
        glm::vec3 eye(0.f);
        UpdateCamera(app, view, project, eye);
        PickIfClicked(app, view, project, eye);

        app.renderer.Upload(app.scene);
        float extent = app.scene.Extent();
        app.renderer.DrawShadow(app.scene.Count(), extent);
        glm::vec3 pickCenter = PickCenter(app.scene);

        int fbW = 0;
        int fbH = 0;
        glfwGetFramebufferSize(app.window, &fbW, &fbH);
        glViewport(0, 0, fbW, fbH);
        glClearColor(0.05f, 0.06f, 0.09f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        app.renderer.DrawCubes(app.scene.Count(), view, project, eye,
                               app.scene.GetPick().index, pickCenter, app.lightRadius, false, extent);
        app.renderer.DrawGround(view, project, eye, extent, app.scene.GetPick().index, pickCenter, app.lightRadius);
        if(app.scene.GetPick().index >= 0)
        {
            const CubeInstance& cube = app.scene.Instances()[app.scene.GetPick().index];
            glm::vec3 local = app.scene.GetPick().hitPoint;
            glm::vec3 n = app.scene.GetPick().normal;
            glm::mat3 normalMat = glm::transpose(glm::inverse(glm::mat3(cube.model)));
            glm::vec3 nWorld = glm::normalize(normalMat * n);
            glm::vec3 world = glm::vec3(cube.model * glm::vec4(local, 1.f)) + nWorld * 0.08f;
            app.renderer.DrawMarker(view, project, world);
        }

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(app.window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwTerminate();
    return 0;
}

bool InitWindow(App& app)
{
    if(!glfwInit())
    {
        return false;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    app.window = glfwCreateWindow((int)window_width, (int)window_heigth, "HAHA", nullptr, nullptr);
    if(app.window == nullptr)
    {
        glfwTerminate();
        return false;
    }
    glfwMakeContextCurrent(app.window);
    glfwSwapInterval(1);
    if(!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        glfwTerminate();
        return false;
    }
    glViewport(0, 0, (int)window_width, (int)window_heigth);
    glEnable(GL_DEPTH_TEST);
    return true;
}

bool InitUi(App& app)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    if(!ImGui_ImplGlfw_InitForOpenGL(app.window, true))
    {
        return false;
    }
    if(!ImGui_ImplOpenGL3_Init("#version 430"))
    {
        return false;
    }

    ImGuiIO& io = ImGui::GetIO();
    static ImVector<ImWchar> ranges;
    ImFontGlyphRangesBuilder builder;
    builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
    builder.AddText(u8"控制立方体数量点光照亮半径选中编号无移动右键转向");
    builder.BuildRanges(&ranges);

    const char* fonts[] = {
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
        "/usr/local/share/fonts/windows/msyh.ttc",
        "C:/Windows/Fonts/msyh.ttc",
        "C:/Windows/Fonts/simhei.ttf"
    };
    const int faces[] = {2, 2, 0, 0, 0};
    bool loaded = false;
    for(int i = 0; i < 5; ++i)
    {
        FILE* file = std::fopen(fonts[i], "rb");
        if(file == nullptr)
        {
            continue;
        }
        std::fclose(file);
        ImFontConfig cfg;
        cfg.FontNo = faces[i];
        if(io.Fonts->AddFontFromFileTTF(fonts[i], 18.f, &cfg, ranges.Data) != nullptr)
        {
            loaded = true;
            break;
        }
    }
    if(!loaded)
    {
        io.Fonts->AddFontDefault();
        std::cout << "chinese font miss, ui falls back to default" << std::endl;
    }
    return true;
}

void DrawUi(App& app)
{
    ImGui::SetNextWindowPos(ImVec2(12.f, 12.f), ImGuiCond_Once);
    ImGui::SetNextWindowSize(ImVec2(360.f, 180.f), ImGuiCond_Once);
    ImGui::Begin(u8"控制");
    ImGui::PushItemWidth(160.f);
    int count = app.scene.Count();
    if(ImGui::SliderInt(u8"立方体数量", &count, 1, 5000))
    {
        app.scene.SetCount(count);
    }
    ImGui::SliderFloat(u8"点光照亮半径", &app.lightRadius, 2.f, 80.f);
    if(app.scene.GetPick().index < 0)
    {
        ImGui::Text(u8"选中编号 无");
    }
    else
    {
        ImGui::Text(u8"选中编号 %d", app.scene.GetPick().index + 1);
    }
    ImGui::Text("FPS %.1f", ImGui::GetIO().Framerate);
    ImGui::Text(u8"WASD 移动, 右键转向");
    ImGui::PopItemWidth();
    ImGui::End();
}

void UpdateCamera(App& app, glm::mat4& view, glm::mat4& project, glm::vec3& eye)
{
    ImGuiIO& io = ImGui::GetIO();
    bool rightDown = glfwGetMouseButton(app.window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
    if(rightDown && (app.looking || !io.WantCaptureMouse))
    {
        if(!app.looking)
        {
            app.looking = true;
            glfwSetInputMode(app.window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
            glfwGetCursorPos(app.window, &app.lastMouseX, &app.lastMouseY);
        }
        else
        {
            double x = 0.0;
            double y = 0.0;
            glfwGetCursorPos(app.window, &x, &y);
            app.yaw -= (float)(x - app.lastMouseX) * 0.0025f;
            app.pitch -= (float)(y - app.lastMouseY) * 0.0025f;
            app.lastMouseX = x;
            app.lastMouseY = y;
        }
    }
    else if(app.looking)
    {
        app.looking = false;
        glfwSetInputMode(app.window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
    app.pitch = glm::clamp(app.pitch, -1.45f, 1.45f);
    glm::vec3 forward(std::cos(app.pitch) * std::sin(app.yaw),
                      std::sin(app.pitch),
                      std::cos(app.pitch) * std::cos(app.yaw));
    glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0.f, 1.f, 0.f)));
    if(!io.WantCaptureKeyboard)
    {
        float dt = io.DeltaTime;
        if(dt > 0.05f)
        {
            dt = 0.05f;
        }
        float speed = 28.f * dt;
        if(glfwGetKey(app.window, GLFW_KEY_W) == GLFW_PRESS)
        {
            app.eye += forward * speed;
        }
        if(glfwGetKey(app.window, GLFW_KEY_S) == GLFW_PRESS)
        {
            app.eye -= forward * speed;
        }
        if(glfwGetKey(app.window, GLFW_KEY_A) == GLFW_PRESS)
        {
            app.eye -= right * speed;
        }
        if(glfwGetKey(app.window, GLFW_KEY_D) == GLFW_PRESS)
        {
            app.eye += right * speed;
        }
        if(!io.WantCaptureMouse)
        {
            app.eye += forward * io.MouseWheel * 4.f;
        }
    }
    eye = app.eye;
    view = glm::lookAt(eye, eye + forward, glm::vec3(0.f, 1.f, 0.f));
    float aspect = window_width / window_heigth;
    project = glm::perspective(glm::radians(45.f), aspect, 0.1f, 800.f);
}

void PickIfClicked(App& app, const glm::mat4& view, const glm::mat4& project, const glm::vec3& eye)
{
    ImGuiIO& io = ImGui::GetIO();
    if(io.WantCaptureMouse)
    {
        return;
    }
    if(!ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    {
        return;
    }
    int winW = 1;
    int winH = 1;
    glfwGetWindowSize(app.window, &winW, &winH);
    // 右键转向时鼠标被锁住，拾取看向屏幕中心
    float x = app.looking ? 0.f : (2.f * io.MousePos.x) / (float)winW - 1.f;
    float y = app.looking ? 0.f : 1.f - (2.f * io.MousePos.y) / (float)winH;
    glm::mat4 inv = glm::inverse(project * view);
    glm::vec4 nearH = inv * glm::vec4(x, y, -1.f, 1.f);
    glm::vec4 farH = inv * glm::vec4(x, y, 1.f, 1.f);
    nearH /= nearH.w;
    farH /= farH.w;
    app.scene.PickRay(eye, glm::vec3(farH - nearH));
}

glm::vec3 PickCenter(const Scene& scene)
{
    if(scene.GetPick().index < 0)
    {
        return glm::vec3(0.f);
    }
    const glm::mat4& model = scene.Instances()[scene.GetPick().index].model;
    return glm::vec3(model[3]);
}
