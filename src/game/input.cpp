#include "game/input.h"

#include "input/keyboard.h"
#include "input/manager.h"
#include "input/mouse.h"

#include "compiled/warning_off.h"
#include <array>
#include "compiled/warning_on.h"

namespace dynamon::input
{
namespace
{
constexpr size_t KEY_COUNT = static_cast<size_t>(Key::Count);
std::array<Bool, KEY_COUNT> current{};
std::array<Bool, KEY_COUNT> previous{};
std::array<Bool, 3> mouseCurrent{};
std::array<Bool, 3> mousePrevious{};
FVec2 mousePosition;
FVec2 mouseLast;
Float wheel = 0.0f;
Bool hasMouse = false;
} // namespace

void BeginFrame()
{
    auto *manager = ::input::Manager::GetInstance();
    if (manager == nullptr)
    {
        return;
    }
    if (auto keyboard = manager->GetKeyboard(); keyboard.has_value())
    {
        for (size_t i = 0; i < KEY_COUNT; ++i)
        {
            current[i] = keyboard.value()->keys[i].isKeyPressed;
        }
    }
    if (auto mouse_opt = manager->GetMouse(0); mouse_opt.has_value())
    {
        const ::input::Mouse &mouse = *mouse_opt.value();
        const FVec2 position{
            static_cast<Float>(mouse.currentPosition.x), static_cast<Float>(mouse.currentPosition.y)
        };
        mouseLast = hasMouse ? mousePosition : position;
        mousePosition = position;
        hasMouse = true;
        mouseCurrent[0] = ::input::isButtonDown(mouse, ::input::MouseButton::Left);
        mouseCurrent[1] = ::input::isButtonDown(mouse, ::input::MouseButton::Right);
        mouseCurrent[2] = ::input::isButtonDown(mouse, ::input::MouseButton::Middle);
        wheel = mouse.wheelDelta;
    }
}

void EndFrame()
{
    previous = current;
    mousePrevious = mouseCurrent;
}

Bool IsDown(const Key key)
{
    return current[static_cast<size_t>(key)];
}

Bool WasPressed(const Key key)
{
    const size_t i = static_cast<size_t>(key);
    return current[i] && !previous[i];
}

Bool WasReleased(const Key key)
{
    const size_t i = static_cast<size_t>(key);
    return !current[i] && previous[i];
}

FVec2 GetMousePosition()
{
    return mousePosition;
}

FVec2 GetMouseDelta()
{
    return FVec2{mousePosition.x - mouseLast.x, mousePosition.y - mouseLast.y};
}

Bool IsMouseDown(const Int32 button)
{
    return button >= 0 && button < 3 && mouseCurrent[static_cast<size_t>(button)];
}

Bool WasMousePressed(const Int32 button)
{
    return button >= 0 && button < 3 && mouseCurrent[static_cast<size_t>(button)] &&
           !mousePrevious[static_cast<size_t>(button)];
}

Float GetWheel()
{
    return wheel;
}
} // namespace dynamon::input
