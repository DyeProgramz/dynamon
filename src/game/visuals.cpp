#include "game/visuals.h"

#include "math/evogine_math.h"

namespace dynamon
{
namespace
{
using render::Anim;
using render::EulerRotation;
using render::MaterialDesc;
using render::Shape;

constexpr Float HALF_PI = math::PI * 0.5f;

MaterialDesc Solid(const FVec3 &color, const Float roughness = 0.65f)
{
    return MaterialDesc{color, 0.0f, roughness, 0.0f};
}

MaterialDesc Glow(const FVec3 &color, const Float strength = 2.5f)
{
    return MaterialDesc{color, strength, 0.4f, 0.0f};
}

struct HeadFrame
{
    FVec3 center;
    Float size;
};

// Head with eyes, snout, and horns. Everything on the head bobs with the body.
void AddHead(
    render::Model &model, const BodyPlan &body, const HeadFrame &head, const Bool is_enemy,
    const Float bob
)
{
    const Float s = head.size;
    model.AddPart(Shape::Sphere, Solid(body.primary), head.center, FVec3{s, s * 0.92f, s}, Anim::Bob, 0.0f, bob);
    model.AddPart(
        Shape::Sphere, Solid(body.secondary), head.center + FVec3{0.0f, -0.12f * s, 0.42f * s},
        FVec3{s * 0.55f, s * 0.42f, s * 0.5f}, Anim::Bob, 0.0f, bob
    );
    const FVec3 eye_color = is_enemy ? body.accent : FVec3{0.08f, 0.08f, 0.12f};
    const MaterialDesc eye_material = is_enemy ? Glow(eye_color, 4.0f) : Solid(eye_color, 0.2f);
    for (const Float side : {-1.0f, 1.0f})
    {
        model.AddPart(
            Shape::Sphere, eye_material, head.center + FVec3{side * 0.24f * s, 0.12f * s, 0.38f * s},
            FVec3{0.2f * s, 0.24f * s, 0.14f * s}, Anim::Bob, 0.0f, bob
        );
        if (!is_enemy)
        {
            // eye highlight
            model.AddPart(
                Shape::Sphere, Glow(FVec3{1.0f, 1.0f, 1.0f}, 1.5f),
                head.center + FVec3{side * 0.22f * s, 0.18f * s, 0.45f * s},
                FVec3{0.06f * s, 0.06f * s, 0.04f * s}, Anim::Bob, 0.0f, bob
            );
        }
    }
    for (Int32 horn = 0; horn < body.horns; ++horn)
    {
        Float x = 0.0f;
        if (body.horns == 2 || (body.horns == 3 && horn < 2))
        {
            x = horn == 0 ? -0.28f : 0.28f;
        }
        const Float length = horn == 2 ? 0.7f : 0.55f;
        model.AddPart(
            Shape::Cone, Glow(body.accent, 0.8f),
            head.center + FVec3{x * s, 0.5f * s, (horn == 2 ? 0.1f : -0.05f) * s},
            FVec3{0.16f * s, length * s, 0.16f * s}, EulerRotation(0.0f, -0.45f, -x * 0.9f),
            Anim::Bob, 0.0f, bob
        );
    }
}

void AddWings(render::Model &model, const BodyPlan &body, const FVec3 &root, const Float span)
{
    for (const Float side : {-1.0f, 1.0f})
    {
        model.AddPart(
            Shape::Box, Solid(body.secondary, 0.5f), root + FVec3{side * span * 0.55f, 0.0f, 0.0f},
            FVec3{span, 0.06f, span * 0.5f}, EulerRotation(0.0f, 0.0f, side * 0.25f), Anim::Wing,
            side > 0.0f ? 0.0f : math::PI, 1.0f
        );
        model.AddPart(
            Shape::Box, Glow(body.accent, 1.2f), root + FVec3{side * span * 0.95f, 0.02f, -0.05f},
            FVec3{span * 0.3f, 0.08f, span * 0.25f}, EulerRotation(0.0f, 0.0f, side * 0.25f),
            Anim::Wing, side > 0.0f ? 0.0f : math::PI, 1.0f
        );
    }
}

void AddSpikes(render::Model &model, const BodyPlan &body, const FVec3 &start, const Int32 count, const Float spacing)
{
    for (Int32 i = 0; i < count; ++i)
    {
        model.AddPart(
            Shape::Cone, Glow(body.accent, 1.0f), start + FVec3{0.0f, 0.0f, -spacing * i},
            FVec3{0.18f, 0.38f - 0.05f * i, 0.18f}, EulerRotation(0.0f, -0.3f, 0.0f), Anim::Bob,
            0.0f, 0.5f
        );
    }
}

void BuildQuadruped(render::Model &model, const SpeciesInfo &info, const Bool is_child, const Bool is_enemy)
{
    const BodyPlan &body = info.body;
    const Float head_scale = is_child ? 0.85f : 0.6f;
    const Float leg_length = is_child ? 0.35f : 0.55f;
    const Float body_y = leg_length + 0.3f;
    const Float bob = 0.5f;

    for (Int32 i = 0; i < 4; ++i)
    {
        const Float x = (i % 2 == 0) ? -0.3f : 0.3f;
        const Float z = (i < 2) ? 0.42f : -0.42f;
        const Float phase = (i == 0 || i == 3) ? 0.0f : math::PI;
        model.AddPart(
            Shape::Cylinder, Solid(body.primary * 0.8f), FVec3{x, leg_length * 0.5f, z},
            FVec3{0.24f, leg_length, 0.24f}, Anim::LegSwing, phase
        );
        model.AddPart(
            Shape::Sphere, Solid(body.secondary * 0.7f), FVec3{x, 0.06f, z + 0.05f},
            FVec3{0.28f, 0.14f, 0.34f}, Anim::LegSwing, phase
        );
    }
    model.AddPart(Shape::Sphere, Solid(body.primary), FVec3{0.0f, body_y, 0.0f}, FVec3{0.85f, 0.7f, 1.25f}, Anim::Bob, 0.0f, bob);
    model.AddPart(
        Shape::Sphere, Solid(body.secondary), FVec3{0.0f, body_y - 0.12f, 0.08f},
        FVec3{0.65f, 0.5f, 0.95f}, Anim::Bob, 0.0f, bob
    );
    const HeadFrame head{FVec3{0.0f, body_y + 0.38f + (is_child ? 0.1f : 0.0f), 0.62f}, head_scale};
    AddHead(model, body, head, is_enemy, bob);
    if (body.tail)
    {
        model.AddPart(
            Shape::Cone, Solid(body.primary), FVec3{0.0f, body_y + 0.05f, -0.85f},
            FVec3{0.22f, 0.7f, 0.22f}, EulerRotation(0.0f, -HALF_PI - 0.35f, 0.0f), Anim::TailWag
        );
        model.AddPart(
            Shape::Sphere, Glow(body.accent, 1.6f), FVec3{0.0f, body_y + 0.18f, -1.18f},
            FVec3{0.16f, 0.16f, 0.16f}, Anim::TailWag
        );
    }
    if (body.spikes && !is_child)
    {
        AddSpikes(model, body, FVec3{0.0f, body_y + 0.32f, 0.25f}, 3, 0.3f);
    }
    if (body.wings && !is_child)
    {
        AddWings(model, body, FVec3{0.0f, body_y + 0.3f, -0.05f}, 0.85f);
    }
}

void BuildBiped(render::Model &model, const SpeciesInfo &info, const Bool is_child, const Bool is_enemy)
{
    const BodyPlan &body = info.body;
    const Float leg_length = is_child ? 0.4f : 0.7f;
    const Float body_y = leg_length + 0.42f;
    const Float bob = 0.4f;
    for (const Float side : {-1.0f, 1.0f})
    {
        const Float phase = side > 0.0f ? 0.0f : math::PI;
        model.AddPart(
            Shape::Cylinder, Solid(body.primary * 0.8f), FVec3{side * 0.24f, leg_length * 0.5f, 0.0f},
            FVec3{0.26f, leg_length, 0.26f}, Anim::LegSwing, phase
        );
        model.AddPart(
            Shape::Sphere, Solid(body.secondary * 0.7f), FVec3{side * 0.24f, 0.07f, 0.1f},
            FVec3{0.3f, 0.16f, 0.42f}, Anim::LegSwing, phase
        );
        // arms with glowing claws
        model.AddPart(
            Shape::Cylinder, Solid(body.primary), FVec3{side * 0.5f, body_y + 0.05f, 0.1f},
            FVec3{0.18f, 0.55f, 0.18f}, EulerRotation(0.0f, 0.3f, side * 0.25f), Anim::ArmSwing,
            phase + math::PI
        );
        model.AddPart(
            Shape::Cone, Glow(body.accent, 1.4f), FVec3{side * 0.58f, body_y - 0.28f, 0.22f},
            FVec3{0.14f, 0.26f, 0.14f}, EulerRotation(0.0f, math::PI * 0.85f, 0.0f), Anim::ArmSwing,
            phase + math::PI
        );
    }
    model.AddPart(Shape::Sphere, Solid(body.primary), FVec3{0.0f, body_y, 0.0f}, FVec3{0.8f, 0.95f, 0.62f}, Anim::Bob, 0.0f, bob);
    model.AddPart(
        Shape::Sphere, Solid(body.secondary), FVec3{0.0f, body_y - 0.05f, 0.14f},
        FVec3{0.56f, 0.72f, 0.42f}, Anim::Bob, 0.0f, bob
    );
    const HeadFrame head{FVec3{0.0f, body_y + 0.68f, 0.08f}, is_child ? 0.8f : 0.58f};
    AddHead(model, body, head, is_enemy, bob);
    if (body.tail)
    {
        model.AddPart(
            Shape::Cone, Solid(body.primary), FVec3{0.0f, body_y - 0.35f, -0.5f},
            FVec3{0.26f, 0.9f, 0.26f}, EulerRotation(0.0f, -HALF_PI - 0.6f, 0.0f), Anim::TailWag
        );
    }
    if (body.spikes && !is_child)
    {
        AddSpikes(model, body, FVec3{0.0f, body_y + 0.35f, -0.25f}, 3, 0.12f);
    }
    if (body.wings && !is_child)
    {
        AddWings(model, body, FVec3{0.0f, body_y + 0.3f, -0.32f}, 1.0f);
    }
}

void BuildFloater(render::Model &model, const SpeciesInfo &info, const Bool is_child, const Bool is_enemy)
{
    const BodyPlan &body = info.body;
    const Float body_y = is_child ? 0.85f : 1.1f;
    const Float bob = 2.0f;
    model.AddPart(Shape::Sphere, Solid(body.primary), FVec3{0.0f, body_y, 0.0f}, FVec3{0.9f, 0.85f, 0.9f}, Anim::Bob, 0.0f, bob);
    model.AddPart(
        Shape::Sphere, Solid(body.secondary), FVec3{0.0f, body_y - 0.15f, 0.18f},
        FVec3{0.65f, 0.55f, 0.6f}, Anim::Bob, 0.0f, bob
    );
    // eyes directly on the body
    const FVec3 eye_color = is_enemy ? body.accent : FVec3{0.08f, 0.08f, 0.12f};
    for (const Float side : {-1.0f, 1.0f})
    {
        model.AddPart(
            Shape::Sphere, is_enemy ? Glow(eye_color, 4.0f) : Solid(eye_color, 0.2f),
            FVec3{side * 0.2f, body_y + 0.12f, 0.38f}, FVec3{0.17f, 0.22f, 0.12f}, Anim::Bob, 0.0f, bob
        );
        if (!is_enemy)
        {
            model.AddPart(
                Shape::Sphere, Glow(FVec3{1.0f, 1.0f, 1.0f}, 1.5f),
                FVec3{side * 0.19f, body_y + 0.17f, 0.44f}, FVec3{0.05f, 0.05f, 0.04f}, Anim::Bob,
                0.0f, bob
            );
        }
        // fins
        model.AddPart(
            Shape::Box, Solid(body.secondary, 0.5f), FVec3{side * 0.55f, body_y, -0.05f},
            FVec3{0.5f, 0.05f, 0.35f}, EulerRotation(0.0f, 0.0f, side * 0.3f), Anim::Wing,
            side > 0.0f ? 0.0f : math::PI, 1.4f
        );
    }
    // glowing core and antenna
    model.AddPart(
        Shape::Sphere, Glow(body.accent, 2.0f), FVec3{0.0f, body_y - 0.05f, 0.42f},
        FVec3{0.14f, 0.14f, 0.08f}, Anim::Bob, 0.0f, bob
    );
    model.AddPart(
        Shape::Cylinder, Solid(body.primary * 0.8f), FVec3{0.0f, body_y + 0.55f, 0.0f},
        FVec3{0.05f, 0.35f, 0.05f}, Anim::Bob, 0.0f, bob
    );
    model.AddPart(
        Shape::Sphere, Glow(body.accent, 2.5f), FVec3{0.0f, body_y + 0.75f, 0.0f},
        FVec3{0.15f, 0.15f, 0.15f}, Anim::Pulse, 0.0f, 1.0f
    );
    if (body.tail)
    {
        model.AddPart(
            Shape::Cone, Solid(body.primary), FVec3{0.0f, body_y - 0.35f, -0.4f},
            FVec3{0.22f, 0.6f, 0.22f}, EulerRotation(0.0f, -HALF_PI - 0.8f, 0.0f), Anim::TailWag
        );
    }
    if (body.spikes)
    {
        for (Int32 i = 0; i < 5; ++i)
        {
            const Float a = static_cast<Float>(i) / 5.0f * 2.0f * math::PI;
            model.AddPart(
                Shape::Cone, Glow(body.accent, 1.2f),
                FVec3{std::cos(a) * 0.4f, body_y + 0.3f, std::sin(a) * 0.4f - 0.05f},
                FVec3{0.12f, 0.35f, 0.12f}, EulerRotation(0.0f, std::sin(a) * 0.6f, -std::cos(a) * 0.6f),
                Anim::Bob, 0.0f, bob
            );
        }
    }
    if (body.wings && !is_child)
    {
        AddWings(model, body, FVec3{0.0f, body_y + 0.25f, -0.2f}, 0.75f);
    }
}
} // namespace

void BuildCreatureModel(render::Model &model, const Int32 species)
{
    const SpeciesInfo &info = GetSpecies(species);
    const Bool is_child = info.stage == Stage::Child;
    const Bool is_enemy = info.stage == Stage::Enemy;
    switch (info.body.shape)
    {
    case BodyShape::Quadruped:
        BuildQuadruped(model, info, is_child, is_enemy);
        break;
    case BodyShape::Biped:
        BuildBiped(model, info, is_child, is_enemy);
        break;
    case BodyShape::Floater:
        BuildFloater(model, info, is_child, is_enemy);
        break;
    }
    if (info.stage == Stage::Evolved)
    {
        // a floating halo of energy marks evolved Dynamon
        const Float top = info.body.shape == BodyShape::Biped ? 2.3f : 1.8f;
        model.AddPart(
            Shape::Ring, Glow(info.body.accent, 3.0f), FVec3{0.0f, top, 0.0f},
            FVec3{0.9f, 0.9f, 0.9f}, Anim::Spin, 0.0f, 1.5f
        );
    }
    if (is_enemy)
    {
        // Voidlings trail a dark crystal underneath
        model.AddPart(
            Shape::Cone, Glow(info.body.accent, 1.5f), FVec3{0.0f, 0.25f, 0.0f},
            FVec3{0.3f, 0.5f, 0.3f}, EulerRotation(0.0f, math::PI, 0.0f), Anim::Spin, 0.0f, 2.0f
        );
    }
    model.scale = info.size;
}

void BuildRangerModel(render::Model &model)
{
    const FVec3 suit{0.92f, 0.94f, 0.96f};
    const FVec3 trim{0.10f, 0.45f, 0.62f};
    const FVec3 dark{0.14f, 0.16f, 0.22f};
    const FVec3 skin{0.86f, 0.68f, 0.55f};
    const FVec3 glow{0.3f, 0.95f, 1.0f};
    for (const Float side : {-1.0f, 1.0f})
    {
        const Float phase = side > 0.0f ? 0.0f : math::PI;
        model.AddPart(Shape::Cylinder, Solid(dark), FVec3{side * 0.17f, 0.42f, 0.0f}, FVec3{0.22f, 0.8f, 0.22f}, Anim::LegSwing, phase, 1.2f);
        model.AddPart(Shape::Box, Solid(trim), FVec3{side * 0.17f, 0.08f, 0.06f}, FVec3{0.24f, 0.16f, 0.36f}, Anim::LegSwing, phase, 1.2f);
        model.AddPart(
            Shape::Cylinder, Solid(suit), FVec3{side * 0.38f, 1.12f, 0.0f}, FVec3{0.16f, 0.62f, 0.16f},
            EulerRotation(0.0f, 0.0f, side * 0.12f), Anim::ArmSwing, phase + math::PI, 1.6f
        );
        model.AddPart(
            Shape::Sphere, Solid(dark), FVec3{side * 0.42f, 0.78f, 0.0f}, FVec3{0.16f, 0.16f, 0.16f},
            Anim::ArmSwing, phase + math::PI, 1.6f
        );
    }
    model.AddPart(Shape::Cylinder, Solid(suit), FVec3{0.0f, 1.12f, 0.0f}, FVec3{0.56f, 0.7f, 0.38f});
    model.AddPart(Shape::Box, Solid(trim), FVec3{0.0f, 0.86f, 0.0f}, FVec3{0.58f, 0.12f, 0.4f});
    model.AddPart(Shape::Box, Glow(glow, 2.0f), FVec3{0.0f, 1.25f, 0.2f}, FVec3{0.14f, 0.14f, 0.04f});
    // backpack scanner
    model.AddPart(Shape::Box, Solid(dark), FVec3{0.0f, 1.18f, -0.3f}, FVec3{0.42f, 0.5f, 0.22f});
    model.AddPart(Shape::Cylinder, Glow(glow, 2.0f), FVec3{0.0f, 1.5f, -0.32f}, FVec3{0.1f, 0.2f, 0.1f});
    // head with helmet and visor
    model.AddPart(Shape::Sphere, Solid(skin), FVec3{0.0f, 1.72f, 0.0f}, FVec3{0.4f, 0.42f, 0.4f});
    model.AddPart(Shape::Sphere, Solid(trim, 0.35f), FVec3{0.0f, 1.8f, -0.03f}, FVec3{0.46f, 0.36f, 0.46f});
    model.AddPart(Shape::Box, Glow(glow, 1.6f), FVec3{0.0f, 1.76f, 0.19f}, FVec3{0.34f, 0.1f, 0.08f});
    model.scale = 1.0f;
}
} // namespace dynamon
