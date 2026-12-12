#pragma once
#include "input/keyboard_key.h"
#include "primitive/fvec2.h"

namespace dynamon::input
{
using Key = ::input::KeyboardKey;

// Call once per frame before reading, and EndFrame after the game logic.
void BeginFrame();
void EndFrame();

[[nodiscard]]
Bool IsDown(const Key key);
// True only on the frame the key went down.
[[nodiscard]]
Bool WasPressed(const Key key);
[[nodiscard]]
Bool WasReleased(const Key key);

[[nodiscard]]
FVec2 GetMousePosition();
[[nodiscard]]
FVec2 GetMouseDelta();
[[nodiscard]]
Bool IsMouseDown(const Int32 button);  // 0 left, 1 right, 2 middle
[[nodiscard]]
Bool WasMousePressed(const Int32 button);
[[nodiscard]]
Float GetWheel();
} // namespace dynamon::input
