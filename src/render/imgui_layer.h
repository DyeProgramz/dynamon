#pragma once
#include "platform/types.h"

struct ImFont;

namespace dynamon::render
{
// Adds the game's fonts and style to evogine's ImGui context. Safe to call every
// update; it does the work once, as soon as the engine has created the context.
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
