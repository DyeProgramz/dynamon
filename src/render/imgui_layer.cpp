#include "render/imgui_layer.h"

#include "graphics/render_pass.h"
#include "graphics/renderer.h"
#include "input/manager.h"
#include "input/mouse.h"
#include "utils/logger.h"
#include "window/window_manager.h"

#include "compiled/warning_off.h"
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <chrono>
#include <filesystem>
#include <string>
#include "compiled/warning_on.h"

namespace dynamon::render
{
namespace
{
Bool ready = false;
Bool frameStarted = false;
Fonts fonts;
std::chrono::steady_clock::time_point lastFrame;

std::string FindFont(const char *file_name)
{
    const std::string candidates[] = {
        std::string(DYNAMON_RESOURCE_DIR) + "/fonts/" + file_name,
        std::string("resources/fonts/") + file_name,
        std::string("/usr/share/fonts/truetype/dejavu/") + file_name,
    };
    for (const std::string &candidate : candidates)
    {
        std::error_code error;
        if (std::filesystem::exists(candidate, error))
        {
            return candidate;
        }
    }
    return {};
}

void ApplyStyle()
{
    ImGuiStyle &style = ImGui::GetStyle();
    ImGui::StyleColorsDark(&style);
    style.WindowRounding = 10.0f;
    style.FrameRounding = 6.0f;
    style.GrabRounding = 6.0f;
    style.TabRounding = 6.0f;
    style.WindowBorderSize = 1.0f;
    style.WindowPadding = ImVec2(16, 14);
    style.ItemSpacing = ImVec2(10, 8);
    style.FramePadding = ImVec2(10, 6);
    ImVec4 *c = style.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.05f, 0.08f, 0.13f, 0.92f);
    c[ImGuiCol_Border] = ImVec4(0.30f, 0.75f, 0.95f, 0.45f);
    c[ImGuiCol_TitleBg] = ImVec4(0.06f, 0.16f, 0.26f, 1.0f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.08f, 0.24f, 0.38f, 1.0f);
    c[ImGuiCol_Button] = ImVec4(0.10f, 0.32f, 0.48f, 0.85f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.16f, 0.48f, 0.68f, 1.0f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.22f, 0.60f, 0.82f, 1.0f);
    c[ImGuiCol_Header] = ImVec4(0.10f, 0.32f, 0.48f, 0.7f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.16f, 0.48f, 0.68f, 0.9f);
    c[ImGuiCol_HeaderActive] = ImVec4(0.22f, 0.60f, 0.82f, 1.0f);
    c[ImGuiCol_Tab] = ImVec4(0.08f, 0.22f, 0.34f, 1.0f);
    c[ImGuiCol_TabHovered] = ImVec4(0.16f, 0.48f, 0.68f, 1.0f);
    c[ImGuiCol_TabSelected] = ImVec4(0.14f, 0.40f, 0.58f, 1.0f);
    c[ImGuiCol_PlotHistogram] = ImVec4(0.35f, 0.85f, 1.0f, 1.0f);
    c[ImGuiCol_FrameBg] = ImVec4(0.10f, 0.16f, 0.24f, 1.0f);
}

void LoadFonts()
{
    ImGuiIO &io = ImGui::GetIO();
    const std::string regular = FindFont("DejaVuSans.ttf");
    const std::string bold = FindFont("DejaVuSans-Bold.ttf");
    if (regular.empty())
    {
        LOGWARNING("DejaVuSans.ttf not found, using the ImGui default font");
        fonts.body = io.Fonts->AddFontDefault();
        fonts.small = fonts.body;
        fonts.large = fonts.body;
        fonts.title = fonts.body;
        return;
    }
    const std::string &heavy = bold.empty() ? regular : bold;
    fonts.body = io.Fonts->AddFontFromFileTTF(regular.c_str(), 19.0f);
    fonts.small = io.Fonts->AddFontFromFileTTF(regular.c_str(), 15.0f);
    fonts.large = io.Fonts->AddFontFromFileTTF(heavy.c_str(), 26.0f);
    fonts.title = io.Fonts->AddFontFromFileTTF(heavy.c_str(), 64.0f);
}

void FeedInput()
{
    ImGuiIO &io = ImGui::GetIO();
    const IVec2 size = window::Manager::GetInstance()->GetWindowSize(0);
    io.DisplaySize = ImVec2(static_cast<float>(size.x), static_cast<float>(size.y));
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

    const auto now = std::chrono::steady_clock::now();
    float delta = std::chrono::duration<float>(now - lastFrame).count();
    lastFrame = now;
    io.DeltaTime = delta > 0.0f && delta < 1.0f ? delta : 1.0f / 60.0f;

    auto *input_manager = input::Manager::GetInstance();
    if (input_manager == nullptr)
    {
        return;
    }
    if (auto mouse_opt = input_manager->GetMouse(0); mouse_opt.has_value())
    {
        const input::Mouse &mouse = *mouse_opt.value();
        io.AddMousePosEvent(
            static_cast<float>(mouse.currentPosition.x), static_cast<float>(mouse.currentPosition.y)
        );
        io.AddMouseButtonEvent(0, input::isButtonDown(mouse, input::MouseButton::Left));
        io.AddMouseButtonEvent(1, input::isButtonDown(mouse, input::MouseButton::Right));
        io.AddMouseButtonEvent(2, input::isButtonDown(mouse, input::MouseButton::Middle));
        if (mouse.wheelDelta != 0.0f)
        {
            io.AddMouseWheelEvent(0.0f, mouse.wheelDelta);
        }
    }
}
} // namespace

void InitializeImGui()
{
    if (ready)
    {
        return;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.BackendPlatformName = "dynamon_evogine";
    LoadFonts();
    ApplyStyle();
    if (!ImGui_ImplOpenGL3_Init("#version 330"))
    {
        LOGERROR("ImGui OpenGL3 backend failed to initialize");
        return;
    }
    lastFrame = std::chrono::steady_clock::now();

    const graphics::RenderPass pass{
        "DynamonImGuiPass", nullptr,
        []()
        {
            ImGui_ImplOpenGL3_NewFrame();
            FeedInput();
            ImGui::NewFrame();
            frameStarted = true;
        },
        [](const graphics::RenderQueue &, const graphics::Camera &, const graphics::SceneInfo &)
        {
            if (!frameStarted)
            {
                return;
            }
            frameStarted = false;
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        },
        false
    };
    graphics::Renderer::GetInstance()->AddRenderPass(pass);
    ready = true;
}

Bool IsImGuiReady()
{
    return ready && frameStarted;
}

const Fonts &GetFonts()
{
    return fonts;
}
} // namespace dynamon::render
