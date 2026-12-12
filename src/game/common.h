#pragma once
#include "primitive/fvec2.h"
#include "primitive/fvec3.h"
#include "render/model.h"

#include "compiled/warning_off.h"
#include <random>
#include <string>
#include <vector>
#include "compiled/warning_on.h"

namespace ecs
{
class Scene;
}

namespace dynamon
{
struct CameraView
{
    FVec3 eye;
    FVec3 target;
    Float fovDegrees = 55.0f;
};

// Projects a world point to window pixels. Returns false when behind the camera.
Bool WorldToScreen(const CameraView &view, const FVec3 &world, const FVec2 &display, FVec2 &out);

[[nodiscard]]
Float Distance2D(const FVec3 &a, const FVec3 &b);
[[nodiscard]]
FVec3 Flat(const FVec3 &v);
[[nodiscard]]
Float YawTowards(const FVec3 &from, const FVec3 &to);
[[nodiscard]]
Float ApproachAngle(const Float current, const Float target, const Float max_step);
[[nodiscard]]
Float RandomRange(std::mt19937 &random, const Float low, const Float high);

// Short-lived glowing shapes: hit sparks, scanner pulses, surges.
class Effects
{
  public:
    void Initialize(ecs::Scene *scene);
    void Spawn(
        const FVec3 &position, const FVec3 &color, const Float start_scale, const Float end_scale,
        const Float lifetime, const render::Shape shape = render::Shape::Sphere,
        const FVec3 &velocity = FVec3{0.0f, 0.0f, 0.0f}, const Float glow = 3.0f
    );
    void Burst(const FVec3 &position, const FVec3 &color, const Int32 count, const Float power);
    void Update(const Float elapsed);
    void Clear();

  private:
    struct Effect
    {
        render::Model model;
        FVec3 velocity;
        Float startScale = 1.0f;
        Float endScale = 1.0f;
        Float lifetime = 1.0f;
        Float age = 0.0f;
    };
    ecs::Scene *scene = nullptr;
    std::vector<Effect> effects;
    std::mt19937 random{1234};
};

struct FloatingText
{
    FVec3 position;
    std::string text;
    FVec3 color;
    Float age = 0.0f;
    Float lifetime = 1.0f;
    Float size = 1.0f;
};
} // namespace dynamon
