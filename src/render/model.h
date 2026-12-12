#pragma once
#include "ecs/core/types.h"
#include "primitive/fvec3.h"
#include "primitive/quat.h"
#include "render/shapes.h"

#include "compiled/warning_off.h"
#include <vector>
#include "compiled/warning_on.h"

namespace ecs
{
class Scene;
}

namespace dynamon::render
{
enum class Anim
{
    None,
    LegSwing,  // swings forward/back with the walk cycle
    ArmSwing,  // opposite to legs, smaller
    Bob,       // idle float up and down
    Wing,      // flaps around the forward axis
    Spin,      // spins around Y
    TailWag,   // sways sideways
    Pulse      // breathes in scale
};

struct Part
{
    ecs::EntityID entity = ecs::INVALID_ENTITY_ID;
    FVec3 offset;
    FVec3 scale{1.0f, 1.0f, 1.0f};
    Quat rotation = Quat::GetIdentity();
    Anim anim = Anim::None;
    Float phase = 0.0f;
    Float amount = 1.0f;
};

// A set of shape entities posed together. Positions are in model space where
// +Z is forward and Y is up; the model is placed by position, yaw and scale.
class Model
{
  public:
    void Create(ecs::Scene *scene);
    void Destroy();
    [[nodiscard]]
    Bool IsCreated() const
    {
        return scene != nullptr;
    }

    Part &AddPart(
        const Shape shape, const MaterialDesc &material, const FVec3 &offset, const FVec3 &scale,
        const Anim anim = Anim::None, const Float phase = 0.0f, const Float amount = 1.0f
    );
    Part &AddPart(
        const Shape shape, const MaterialDesc &material, const FVec3 &offset, const FVec3 &scale,
        const Quat &rotation, const Anim anim = Anim::None, const Float phase = 0.0f,
        const Float amount = 1.0f
    );

    // Writes every part transform. walk is the walk cycle (radians), moving 0..1.
    void Apply();

    FVec3 position;
    Float yaw = 0.0f;
    Float pitch = 0.0f;
    Float scale = 1.0f;
    Float walkCycle = 0.0f;
    Float moving = 0.0f;
    Float time = 0.0f;
    Float squash = 0.0f;  // > 0 briefly after a hit, squashes the whole model
    Bool visible = true;

  private:
    ecs::Scene *scene = nullptr;
    std::vector<Part> parts;
};

[[nodiscard]]
Quat YawRotation(const Float yaw);
[[nodiscard]]
Quat EulerRotation(const Float yaw, const Float pitch, const Float roll);
} // namespace dynamon::render
