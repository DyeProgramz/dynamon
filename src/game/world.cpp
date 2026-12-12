#include "game/world.h"

#include "ecs/components/mesh.h"
#include "ecs/components/transform.h"
#include "ecs/components/transparent_material.h"
#include "ecs/core/scene.h"
#include "game/visuals.h"
#include "math/evogine_math.h"

#include "compiled/warning_off.h"
#include <algorithm>
#include <cmath>
#include "compiled/warning_on.h"

namespace dynamon
{
namespace
{
using render::Anim;
using render::MaterialDesc;
using render::Shape;

const FVec3 GRASS{0.34f, 0.58f, 0.27f};
const FVec3 GRASS_DARK{0.25f, 0.46f, 0.22f};
const FVec3 GRASS_LIGHT{0.48f, 0.68f, 0.32f};
const FVec3 DIRT{0.62f, 0.50f, 0.34f};
const FVec3 STONE{0.52f, 0.50f, 0.48f};
const FVec3 STONE_DARK{0.36f, 0.34f, 0.36f};
const FVec3 CLIFF{0.55f, 0.45f, 0.38f};
const FVec3 BARK{0.40f, 0.27f, 0.17f};
const FVec3 PORTAL_GLOW{0.95f, 0.2f, 0.8f};
const FVec3 SCAN_FOSSIL{1.0f, 0.8f, 0.25f};
const FVec3 SCAN_MINERAL{0.3f, 0.95f, 1.0f};

MaterialDesc Solid(const FVec3 &color, const Float roughness = 0.85f)
{
    return MaterialDesc{color, 0.0f, roughness, 0.0f};
}

MaterialDesc Glow(const FVec3 &color, const Float strength = 2.5f)
{
    return MaterialDesc{color, strength, 0.4f, 0.0f};
}

FVec3 Tint(const FVec3 &color, const Float amount)
{
    return FVec3{
        std::clamp(color.x * amount, 0.0f, 1.0f), std::clamp(color.y * amount, 0.0f, 1.0f),
        std::clamp(color.z * amount, 0.0f, 1.0f)
    };
}
} // namespace

void World::AddStatic(
    const Shape shape, const MaterialDesc &material, const FVec3 &position, const FVec3 &scale,
    const Float yaw, const Float pitch, const Float roll
)
{
    render::Model model;
    model.Create(scene);
    model.AddPart(shape, material, FVec3{0.0f, 0.0f, 0.0f}, scale, render::EulerRotation(0.0f, pitch, roll));
    model.position = position;
    model.yaw = yaw;
    model.Apply();
    statics.push_back(std::move(model));
}

void World::Build(ecs::Scene *target_scene, const GameState &state)
{
    scene = target_scene;
    portalClosed = state.portalClosed;
    BuildSky();
    BuildGround();
    BuildEdge();
    BuildLab();
    BuildPortal();
    BuildDigSites(state);
    BuildFlora();
    BuildPacks();
    SetPortalClosed(portalClosed);
}

void World::BuildSky()
{
    // The sky is a transparent-queue dome so it never casts sun shadows.
    const ecs::EntityID dome = scene->CreateNewEntity();
    auto *transform = scene->Assign<ecs::components::Transform>(dome);
    transform->localScale = FVec3{900.0f, 900.0f, 900.0f};
    scene->Assign<ecs::components::Mesh>(dome)->mesh = render::GetShape(Shape::Dome);
    scene->Assign<ecs::components::TransparentMaterial>(dome)->material =
        render::GetSkyMaterial(FVec3{0.42f, 0.66f, 0.95f});
}

void World::BuildGround()
{
    AddStatic(Shape::Box, Solid(GRASS), FVec3{0.0f, -0.5f, 0.0f}, FVec3{200.0f, 1.0f, 200.0f});
    // grass patches
    for (Int32 i = 0; i < 34; ++i)
    {
        const Float a = RandomRange(random, 0.0f, 2.0f * math::PI);
        const Float r = RandomRange(random, 4.0f, 70.0f);
        const Float size = RandomRange(random, 4.0f, 11.0f);
        const FVec3 color = i % 2 == 0 ? GRASS_DARK : GRASS_LIGHT;
        AddStatic(
            Shape::Cylinder, Solid(color), FVec3{std::cos(a) * r, 0.005f + i * 0.0004f, std::sin(a) * r},
            FVec3{size, 0.01f, size * RandomRange(random, 0.6f, 1.0f)}, a
        );
    }
    // dirt path from the lab to the portal
    for (Int32 i = 0; i < 14; ++i)
    {
        const Float z = -8.0f + i * 4.6f;
        const Float x = std::sin(z * 0.08f) * 4.0f;
        AddStatic(
            Shape::Cylinder, Solid(DIRT), FVec3{x, 0.02f, z}, FVec3{4.2f, 0.01f, 5.6f},
            std::cos(z * 0.08f) * 0.3f
        );
    }
    // pond
    const FVec3 pond{-50.0f, 0.0f, 22.0f};
    AddStatic(Shape::Cylinder, Solid(DIRT), pond + FVec3{0.0f, 0.03f, 0.0f}, FVec3{21.0f, 0.02f, 17.0f});
    AddStatic(
        Shape::Cylinder, MaterialDesc{FVec3{0.18f, 0.45f, 0.75f}, 0.15f, 0.08f, 0.2f},
        pond + FVec3{0.0f, 0.06f, 0.0f}, FVec3{18.0f, 0.02f, 14.0f}
    );
    obstacles.push_back({pond + FVec3{-3.0f, 0.0f, 0.0f}, 6.0f});
    obstacles.push_back({pond + FVec3{3.0f, 0.0f, 0.0f}, 6.0f});
    obstacles.push_back({pond + FVec3{0.0f, 0.0f, 2.5f}, 5.5f});
    obstacles.push_back({pond + FVec3{0.0f, 0.0f, -2.5f}, 5.5f});
    for (Int32 i = 0; i < 6; ++i)
    {
        const Float a = static_cast<Float>(i) * 1.1f;
        AddStatic(
            Shape::Cylinder, Solid(FVec3{0.30f, 0.55f, 0.25f}),
            pond + FVec3{std::cos(a) * 9.5f, 0.6f, std::sin(a) * 7.5f}, FVec3{0.12f, 1.2f, 0.12f}
        );
    }
}

void World::BuildEdge()
{
    // cliff ring keeping the player inside the valley
    constexpr Int32 COUNT = 46;
    for (Int32 i = 0; i < COUNT; ++i)
    {
        const Float a = static_cast<Float>(i) / COUNT * 2.0f * math::PI;
        const Float r = 82.0f + RandomRange(random, -2.0f, 4.0f);
        const FVec3 p{std::cos(a) * r, 0.0f, std::sin(a) * r};
        const Float h = RandomRange(random, 10.0f, 20.0f);
        AddStatic(Shape::Sphere, Solid(Tint(CLIFF, RandomRange(random, 0.85f, 1.1f))), p + FVec3{0.0f, h * 0.25f, 0.0f}, FVec3{14.0f, h, 12.0f}, a);
        AddStatic(Shape::Cone, Solid(Tint(GRASS_DARK, 0.9f)), p + FVec3{0.0f, h * 0.62f, 0.0f}, FVec3{9.0f, h * 0.35f, 8.0f}, a);
    }
    // distant peaks
    for (Int32 i = 0; i < 18; ++i)
    {
        const Float a = static_cast<Float>(i) / 18.0f * 2.0f * math::PI + 0.1f;
        const Float h = RandomRange(random, 26.0f, 42.0f);
        AddStatic(
            Shape::Cone, Solid(Tint(FVec3{0.45f, 0.5f, 0.6f}, RandomRange(random, 0.9f, 1.1f))),
            FVec3{std::cos(a) * 96.0f, h * 0.5f - 2.0f, std::sin(a) * 96.0f}, FVec3{30.0f, h, 30.0f}
        );
        AddStatic(
            Shape::Cone, Solid(FVec3{0.95f, 0.96f, 1.0f}),
            FVec3{std::cos(a) * 96.0f, h * 0.85f - 2.0f, std::sin(a) * 96.0f}, FVec3{9.5f, h * 0.31f, 9.5f}
        );
    }
}

void World::BuildLab()
{
    const FVec3 base{0.0f, 0.0f, -18.0f};
    const FVec3 wall{0.88f, 0.90f, 0.92f};
    const FVec3 teal{0.12f, 0.50f, 0.62f};
    const FVec3 glow{0.3f, 0.95f, 1.0f};
    AddStatic(Shape::Box, Solid(STONE, 0.9f), base + FVec3{0.0f, 0.2f, 0.0f}, FVec3{13.0f, 0.4f, 9.0f});
    AddStatic(Shape::Box, Solid(wall, 0.5f), base + FVec3{0.0f, 2.2f, -0.6f}, FVec3{10.0f, 3.6f, 6.0f});
    AddStatic(Shape::Sphere, Solid(teal, 0.35f), base + FVec3{0.0f, 4.0f, -0.6f}, FVec3{10.6f, 3.0f, 6.6f});
    AddStatic(Shape::Box, Solid(teal, 0.4f), base + FVec3{0.0f, 3.95f, -0.6f}, FVec3{10.4f, 0.3f, 6.4f});
    // doorway and windows
    AddStatic(Shape::Box, Glow(glow, 1.2f), base + FVec3{0.0f, 1.6f, 2.42f}, FVec3{2.2f, 2.8f, 0.1f});
    for (const Float side : {-1.0f, 1.0f})
    {
        AddStatic(Shape::Box, Glow(FVec3{0.85f, 0.95f, 1.0f}, 0.6f), base + FVec3{side * 3.4f, 2.4f, 2.42f}, FVec3{1.8f, 1.1f, 0.1f});
        AddStatic(Shape::Cylinder, Solid(teal), base + FVec3{side * 5.2f, 2.0f, 2.5f}, FVec3{0.5f, 4.0f, 0.5f});
    }
    // antenna
    AddStatic(Shape::Cylinder, Solid(STONE_DARK), base + FVec3{3.0f, 6.5f, -1.5f}, FVec3{0.18f, 4.0f, 0.18f});
    AddStatic(Shape::Sphere, Glow(FVec3{1.0f, 0.4f, 0.3f}, 3.0f), base + FVec3{3.0f, 8.6f, -1.5f}, FVec3{0.45f, 0.45f, 0.45f});
    // terminal in front of the lab
    AddStatic(Shape::Box, Solid(teal, 0.4f), labTerminal + FVec3{0.0f, 0.65f, 0.0f}, FVec3{1.0f, 1.3f, 0.6f});
    AddStatic(Shape::Box, Glow(glow, 2.2f), labTerminal + FVec3{0.0f, 1.25f, 0.28f}, FVec3{0.8f, 0.5f, 0.06f}, 0.0f, -0.4f);
    {
        render::Model holo;
        holo.Create(scene);
        holo.AddPart(Shape::Ring, Glow(glow, 3.0f), FVec3{0.0f, 2.1f, 0.0f}, FVec3{1.0f, 1.0f, 1.0f}, Anim::Spin, 0.0f, 1.2f);
        holo.AddPart(Shape::Sphere, Glow(glow, 2.0f), FVec3{0.0f, 2.1f, 0.0f}, FVec3{0.3f, 0.3f, 0.3f}, Anim::Bob, 0.0f, 2.0f);
        holo.position = labTerminal;
        holo.Apply();
        statics.push_back(std::move(holo));
    }
    obstacles.push_back({base + FVec3{-3.5f, 0.0f, -0.6f}, 3.6f});
    obstacles.push_back({base + FVec3{0.0f, 0.0f, -0.6f}, 3.6f});
    obstacles.push_back({base + FVec3{3.5f, 0.0f, -0.6f}, 3.6f});
    obstacles.push_back({labTerminal, 0.7f});
}

void World::BuildPortal()
{
    const FVec3 p = portalPosition;
    AddStatic(Shape::Cylinder, Solid(STONE_DARK, 0.9f), p + FVec3{0.0f, 0.25f, 0.0f}, FVec3{14.0f, 0.5f, 14.0f});
    AddStatic(Shape::Cylinder, Solid(STONE, 0.9f), p + FVec3{0.0f, 0.55f, 0.0f}, FVec3{10.0f, 0.2f, 10.0f});
    for (const Float side : {-1.0f, 1.0f})
    {
        AddStatic(Shape::Box, Solid(STONE_DARK), p + FVec3{side * 3.9f, 3.2f, 0.0f}, FVec3{1.2f, 6.0f, 1.2f});
        AddStatic(Shape::Cone, Glow(PORTAL_GLOW, 1.5f), p + FVec3{side * 3.9f, 6.8f, 0.0f}, FVec3{1.0f, 1.4f, 1.0f});
    }
    portalRing.Create(scene);
    portalRing.AddPart(Shape::Ring, Glow(FVec3{0.6f, 0.3f, 0.9f}, 1.5f), FVec3{0.0f, 3.8f, 0.0f}, FVec3{7.0f, 7.0f, 7.0f}, render::EulerRotation(0.0f, math::PI * 0.5f, 0.0f));
    portalRing.position = p;
    portalRing.Apply();

    portalCore.Create(scene);
    portalCore.AddPart(Shape::Sphere, Glow(PORTAL_GLOW, 2.2f), FVec3{0.0f, 3.8f, 0.0f}, FVec3{6.2f, 6.2f, 0.35f}, Anim::Pulse, 0.0f, 0.4f);
    portalCore.AddPart(Shape::Sphere, Glow(FVec3{0.25f, 0.05f, 0.3f}, 1.0f), FVec3{0.0f, 3.8f, 0.0f}, FVec3{4.0f, 4.0f, 0.45f}, Anim::Pulse, 1.5f, 0.6f);
    portalCore.position = p;
    portalCore.Apply();

    for (Int32 i = 0; i < 8; ++i)
    {
        render::Model shard;
        shard.Create(scene);
        shard.AddPart(Shape::Cone, Glow(PORTAL_GLOW, 1.8f), FVec3{0.0f, 0.0f, 0.0f}, FVec3{0.5f, 1.4f, 0.5f}, Anim::Spin, static_cast<Float>(i), 2.0f);
        shard.position = p;
        portalShards.push_back(std::move(shard));
    }
    obstacles.push_back({p + FVec3{-3.9f, 0.0f, 0.0f}, 1.2f});
    obstacles.push_back({p + FVec3{3.9f, 0.0f, 0.0f}, 1.2f});
    obstacles.push_back({p + FVec3{0.0f, 0.0f, 0.4f}, 2.4f});
}

Bool World::IsAreaFree(const FVec3 &position, const Float radius) const
{
    if (math::GetLength(Flat(position)) > 68.0f)
    {
        return false;
    }
    // keep the lab, path, portal and pond clear
    if (Distance2D(position, FVec3{0.0f, 0.0f, -16.0f}) < 12.0f + radius ||
        Distance2D(position, portalPosition) < 12.0f + radius)
    {
        return false;
    }
    if (std::fabs(position.x - std::sin(position.z * 0.08f) * 4.0f) < 5.0f + radius &&
        position.z > -12.0f && position.z < 58.0f)
    {
        return false;
    }
    for (const Obstacle &obstacle : obstacles)
    {
        if (Distance2D(position, obstacle.position) < obstacle.radius + radius + 1.5f)
        {
            return false;
        }
    }
    for (const DigSite &site : digSites)
    {
        if (Distance2D(position, site.position) < radius + 4.0f)
        {
            return false;
        }
    }
    return Distance2D(position, FVec3{0.0f, 0.0f, 6.0f}) > radius + 5.0f;
}

void World::BuildFlora()
{
    // trees
    Int32 placed = 0;
    for (Int32 attempt = 0; attempt < 600 && placed < 48; ++attempt)
    {
        const FVec3 p{RandomRange(random, -70.0f, 70.0f), 0.0f, RandomRange(random, -70.0f, 70.0f)};
        if (!IsAreaFree(p, 2.0f))
        {
            continue;
        }
        placed += 1;
        const Float height = RandomRange(random, 2.6f, 4.2f);
        AddStatic(Shape::Cylinder, Solid(BARK), p + FVec3{0.0f, height * 0.5f, 0.0f}, FVec3{0.55f, height, 0.55f});
        const FVec3 leaf = Tint(FVec3{0.22f, 0.52f, 0.24f}, RandomRange(random, 0.8f, 1.2f));
        if (placed % 3 == 0)
        {
            // conifer
            for (Int32 layer = 0; layer < 3; ++layer)
            {
                const Float w = 3.4f - layer * 0.9f;
                AddStatic(Shape::Cone, Solid(Tint(leaf, 0.8f)), p + FVec3{0.0f, height + layer * 1.3f, 0.0f}, FVec3{w, 2.2f, w});
            }
        }
        else
        {
            const Float size = RandomRange(random, 3.0f, 4.2f);
            AddStatic(Shape::Sphere, Solid(leaf), p + FVec3{0.0f, height + size * 0.35f, 0.0f}, FVec3{size, size * 0.85f, size});
            AddStatic(Shape::Sphere, Solid(Tint(leaf, 1.15f)), p + FVec3{0.6f, height + size * 0.62f, 0.3f}, FVec3{size * 0.6f, size * 0.55f, size * 0.6f});
        }
        obstacles.push_back({p, 0.7f});
    }
    // boulders
    placed = 0;
    for (Int32 attempt = 0; attempt < 400 && placed < 26; ++attempt)
    {
        const FVec3 p{RandomRange(random, -70.0f, 70.0f), 0.0f, RandomRange(random, -70.0f, 70.0f)};
        const Float size = RandomRange(random, 1.2f, 3.2f);
        if (!IsAreaFree(p, size * 0.5f))
        {
            continue;
        }
        placed += 1;
        AddStatic(
            Shape::Sphere, Solid(Tint(STONE, RandomRange(random, 0.85f, 1.15f))),
            p + FVec3{0.0f, size * 0.25f, 0.0f}, FVec3{size, size * 0.75f, size * 0.9f},
            RandomRange(random, 0.0f, 3.0f)
        );
        obstacles.push_back({p, size * 0.45f});
    }
    // glowing crystal clusters (decor)
    placed = 0;
    for (Int32 attempt = 0; attempt < 300 && placed < 12; ++attempt)
    {
        const FVec3 p{RandomRange(random, -66.0f, 66.0f), 0.0f, RandomRange(random, -66.0f, 66.0f)};
        if (!IsAreaFree(p, 1.0f))
        {
            continue;
        }
        placed += 1;
        const FVec3 color = placed % 2 == 0 ? FVec3{0.45f, 0.85f, 1.0f} : FVec3{0.75f, 0.55f, 1.0f};
        for (Int32 c = 0; c < 3; ++c)
        {
            const Float h = RandomRange(random, 0.8f, 1.8f);
            AddStatic(
                Shape::Cone, Glow(color, 1.2f),
                p + FVec3{RandomRange(random, -0.4f, 0.4f), h * 0.5f, RandomRange(random, -0.4f, 0.4f)},
                FVec3{0.45f, h, 0.45f}, 0.0f, RandomRange(random, -0.3f, 0.3f), RandomRange(random, -0.3f, 0.3f)
            );
        }
        obstacles.push_back({p, 0.7f});
    }
    // flowers
    const FVec3 petals[] = {{1.0f, 0.85f, 0.3f}, {1.0f, 0.5f, 0.6f}, {0.7f, 0.6f, 1.0f}, {1.0f, 1.0f, 1.0f}};
    for (Int32 i = 0; i < 70; ++i)
    {
        const FVec3 p{RandomRange(random, -66.0f, 66.0f), 0.0f, RandomRange(random, -66.0f, 66.0f)};
        AddStatic(Shape::Sphere, Solid(petals[i % 4], 0.6f), p + FVec3{0.0f, 0.22f, 0.0f}, FVec3{0.22f, 0.14f, 0.22f});
    }
}

void World::BuildDigSites(const GameState &state)
{
    struct SiteDef
    {
        FVec3 position;
        DigKind kind;
        SpeciesId fossil;
    };
    const SiteDef defs[] = {
        {{22.0f, 0.0f, 16.0f}, DigKind::Fossil, SpeciesId::Zephlit},
        {{-30.0f, 0.0f, 38.0f}, DigKind::Fossil, SpeciesId::Mossk},
        {{14.0f, 0.0f, -24.0f}, DigKind::Minerals, SpeciesId::Count},
        {{-18.0f, 0.0f, -2.0f}, DigKind::Minerals, SpeciesId::Count},
        {{38.0f, 0.0f, -30.0f}, DigKind::Minerals, SpeciesId::Count},
        {{-42.0f, 0.0f, -30.0f}, DigKind::Minerals, SpeciesId::Count},
        {{-10.0f, 0.0f, 48.0f}, DigKind::Fossil, SpeciesId::Cindrel},
        {{30.0f, 0.0f, 46.0f}, DigKind::Minerals, SpeciesId::Count},
        {{48.0f, 0.0f, 8.0f}, DigKind::Minerals, SpeciesId::Count},
    };
    Int32 id = 0;
    for (const SiteDef &def : defs)
    {
        DigSite site;
        site.id = id++;
        site.position = def.position;
        site.kind = def.kind;
        site.fossilSpecies = static_cast<Int32>(def.fossil);
        site.cleared = std::find(state.clearedDigSites.begin(), state.clearedDigSites.end(), site.id) !=
                       state.clearedDigSites.end();
        digSites.push_back(std::move(site));
    }
    for (DigSite &site : digSites)
    {
        const FVec3 color = site.kind == DigKind::Fossil ? SCAN_FOSSIL : SCAN_MINERAL;
        site.marker.Create(scene);
        site.marker.AddPart(Shape::Cylinder, Glow(color, 2.5f), FVec3{0.0f, 2.5f, 0.0f}, FVec3{0.12f, 5.0f, 0.12f});
        site.marker.AddPart(Shape::Ring, Glow(color, 3.0f), FVec3{0.0f, 0.15f, 0.0f}, FVec3{2.6f, 1.0f, 2.6f}, Anim::Pulse, 0.0f, 1.5f);
        site.marker.AddPart(
            site.kind == DigKind::Fossil ? Shape::Sphere : Shape::Cone, Glow(color, 3.0f),
            FVec3{0.0f, 5.4f, 0.0f}, FVec3{0.6f, 0.6f, 0.6f}, Anim::Bob, 0.0f, 3.0f
        );
        site.marker.position = site.position;
        site.marker.visible = false;
        site.marker.Apply();

        // a patch of disturbed soil hints that something is buried
        site.mound.Create(scene);
        site.mound.AddPart(Shape::Sphere, Solid(Tint(DIRT, 0.85f)), FVec3{0.0f, 0.0f, 0.0f}, FVec3{2.4f, 0.35f, 2.0f});
        site.mound.AddPart(Shape::Sphere, Solid(Tint(STONE, 0.9f)), FVec3{0.5f, 0.12f, 0.3f}, FVec3{0.4f, 0.3f, 0.35f});
        site.mound.position = site.position;
        site.mound.visible = !site.cleared;
        site.mound.Apply();
    }
}

void World::BuildPacks()
{
    struct PackDef
    {
        FVec3 home;
        std::vector<SpeciesId> enemies;
    };
    const PackDef defs[] = {
        {{30.0f, 0.0f, 2.0f}, {SpeciesId::Gloomite, SpeciesId::Gloomite}},
        {{-26.0f, 0.0f, 16.0f}, {SpeciesId::Gloomite, SpeciesId::Shardfang}},
        {{8.0f, 0.0f, 32.0f}, {SpeciesId::Shardfang, SpeciesId::Gloomite, SpeciesId::Gloomite}},
        {{-40.0f, 0.0f, -14.0f}, {SpeciesId::Gloomite, SpeciesId::Gloomite, SpeciesId::Gloomite}},
        {{44.0f, 0.0f, 30.0f}, {SpeciesId::Shardfang, SpeciesId::Shardfang}},
    };
    Int32 id = 0;
    for (const PackDef &def : defs)
    {
        VoidPack pack;
        pack.id = id++;
        pack.home = def.home;
        pack.position = def.home;
        pack.wanderTarget = def.home;
        for (const SpeciesId enemy : def.enemies)
        {
            pack.enemies.push_back(static_cast<Int32>(enemy));
        }
        pack.model.Create(scene);
        BuildCreatureModel(pack.model, pack.enemies.front());
        // dark aura ring marking a roaming pack
        pack.model.AddPart(
            Shape::Ring, Glow(PORTAL_GLOW, 2.0f), FVec3{0.0f, 0.1f, 0.0f},
            FVec3{2.2f, 1.0f, 2.2f}, Anim::Pulse, 0.0f, 1.0f
        );
        pack.model.position = pack.position;
        pack.model.Apply();
        packs.push_back(std::move(pack));
    }
}

void World::UpdateMarker(DigSite &site, const Float elapsed)
{
    site.revealTimer = std::max(0.0f, site.revealTimer - elapsed);
    site.marker.visible = !site.cleared && (site.revealTimer > 0.0f || site.sensed);
    site.marker.time = time;
    site.marker.Apply();
}

void World::Update(const Float elapsed, const FVec3 &player_position, const Bool packs_active)
{
    time += elapsed;
    for (DigSite &site : digSites)
    {
        UpdateMarker(site, elapsed);
    }
    for (render::Model &model : statics)
    {
        // only animated statics need refreshing: the hologram is the one with animation
        model.time = time;
    }
    if (!statics.empty())
    {
        for (render::Model &model : statics)
        {
            if (Distance2D(model.position, labTerminal) < 0.01f)
            {
                model.Apply();
            }
        }
    }

    // portal
    portalCore.time = time;
    portalCore.visible = !portalClosed;
    portalCore.Apply();
    for (size_t i = 0; i < portalShards.size(); ++i)
    {
        render::Model &shard = portalShards[i];
        const Float a = time * 0.5f + static_cast<Float>(i) / portalShards.size() * 2.0f * math::PI;
        shard.position = portalPosition + FVec3{std::cos(a) * 5.5f, 3.8f + std::sin(a) * 5.5f, std::sin(time + i) * 0.6f};
        shard.time = time;
        shard.visible = !portalClosed;
        shard.Apply();
    }

    // roaming Voidling packs
    for (VoidPack &pack : packs)
    {
        if (!pack.alive)
        {
            pack.respawnTimer -= elapsed;
            if (pack.respawnTimer <= 0.0f && Distance2D(player_position, pack.home) > 25.0f && !portalClosed)
            {
                pack.alive = true;
                pack.position = pack.home;
            }
            pack.model.visible = pack.alive;
            pack.model.Apply();
            continue;
        }
        pack.model.visible = true;
        pack.model.time = time;
        if (!packs_active)
        {
            pack.model.moving = 0.0f;
            pack.model.Apply();
            continue;
        }
        const Float player_distance = Distance2D(player_position, pack.position);
        const Bool chasing = player_distance < 11.0f && Distance2D(player_position, pack.home) < 24.0f;
        FVec3 target = pack.wanderTarget;
        Float speed = 2.0f;
        if (chasing)
        {
            target = player_position;
            speed = 4.2f;
        }
        else
        {
            pack.wanderTimer -= elapsed;
            if (pack.wanderTimer <= 0.0f || Distance2D(pack.position, pack.wanderTarget) < 0.5f)
            {
                const Float a = RandomRange(random, 0.0f, 2.0f * math::PI);
                const Float r = RandomRange(random, 0.0f, 9.0f);
                pack.wanderTarget = pack.home + FVec3{std::cos(a) * r, 0.0f, std::sin(a) * r};
                pack.wanderTimer = RandomRange(random, 3.0f, 6.0f);
            }
        }
        const FVec3 delta = Flat(target - pack.position);
        const Float length = math::GetLength(delta);
        Float moving = 0.0f;
        if (length > 0.3f)
        {
            const FVec3 step = delta * (std::min(length, speed * elapsed) / length);
            pack.position = Move(pack.position, pack.position + step, 0.9f);
            pack.yaw = ApproachAngle(pack.yaw, std::atan2(delta.x, delta.z), 6.0f * elapsed);
            moving = 1.0f;
        }
        pack.model.position = pack.position;
        pack.model.yaw = pack.yaw;
        pack.model.moving = moving;
        pack.model.walkCycle += elapsed * 9.0f * moving;
        pack.model.Apply();
    }
}

FVec3 World::Move(const FVec3 &from, const FVec3 &to, const Float radius) const
{
    (void)from;
    FVec3 result = to;
    for (Int32 iteration = 0; iteration < 3; ++iteration)
    {
        for (const Obstacle &obstacle : obstacles)
        {
            const FVec3 delta = Flat(result - obstacle.position);
            const Float distance = math::GetLength(delta);
            const Float min_distance = obstacle.radius + radius;
            if (distance < min_distance)
            {
                const FVec3 normal = distance > 0.0001f ? delta / distance : FVec3{1.0f, 0.0f, 0.0f};
                result = FVec3{obstacle.position.x, result.y, obstacle.position.z} + normal * min_distance;
                result.y = to.y;
            }
        }
    }
    const Float distance = math::GetLength(Flat(result));
    if (distance > mapRadius)
    {
        result.x *= mapRadius / distance;
        result.z *= mapRadius / distance;
    }
    return result;
}

Int32 World::Scan(const FVec3 &origin, Effects &effects)
{
    constexpr Float SCAN_RADIUS = 20.0f;
    effects.Spawn(origin + FVec3{0.0f, 0.4f, 0.0f}, FVec3{0.3f, 0.95f, 1.0f}, 1.0f, SCAN_RADIUS * 2.0f, 0.9f, Shape::ThinRing);
    effects.Spawn(origin + FVec3{0.0f, 1.2f, 0.0f}, FVec3{0.3f, 0.95f, 1.0f}, 0.4f, 2.5f, 0.35f);
    Int32 revealed = 0;
    for (DigSite &site : digSites)
    {
        if (site.cleared || Distance2D(site.position, origin) > SCAN_RADIUS)
        {
            continue;
        }
        if (site.revealTimer <= 0.0f)
        {
            revealed += 1;
        }
        site.revealTimer = 45.0f;
    }
    return revealed;
}

void World::ClearDigSite(const Int32 id)
{
    for (DigSite &site : digSites)
    {
        if (site.id == id)
        {
            site.cleared = true;
            site.mound.visible = false;
            site.mound.Apply();
            site.marker.visible = false;
            site.marker.Apply();
        }
    }
}

void World::SetPortalClosed(const Bool closed)
{
    portalClosed = closed;
    if (closed)
    {
        for (VoidPack &pack : packs)
        {
            pack.alive = false;
            pack.respawnTimer = 1e9f;
            pack.model.visible = false;
            pack.model.Apply();
        }
    }
}

void World::DefeatPack(const Int32 id)
{
    for (VoidPack &pack : packs)
    {
        if (pack.id == id)
        {
            pack.alive = false;
            pack.respawnTimer = 75.0f;
            pack.model.visible = false;
            pack.model.Apply();
        }
    }
}
void World::ResetFromState(const GameState &state)
{
    for (DigSite &site : digSites)
    {
        site.cleared = std::find(state.clearedDigSites.begin(), state.clearedDigSites.end(), site.id) !=
                       state.clearedDigSites.end();
        site.revealTimer = 0.0f;
        site.sensed = false;
        site.mound.visible = !site.cleared;
        site.mound.Apply();
        site.marker.visible = false;
        site.marker.Apply();
    }
    for (VoidPack &pack : packs)
    {
        pack.alive = true;
        pack.respawnTimer = 0.0f;
        pack.position = pack.home;
        pack.wanderTarget = pack.home;
    }
    SetPortalClosed(state.portalClosed);
}
} // namespace dynamon
