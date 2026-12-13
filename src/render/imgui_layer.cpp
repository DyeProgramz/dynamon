#include "render/imgui_layer.h"

#include "utils/logger.h"

#include "compiled/warning_off.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <filesystem>
#include <string>
#include "compiled/warning_on.h"

namespace dynamon::render
{
namespace
{
Bool ready = false;
Fonts fonts;

std::string FindFont(const char *file_name)
{
    const std::string candidates[] = {
        std::string("/game/fonts/") + file_name,  // web build mount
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

} // namespace

void InitializeImGui()
{
    // evogine creates the ImGui context, feeds it SDL input and draws it in its overlay
    // pass; the game only adds its fonts and style once that context exists.
    if (ready || ImGui::GetCurrentContext() == nullptr)
    {
        return;
    }
    LoadFonts();
    ApplyStyle();
    ready = true;
}

Bool IsImGuiReady()
{
    // calls are valid only between the engine's NewFrame and Render
    return ready && ImGui::GetCurrentContext() != nullptr && GImGui->WithinFrameScope;
}

const Fonts &GetFonts()
{
    return fonts;
}
} // namespace dynamon::render
