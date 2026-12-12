#include "game/common.h"

#include "math/evogine_math.h"

#include "compiled/warning_off.h"
#include <algorithm>
#include <cmath>
#include "compiled/warning_on.h"

namespace dynamon
{
Bool WorldToScreen(const CameraView &view, const FVec3 &world, const FVec2 &display, FVec2 &out)
{
    const FVec3 forward = math::GetNormalized(view.target - view.eye);
    const FVec3 side = math::GetNormalized(math::GetCrossProduct(FVec3{0.0f, 1.0f, 0.0f}, forward));
    const FVec3 up = math::GetCrossProduct(forward, side);
    const FVec3 d = world - view.eye;
    const Float vz = math::GetDotProduct(d, forward);
    if (vz < 0.2f)
    {
        return false;
    }
    const Float vx = math::GetDotProduct(d, side);
    const Float vy = math::GetDotProduct(d, up);
    const Float tan_half = std::tan(math::GetRadians(view.fovDegrees) * 0.5f);
    const Float aspect = display.y > 0.0f ? display.x / display.y : 1.0f;
    const Float nx = vx / (vz * tan_half * aspect);
    const Float ny = vy / (vz * tan_half);
    out = FVec2{(nx * 0.5f + 0.5f) * display.x, (1.0f - (ny * 0.5f + 0.5f)) * display.y};
    return nx > -1.3f && nx < 1.3f && ny > -1.3f && ny < 1.3f;
}

Float Distance2D(const FVec3 &a, const FVec3 &b)
{
    const Float dx = a.x - b.x;
    const Float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

FVec3 Flat(const FVec3 &v)
{
    return FVec3{v.x, 0.0f, v.z};
}

Float YawTowards(const FVec3 &from, const FVec3 &to)
{
    return std::atan2(to.x - from.x, to.z - from.z);
}

Float ApproachAngle(const Float current, const Float target, const Float max_step)
{
    const Float delta = math::GetWrappedAngle(target - current);
    if (std::fabs(delta) <= max_step)
    {
        return target;
    }
    return math::GetWrappedAngle(current + (delta > 0.0f ? max_step : -max_step));
}

Float RandomRange(std::mt19937 &random, const Float low, const Float high)
{
    return std::uniform_real_distribution<Float>(low, high)(random);
}

void Effects::Initialize(ecs::Scene *target_scene)
{
    scene = target_scene;
}

void Effects::Spawn(
    const FVec3 &position, const FVec3 &color, const Float start_scale, const Float end_scale,
    const Float lifetime, const render::Shape shape, const FVec3 &velocity, const Float glow
)
{
    if (scene == nullptr || effects.size() > 300)
    {
        return;
    }
    Effect effect;
    effect.model.Create(scene);
    effect.model.AddPart(
        shape, render::MaterialDesc{color, glow, 0.5f, 0.0f}, FVec3{0.0f, 0.0f, 0.0f},
        FVec3{1.0f, 1.0f, 1.0f}
    );
    effect.model.position = position;
    effect.model.scale = start_scale;
    effect.velocity = velocity;
    effect.startScale = start_scale;
    effect.endScale = end_scale;
    effect.lifetime = std::max(0.05f, lifetime);
    effect.model.Apply();
    effects.push_back(std::move(effect));
}

void Effects::Burst(const FVec3 &position, const FVec3 &color, const Int32 count, const Float power)
{
    for (Int32 i = 0; i < count; ++i)
    {
        const Float a = RandomRange(random, 0.0f, 2.0f * math::PI);
        const Float up = RandomRange(random, 1.0f, 4.0f);
        const Float speed = RandomRange(random, 2.0f, 6.0f) * power;
        Spawn(
            position, color, RandomRange(random, 0.12f, 0.25f) * power, 0.02f,
            RandomRange(random, 0.3f, 0.6f), render::Shape::Sphere,
            FVec3{std::cos(a) * speed, up * power, std::sin(a) * speed}
        );
    }
    Spawn(position, color, 0.3f * power, 1.6f * power, 0.25f);
}

void Effects::Update(const Float elapsed)
{
    for (Effect &effect : effects)
    {
        effect.age += elapsed;
        const Float t = std::min(1.0f, effect.age / effect.lifetime);
        effect.model.position += effect.velocity * elapsed;
        effect.velocity.y -= 6.0f * elapsed;
        effect.model.scale = effect.startScale + (effect.endScale - effect.startScale) * t;
        effect.model.time += elapsed;
        effect.model.Apply();
    }
    for (auto it = effects.begin(); it != effects.end();)
    {
        if (it->age >= it->lifetime)
        {
            it->model.Destroy();
            it = effects.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

void Effects::Clear()
{
    for (Effect &effect : effects)
    {
        effect.model.Destroy();
    }
    effects.clear();
}
} // namespace dynamon
