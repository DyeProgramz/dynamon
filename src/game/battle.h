#pragma once
#include "game/common.h"
#include "game/data.h"
#include "game/state.h"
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
class World;

enum class FighterKind
{
    Ranger,
    Partner,
    Enemy
};

enum class FighterState
{
    Idle,
    Dash,     // partner rushing a target
    Recover,
    Return,   // partner going back to formation
    Surge,    // partner performing the combined attack
    Windup,   // enemy telegraphing
    Charge,   // enemy rushing in a line
    Summon,
    KO
};

struct Fighter
{
    FighterKind kind = FighterKind::Enemy;
    Int32 species = 0;
    Int32 creatureIndex = -1;  // partners only
    Int32 slot = 0;            // partners: 0 left, 1 right
    render::Model model;
    render::Model telegraph;
    FVec3 position;
    Float yaw = 0.0f;
    Float hp = 1.0f;
    Float maxHp = 1.0f;
    Float atk = 1.0f;
    Float def = 1.0f;
    Element element = Element::Void;
    Float speed = 4.0f;
    Float radius = 0.8f;
    FighterState state = FighterState::Idle;
    Float stateTimer = 0.0f;
    Float cooldown = 0.0f;
    Float charge = 0.0f;
    Bool charging = false;
    Bool chargedAttack = false;
    Bool hasHit = false;
    Float invulnerable = 0.0f;
    Float retarget = 0.0f;
    Float summonTimer = 8.0f;
    Int32 target = -1;
    FVec3 dashDirection;
    Bool isBoss = false;
    Bool alive = true;
    Float koTimer = 0.0f;
};

struct BattleSetup
{
    std::vector<std::vector<Int32>> waves;  // enemy species per wave
    Bool isPortal = false;
    Int32 packId = -1;
    FVec3 center;
};

enum class BattleOutcome
{
    Ongoing,
    Victory,
    Defeat
};

struct BattleRewards
{
    Int32 xp = 0;
    std::vector<Int32> minerals;
    std::vector<std::string> lines;
};

class Battle
{
  public:
    void Start(
        ecs::Scene *scene, GameState *state, World *world, Effects *effects,
        render::Model *ranger_model, const BattleSetup &setup, const FVec3 &ranger_position,
        const Float camera_yaw
    );
    BattleOutcome Update(const Float elapsed, CameraView &camera);
    void DrawHud(const CameraView &camera);
    // Applies rewards to the game state and tears the battle down.
    BattleRewards Finish(const BattleOutcome outcome);
    [[nodiscard]]
    Bool IsActive() const
    {
        return active;
    }
    [[nodiscard]]
    const BattleSetup &GetSetup() const
    {
        return setup;
    }
    [[nodiscard]]
    FVec3 GetRangerPosition() const;

  private:
    Int32 AddFighter(const FighterKind kind, const Int32 species, const FVec3 &position);
    void AddPartner(const Int32 creature_index, const Int32 slot);
    void SpawnWave(const Int32 wave);
    void UpdateRanger(const Float elapsed);
    void UpdatePartner(Fighter &fighter, const Int32 index, const Float elapsed);
    void UpdateEnemy(Fighter &fighter, const Int32 index, const Float elapsed);
    void UpdateTargetLock();
    void StartSurge();
    void SwapPartner(const Int32 slot);
    void Damage(Fighter &attacker, Fighter &defender, const Float power);
    void ApplyHit(Fighter &defender, const Float amount, const FVec3 &color);
    void MoveFighter(Fighter &fighter, const FVec3 &target_position, const Float speed, const Float elapsed);
    void KeepApart();
    void DrawBar(const FVec2 &position, const FVec2 &size, const Float fraction, const FVec3 &color, const char *label);
    [[nodiscard]]
    FVec3 FormationSpot(const Int32 slot) const;
    [[nodiscard]]
    Int32 FindNearestEnemy(const FVec3 &position) const;
    [[nodiscard]]
    Int32 FindNearestPlayerSide(const FVec3 &position) const;
    [[nodiscard]]
    Int32 CountAliveEnemies() const;
    [[nodiscard]]
    Int32 GetPartnerIndex(const Int32 slot) const;
    [[nodiscard]]
    std::vector<Int32> GetReserves() const;
    void Pop(const FVec3 &position, const std::string &text, const FVec3 &color, const Float size = 1.0f);

    ecs::Scene *scene = nullptr;
    GameState *state = nullptr;
    World *world = nullptr;
    Effects *effects = nullptr;
    render::Model *rangerModel = nullptr;
    BattleSetup setup;
    std::vector<Fighter> fighters;  // index 0 is the ranger
    std::vector<FloatingText> texts;
    render::Model arenaRing;
    render::Model lockMarker;
    std::mt19937 random{777};
    Bool active = false;
    Int32 wave = 0;
    Float waveDelay = 0.0f;
    Float bannerTimer = 0.0f;
    std::string banner;
    Float surge = 0.0f;  // 0..100
    Int32 lockedTarget = -1;
    Float cameraYaw = 0.0f;
    Float time = 0.0f;
    Float endTimer = 0.0f;
    Float swapCooldown = 0.0f;
    Float shake = 0.0f;
    BattleOutcome pendingOutcome = BattleOutcome::Ongoing;
    Int32 xpPool = 0;
    std::vector<Int32> partnersUsed;
    std::vector<FVec3> pendingSummons;  // spawned after the fighter loop
};
} // namespace dynamon
