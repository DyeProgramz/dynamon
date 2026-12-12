#pragma once
#include "game/common.h"
#include "game/state.h"
#include "render/model.h"

#include "compiled/warning_off.h"
#include <random>
#include <vector>
#include "compiled/warning_on.h"

namespace ecs
{
class Scene;
}

namespace dynamon
{
struct Obstacle
{
    FVec3 position;
    Float radius = 1.0f;
};

enum class DigKind
{
    Fossil,
    Minerals
};

struct DigSite
{
    Int32 id = 0;
    FVec3 position;
    DigKind kind = DigKind::Minerals;
    Int32 fossilSpecies = 0;
    Bool cleared = false;
    Float revealTimer = 0.0f;  // > 0 while visible after a scan
    Bool sensed = false;       // the field child is pointing at it
    render::Model marker;
    render::Model mound;
};

struct VoidPack
{
    Int32 id = 0;
    FVec3 home;
    FVec3 position;
    FVec3 wanderTarget;
    Float yaw = 0.0f;
    Float wanderTimer = 0.0f;
    Float respawnTimer = 0.0f;
    Bool alive = true;
    std::vector<Int32> enemies;  // species of each member
    render::Model model;
};

class World
{
  public:
    void Build(ecs::Scene *scene, const GameState &state);
    void Update(const Float elapsed, const FVec3 &player_position, const Bool packs_active);

    // Slides a circle of radius from 'from' to 'to' around obstacles and the map edge.
    [[nodiscard]]
    FVec3 Move(const FVec3 &from, const FVec3 &to, const Float radius) const;

    // Starts a scan pulse at a position, revealing nearby dig sites. Returns sites revealed.
    Int32 Scan(const FVec3 &origin, Effects &effects);
    void ClearDigSite(const Int32 id);
    void SetPortalClosed(const Bool closed);
    void DefeatPack(const Int32 id);
    // Re-syncs dig sites, packs and portal with a freshly loaded or new game.
    void ResetFromState(const GameState &state);

    std::vector<DigSite> digSites;
    std::vector<VoidPack> packs;
    FVec3 labTerminal{0.0f, 0.0f, -10.0f};
    FVec3 portalPosition{0.0f, 0.0f, 58.0f};
    Bool portalClosed = false;
    Float mapRadius = 74.0f;

  private:
    void AddStatic(
        const render::Shape shape, const render::MaterialDesc &material, const FVec3 &position,
        const FVec3 &scale, const Float yaw = 0.0f, const Float pitch = 0.0f, const Float roll = 0.0f
    );
    void BuildGround();
    void BuildEdge();
    void BuildLab();
    void BuildPortal();
    void BuildFlora();
    void BuildSky();
    void BuildDigSites(const GameState &state);
    void BuildPacks();
    [[nodiscard]]
    Bool IsAreaFree(const FVec3 &position, const Float radius) const;
    void UpdateMarker(DigSite &site, const Float elapsed);

    ecs::Scene *scene = nullptr;
    std::vector<Obstacle> obstacles;
    std::vector<render::Model> statics;
    render::Model portalCore;
    render::Model portalRing;
    std::vector<render::Model> portalShards;
    std::mt19937 random{20261212};
    Float time = 0.0f;
};

// Battles take place inside a ring of this radius around where they start.
constexpr Float ARENA_RADIUS = 16.0f;
} // namespace dynamon
