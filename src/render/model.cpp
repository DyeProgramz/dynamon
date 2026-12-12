#include "render/model.h"

#include "ecs/components/mesh.h"
#include "ecs/components/opaque_material.h"
#include "ecs/components/transform.h"
#include "ecs/core/scene.h"
#include "math/evogine_math.h"

#include "compiled/warning_off.h"
#include <algorithm>
#include <cmath>
#include "compiled/warning_on.h"

namespace dynamon::render
{
Quat YawRotation(const Float yaw)
{
    return math::GetAngleAxis(yaw, FVec3{0.0f, 1.0f, 0.0f});
}

Quat EulerRotation(const Float yaw, const Float pitch, const Float roll)
{
    return math::GetAngleAxis(yaw, FVec3{0.0f, 1.0f, 0.0f}) *
           math::GetAngleAxis(pitch, FVec3{1.0f, 0.0f, 0.0f}) *
           math::GetAngleAxis(roll, FVec3{0.0f, 0.0f, 1.0f});
}

void Model::Create(ecs::Scene *target_scene)
{
    scene = target_scene;
}

void Model::Destroy()
{
    if (scene == nullptr)
    {
        return;
    }
    for (const Part &part : parts)
    {
        if (ecs::IsEntityValid(part.entity))
        {
            scene->DestroyEntity(part.entity);
        }
    }
    parts.clear();
    scene = nullptr;
}

Part &Model::AddPart(
    const Shape shape, const MaterialDesc &material, const FVec3 &offset, const FVec3 &part_scale,
    const Anim anim, const Float phase, const Float amount
)
{
    return AddPart(shape, material, offset, part_scale, Quat::GetIdentity(), anim, phase, amount);
}

Part &Model::AddPart(
    const Shape shape, const MaterialDesc &material, const FVec3 &offset, const FVec3 &part_scale,
    const Quat &rotation, const Anim anim, const Float phase, const Float amount
)
{
    Part part;
    part.offset = offset;
    part.scale = part_scale;
    part.rotation = rotation;
    part.anim = anim;
    part.phase = phase;
    part.amount = amount;
    part.entity = scene->CreateNewEntity();
    if (ecs::IsEntityValid(part.entity))
    {
        scene->Assign<ecs::components::Transform>(part.entity);
        scene->Assign<ecs::components::Mesh>(part.entity)->mesh = GetShape(shape);
        scene->Assign<ecs::components::OpaqueMaterial>(part.entity)->material =
            GetMaterial(material);
    }
    parts.push_back(part);
    return parts.back();
}

void Model::Apply()
{
    if (scene == nullptr)
    {
        return;
    }
    const Quat base_rotation = EulerRotation(yaw, pitch, 0.0f);
    const Float squash_y = 1.0f - squash * 0.35f;
    const Float squash_xz = 1.0f + squash * 0.25f;
    for (const Part &part : parts)
    {
        if (!ecs::IsEntityValid(part.entity))
        {
            continue;
        }
        auto *transform = scene->Get<ecs::components::Transform>(part.entity);
        if (transform == nullptr)
        {
            continue;
        }
        if (!visible)
        {
            // Keep the position so hidden parts do not stretch the shadow bounds
            transform->localScale = FVec3{0.0f, 0.0f, 0.0f};
            transform->localPosition = position;
            scene->OnChange<ecs::components::Transform>(part.entity);
            continue;
        }

        FVec3 offset = part.offset;
        FVec3 part_scale = part.scale;
        Quat rotation = part.rotation;
        const Float swing = std::sin(walkCycle + part.phase);
        switch (part.anim)
        {
        case Anim::None:
            break;
        case Anim::LegSwing:
            offset.z += swing * 0.22f * part.amount * moving;
            offset.y += std::max(0.0f, std::cos(walkCycle + part.phase)) * 0.08f * part.amount *
                        moving;
            break;
        case Anim::ArmSwing:
            offset.z += swing * 0.12f * part.amount * moving;
            break;
        case Anim::Bob:
            offset.y += std::sin(time * 2.4f + part.phase) * 0.06f * part.amount;
            break;
        case Anim::Wing:
            rotation = rotation * math::GetAngleAxis(
                                      std::sin(time * 9.0f + part.phase) * 0.45f * part.amount,
                                      FVec3{0.0f, 0.0f, 1.0f}
                                  );
            break;
        case Anim::Spin:
            rotation = math::GetAngleAxis(time * part.amount + part.phase, FVec3{0.0f, 1.0f, 0.0f}) *
                       rotation;
            break;
        case Anim::TailWag:
            offset.x += std::sin(time * 4.0f + part.phase) * 0.08f * part.amount;
            break;
        case Anim::Pulse:
        {
            const Float pulse = 1.0f + std::sin(time * 3.0f + part.phase) * 0.12f * part.amount;
            part_scale = part_scale * pulse;
            break;
        }
        }

        offset.x *= squash_xz;
        offset.z *= squash_xz;
        offset.y *= squash_y;
        part_scale = FVec3{part_scale.x * squash_xz, part_scale.y * squash_y, part_scale.z * squash_xz};

        transform->localPosition = position + base_rotation * (offset * scale);
        transform->localRotation = base_rotation * rotation;
        transform->localScale = part_scale * scale;
        scene->OnChange<ecs::components::Transform>(part.entity);
    }
}
} // namespace dynamon::render
