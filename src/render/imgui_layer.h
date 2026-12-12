#pragma once
#include "platform/types.h"

struct ImFont;

namespace dynamon::render
{
// Sets up Dear ImGui on the engine's OpenGL context and appends a render pass that
// draws it on top of everything. Call once, after the engine's render pipeline exists
// (that is, from the first scene update). ImGui calls are valid from the next frame.
void InitializeImGui();
[[nodiscard]]
Bool IsImGuiReady();

struct Fonts
{
    ImFont *body = nullptr;
    ImFont *small = nullptr;
    ImFont *large = nullptr;
    ImFont *title = nullptr;
};
[[nodiscard]]
const Fonts &GetFonts();
} // namespace dynamon::render
