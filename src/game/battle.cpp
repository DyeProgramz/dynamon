#include "game/battle.h"

#include "game/input.h"
#include "game/visuals.h"
#include "game/world.h"
#include "math/evogine_math.h"
#include "render/imgui_layer.h"

#include "compiled/warning_off.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "compiled/warning_on.h"

namespace dynamon
{
namespace
{
using input::Key;

constexpr Float RANGER_SPEED = 7.0f;
constexpr Float RANGER_HP = 120.0f;
constexpr Float CHARGE_TIME = 0.7f;
constexpr Float SURGE_RADIUS = 7.5f;

ImU32 ToColor(const FVec3 &c, const Float alpha = 1.0f)
{
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, alpha));
}

Int32 EnemyXp(const Int32 species)
{
    switch (static_cast<SpeciesId>(species))
    {
    case SpeciesId::Gloomite:
        return 12;
    case SpeciesId::Shardfang:
        return 22;
    case SpeciesId::Riftmaw:
        return 140;
    default:
        return 10;
    }
}

FVec3 Forward(const Float yaw)
{
    return FVec3{std::sin(yaw), 0.0f, std::cos(yaw)};
}
} // namespace

Int32 Battle::AddFighter(const FighterKind kind, const Int32 species, const FVec3 &position)
{
    Fighter fighter;
    fighter.kind = kind;
    fighter.species = species;
    fighter.position = position;
    const SpeciesInfo &info = GetSpecies(species);
    fighter.element = info.element;
    fighter.speed = info.speed;
    fighter.radius = 0.55f * info.size + 0.2f;
    if (kind != FighterKind::Ranger)
    {
        fighter.model.Create(scene);
        BuildCreatureModel(fighter.model, species);
        fighter.model.position = position;
    }
    if (kind == FighterKind::Enemy)
    {
        fighter.maxHp = static_cast<Float>(info.baseHp);
        fighter.atk = static_cast<Float>(info.baseAtk);
        fighter.def = static_cast<Float>(info.baseDef);
        fighter.isBoss = species == static_cast<Int32>(SpeciesId::Riftmaw);
        fighter.telegraph.Create(scene);
        fighter.telegraph.AddPart(
            render::Shape::Ring, render::MaterialDesc{FVec3{1.0f, 0.15f, 0.2f}, 3.5f, 0.4f, 0.0f},
            FVec3{0.0f, 0.12f, 0.0f}, FVec3{1.0f, 1.0f, 1.0f}
        );
        fighter.telegraph.visible = false;
        fighter.telegraph.Apply();
        fighter.cooldown = RandomRange(random, 0.5f, 1.5f);
        fighter.yaw = YawTowards(position, setup.center);
    }
    fighter.hp = fighter.maxHp;
    fighters.push_back(std::move(fighter));
    return static_cast<Int32>(fighters.size()) - 1;
}

void Battle::AddPartner(const Int32 creature_index, const Int32 slot)
{
    const Creature &creature = state->creatures[static_cast<size_t>(creature_index)];
    const Int32 index = AddFighter(FighterKind::Partner, creature.species, FormationSpot(slot));
    Fighter &fighter = fighters[static_cast<size_t>(index)];
    fighter.creatureIndex = creature_index;
    fighter.slot = slot;
    fighter.maxHp = static_cast<Float>(GetMaxHp(creature));
    fighter.hp = static_cast<Float>(std::max(1, creature.hp > 0 ? creature.hp : GetMaxHp(creature)));
    fighter.hp = std::min(fighter.hp, fighter.maxHp);
    fighter.atk = static_cast<Float>(GetAtk(creature));
    fighter.def = static_cast<Float>(GetDef(creature));
    fighter.yaw = fighters[0].yaw;
    effects->Burst(fighter.position + FVec3{0.0f, 1.0f, 0.0f}, GetElementColor(fighter.element), 10, 1.0f);
    if (std::find(partnersUsed.begin(), partnersUsed.end(), creature_index) == partnersUsed.end())
    {
        partnersUsed.push_back(creature_index);
    }
}

void Battle::Start(
    ecs::Scene *target_scene, GameState *game_state, World *field_world, Effects *effect_system,
    render::Model *ranger_model, const BattleSetup &battle_setup, const FVec3 &ranger_position,
    const Float camera_yaw
)
{
    scene = target_scene;
    state = game_state;
    world = field_world;
    effects = effect_system;
    rangerModel = ranger_model;
    setup = battle_setup;
    fighters.clear();
    fighters.reserve(32);
    texts.clear();
    partnersUsed.clear();
    pendingSummons.clear();
    active = true;
    wave = 0;
    waveDelay = 0.0f;
    surge = 0.0f;
    lockedTarget = -1;
    cameraYaw = camera_yaw;
    time = 0.0f;
    endTimer = 0.0f;
    swapCooldown = 0.0f;
    pendingOutcome = BattleOutcome::Ongoing;
    xpPool = 0;

    // ranger
    Fighter ranger;
    ranger.kind = FighterKind::Ranger;
    ranger.position = ranger_position;
    ranger.yaw = YawTowards(ranger_position, setup.center);
    if (Distance2D(ranger_position, setup.center) < 1.0f)
    {
        ranger.yaw = camera_yaw;
    }
    ranger.maxHp = RANGER_HP + static_cast<Float>(state->battlesWon) * 4.0f;
    ranger.hp = ranger.maxHp;
    ranger.radius = 0.5f;
    ranger.element = Element::Void;
    fighters.push_back(std::move(ranger));

    if (state->partnerLeft >= 0)
    {
        AddPartner(state->partnerLeft, 0);
    }
    if (state->partnerRight >= 0)
    {
        AddPartner(state->partnerRight, 1);
    }

    arenaRing.Create(scene);
    arenaRing.AddPart(
        render::Shape::ThinRing, render::MaterialDesc{FVec3{0.85f, 0.3f, 1.0f}, 2.5f, 0.4f, 0.0f},
        FVec3{0.0f, 0.01f, 0.0f}, FVec3{1.0f, 1.0f, 1.0f}
    );
    for (Int32 i = 0; i < 16; ++i)
    {
        const Float a = static_cast<Float>(i) / 16.0f * 2.0f * math::PI;
        arenaRing.AddPart(
            render::Shape::Cylinder, render::MaterialDesc{FVec3{0.85f, 0.3f, 1.0f}, 2.0f, 0.4f, 0.0f},
            FVec3{std::cos(a) * 0.5f, 0.035f, std::sin(a) * 0.5f}, FVec3{0.006f, 0.07f, 0.006f},
            render::Anim::Pulse, a, 1.5f
        );
    }
    arenaRing.position = setup.center;
    arenaRing.scale = ARENA_RADIUS * 2.0f;
    arenaRing.Apply();

    lockMarker.Create(scene);
    lockMarker.AddPart(
        render::Shape::Ring, render::MaterialDesc{FVec3{1.0f, 0.9f, 0.3f}, 3.0f, 0.4f, 0.0f},
        FVec3{0.0f, 0.1f, 0.0f}, FVec3{1.0f, 1.0f, 1.0f}, render::Anim::Pulse, 0.0f, 1.0f
    );
    lockMarker.AddPart(
        render::Shape::Cone, render::MaterialDesc{FVec3{1.0f, 0.9f, 0.3f}, 3.0f, 0.4f, 0.0f},
        FVec3{0.0f, 0.0f, 0.0f}, FVec3{0.35f, 0.5f, 0.35f}, render::EulerRotation(0.0f, math::PI, 0.0f),
        render::Anim::Bob, 0.0f, 3.0f
    );

    banner = setup.isPortal ? "RIFT BREACH" : "VOIDLING ENCOUNTER";
    bannerTimer = 2.0f;
    SpawnWave(0);
}

void Battle::SpawnWave(const Int32 wave_index)
{
    if (wave_index < 0 || wave_index >= static_cast<Int32>(setup.waves.size()))
    {
        return;
    }
    const std::vector<Int32> &wave_enemies = setup.waves[static_cast<size_t>(wave_index)];
    const Float base_angle = YawTowards(setup.center, fighters[0].position) + math::PI;
    for (size_t i = 0; i < wave_enemies.size(); ++i)
    {
        const Float a = base_angle + (static_cast<Float>(i) - (wave_enemies.size() - 1) * 0.5f) * 0.55f;
        const Float r = ARENA_RADIUS * 0.55f;
        const FVec3 p = setup.center + FVec3{std::sin(a) * r, 0.0f, std::cos(a) * r};
        const Int32 index = AddFighter(FighterKind::Enemy, wave_enemies[i], world->Move(p, p, 1.0f));
        Fighter &enemy = fighters[static_cast<size_t>(index)];
        effects->Burst(enemy.position + FVec3{0.0f, 1.0f, 0.0f}, FVec3{0.9f, 0.2f, 0.85f}, 12, 1.2f);
    }
    if (setup.waves.size() > 1)
    {
        banner = "WAVE " + std::to_string(wave_index + 1) + " / " + std::to_string(setup.waves.size());
        if (wave_index == static_cast<Int32>(setup.waves.size()) - 1 && setup.isPortal)
        {
            banner = "THE RIFT GUARDIAN EMERGES";
        }
        bannerTimer = 2.0f;
    }
}

FVec3 Battle::GetRangerPosition() const
{
    return fighters.empty() ? setup.center : fighters[0].position;
}

FVec3 Battle::FormationSpot(const Int32 slot) const
{
    const Fighter &ranger = fighters[0];
    const Quat rotation = render::YawRotation(ranger.yaw);
    const FVec3 offset{slot == 0 ? -2.2f : 2.2f, 0.0f, -0.8f};
    return ranger.position + rotation * offset;
}

Int32 Battle::GetPartnerIndex(const Int32 slot) const
{
    for (size_t i = 0; i < fighters.size(); ++i)
    {
        if (fighters[i].kind == FighterKind::Partner && fighters[i].slot == slot)
        {
            return static_cast<Int32>(i);
        }
    }
    return -1;
}

std::vector<Int32> Battle::GetReserves() const
{
    std::vector<Int32> reserves;
    for (size_t i = 0; i < state->creatures.size(); ++i)
    {
        const Int32 index = static_cast<Int32>(i);
        if (!CanBattle(state->creatures[i]))
        {
            continue;
        }
        Bool in_battle = false;
        for (const Fighter &fighter : fighters)
        {
            if (fighter.kind == FighterKind::Partner && fighter.creatureIndex == index)
            {
                in_battle = true;
            }
        }
        if (!in_battle && state->creatures[i].hp > 0)
        {
            reserves.push_back(index);
        }
    }
    return reserves;
}

Int32 Battle::FindNearestEnemy(const FVec3 &position) const
{
    Int32 best = -1;
    Float best_distance = 1e9f;
    for (size_t i = 0; i < fighters.size(); ++i)
    {
        const Fighter &f = fighters[i];
        if (f.kind != FighterKind::Enemy || !f.alive)
        {
            continue;
        }
        const Float d = Distance2D(position, f.position);
        if (d < best_distance)
        {
            best_distance = d;
            best = static_cast<Int32>(i);
        }
    }
    return best;
}

Int32 Battle::FindNearestPlayerSide(const FVec3 &position) const
{
    Int32 best = -1;
    Float best_distance = 1e9f;
    for (size_t i = 0; i < fighters.size(); ++i)
    {
        const Fighter &f = fighters[i];
        if (f.kind == FighterKind::Enemy || !f.alive)
        {
            continue;
        }
        // enemies favour partners slightly, so the ranger is not always swarmed
        const Float d = Distance2D(position, f.position) + (f.kind == FighterKind::Ranger ? 1.5f : 0.0f);
        if (d < best_distance)
        {
            best_distance = d;
            best = static_cast<Int32>(i);
        }
    }
    return best;
}

Int32 Battle::CountAliveEnemies() const
{
    Int32 count = 0;
    for (const Fighter &f : fighters)
    {
        if (f.kind == FighterKind::Enemy && f.alive)
        {
            count += 1;
        }
    }
    return count;
}

void Battle::Pop(const FVec3 &position, const std::string &text, const FVec3 &color, const Float size)
{
    FloatingText floating;
    floating.position = position;
    floating.text = text;
    floating.color = color;
    floating.lifetime = 1.1f;
    floating.size = size;
    texts.push_back(floating);
}

void Battle::ApplyHit(Fighter &defender, const Float amount, const FVec3 &color)
{
    defender.hp = std::max(0.0f, defender.hp - amount);
    defender.model.squash = 1.0f;
    const Float height = defender.kind == FighterKind::Ranger ? 2.2f : 1.6f * GetSpecies(defender.species).size + 0.6f;
    Pop(defender.position + FVec3{0.0f, height, 0.0f}, std::to_string(static_cast<Int32>(std::ceil(amount))), color,
        defender.kind == FighterKind::Enemy ? 1.0f : 0.85f);
    if (defender.kind != FighterKind::Enemy)
    {
        surge = std::min(100.0f, surge + 3.0f);
        shake = std::max(shake, 0.25f);
    }
    if (defender.hp <= 0.0f && defender.alive)
    {
        defender.alive = false;
        defender.state = FighterState::KO;
        defender.koTimer = 0.0f;
        defender.telegraph.visible = false;
        defender.telegraph.Apply();
        effects->Burst(defender.position + FVec3{0.0f, 1.0f, 0.0f},
                       defender.kind == FighterKind::Enemy ? FVec3{0.9f, 0.2f, 0.85f} : FVec3{1.0f, 1.0f, 1.0f}, 18, 1.4f);
        if (defender.kind == FighterKind::Enemy)
        {
            xpPool += EnemyXp(defender.species);
        }
        else if (defender.kind == FighterKind::Partner)
        {
            Pop(defender.position + FVec3{0.0f, 2.6f, 0.0f}, std::string(GetSpecies(defender.species).name) + " is down!",
                FVec3{1.0f, 0.5f, 0.5f}, 1.1f);
        }
    }
}

void Battle::Damage(Fighter &attacker, Fighter &defender, const Float power)
{
    if (!defender.alive || defender.invulnerable > 0.0f)
    {
        return;
    }
    const Float multiplier = GetElementMultiplier(attacker.element, defender.element);
    const Float mitigated = attacker.atk * power * (30.0f / (30.0f + defender.def));
    const Float amount = std::max(1.0f, mitigated * multiplier * RandomRange(random, 0.9f, 1.1f));
    FVec3 color{1.0f, 1.0f, 1.0f};
    if (defender.kind != FighterKind::Enemy)
    {
        color = FVec3{1.0f, 0.4f, 0.4f};
    }
    else if (multiplier > 1.01f)
    {
        color = FVec3{1.0f, 0.85f, 0.2f};
    }
    else if (multiplier < 0.99f)
    {
        color = FVec3{0.6f, 0.6f, 0.7f};
    }
    ApplyHit(defender, amount, color);
    if (multiplier > 1.01f && defender.kind == FighterKind::Enemy)
    {
        Pop(defender.position + FVec3{0.0f, 2.8f, 0.0f}, "Super effective!", FVec3{1.0f, 0.85f, 0.2f}, 0.8f);
    }
    if (attacker.kind == FighterKind::Partner)
    {
        surge = std::min(100.0f, surge + (attacker.chargedAttack ? 8.0f : 4.5f));
    }
    const FVec3 spark_color = attacker.kind == FighterKind::Enemy ? FVec3{0.95f, 0.25f, 0.8f} : GetElementColor(attacker.element);
    effects->Burst(defender.position + FVec3{0.0f, 1.0f, 0.0f}, spark_color, attacker.chargedAttack ? 14 : 7,
                   attacker.chargedAttack ? 1.4f : 0.9f);
}

void Battle::MoveFighter(Fighter &fighter, const FVec3 &target_position, const Float speed, const Float elapsed)
{
    const FVec3 delta = Flat(target_position - fighter.position);
    const Float length = math::GetLength(delta);
    if (length < 0.05f)
    {
        fighter.model.moving = std::max(0.0f, fighter.model.moving - elapsed * 5.0f);
        return;
    }
    const FVec3 step = delta * (std::min(length, speed * elapsed) / length);
    FVec3 next = world->Move(fighter.position, fighter.position + step, fighter.radius * 0.6f);
    const FVec3 from_center = Flat(next - setup.center);
    const Float distance = math::GetLength(from_center);
    const Float limit = ARENA_RADIUS - fighter.radius;
    if (distance > limit)
    {
        next = setup.center + from_center * (limit / distance);
    }
    fighter.position = FVec3{next.x, 0.0f, next.z};
    fighter.yaw = ApproachAngle(fighter.yaw, std::atan2(delta.x, delta.z), 10.0f * elapsed);
    fighter.model.moving = std::min(1.0f, fighter.model.moving + elapsed * 6.0f);
    fighter.model.walkCycle += elapsed * speed * 2.2f;
}

void Battle::KeepApart()
{
    for (size_t i = 0; i < fighters.size(); ++i)
    {
        for (size_t j = i + 1; j < fighters.size(); ++j)
        {
            Fighter &a = fighters[i];
            Fighter &b = fighters[j];
            if (!a.alive || !b.alive || a.state == FighterState::Dash || b.state == FighterState::Dash ||
                a.state == FighterState::Charge || b.state == FighterState::Charge)
            {
                continue;
            }
            const FVec3 delta = Flat(b.position - a.position);
            const Float d = math::GetLength(delta);
            const Float min_d = (a.radius + b.radius) * 0.9f;
            if (d < min_d && d > 0.0001f)
            {
                const FVec3 push = delta * ((min_d - d) * 0.5f / d);
                if (a.kind != FighterKind::Ranger)
                {
                    a.position = a.position - push;
                }
                if (b.kind != FighterKind::Ranger)
                {
                    b.position = b.position + push;
                }
            }
        }
    }
}

void Battle::UpdateTargetLock()
{
    if (input::WasPressed(Key::Tab))
    {
        // cycle to the next living enemy
        const Int32 count = static_cast<Int32>(fighters.size());
        for (Int32 step = 1; step <= count; ++step)
        {
            const Int32 index = (std::max(lockedTarget, 0) + step) % count;
            if (fighters[static_cast<size_t>(index)].kind == FighterKind::Enemy &&
                fighters[static_cast<size_t>(index)].alive)
            {
                lockedTarget = index;
                break;
            }
        }
    }
    if (lockedTarget < 0 || lockedTarget >= static_cast<Int32>(fighters.size()) ||
        !fighters[static_cast<size_t>(lockedTarget)].alive)
    {
        lockedTarget = FindNearestEnemy(fighters[0].position + Forward(fighters[0].yaw) * 3.0f);
    }
    if (lockedTarget >= 0)
    {
        const Fighter &target = fighters[static_cast<size_t>(lockedTarget)];
        lockMarker.visible = true;
        lockMarker.position = target.position + FVec3{0.0f, 0.0f, 0.0f};
        lockMarker.scale = target.radius * 2.6f;
        lockMarker.time = time;
        lockMarker.Apply();
    }
    else
    {
        lockMarker.visible = false;
        lockMarker.Apply();
    }
}

void Battle::UpdateRanger(const Float elapsed)
{
    Fighter &ranger = fighters[0];
    ranger.invulnerable = std::max(0.0f, ranger.invulnerable - elapsed);
    ranger.cooldown = std::max(0.0f, ranger.cooldown - elapsed);
    if (!ranger.alive)
    {
        return;
    }
    FVec3 move{0.0f, 0.0f, 0.0f};
    const FVec3 forward = Forward(cameraYaw);
    const FVec3 right{forward.z, 0.0f, -forward.x};
    if (input::IsDown(Key::W) || input::IsDown(Key::Up))
    {
        move += forward;
    }
    if (input::IsDown(Key::S) || input::IsDown(Key::Down))
    {
        move -= forward;
    }
    if (input::IsDown(Key::D) || input::IsDown(Key::Right))
    {
        move += right;
    }
    if (input::IsDown(Key::A) || input::IsDown(Key::Left))
    {
        move -= right;
    }
    const Float length = math::GetLength(move);
    FVec3 direction = length > 0.01f ? move / length : FVec3{0.0f, 0.0f, 0.0f};

    if ((input::WasPressed(Key::Space) || input::WasPressed(Key::LShift)) && ranger.cooldown <= 0.0f)
    {
        ranger.state = FighterState::Dash;
        ranger.stateTimer = 0.2f;
        ranger.invulnerable = 0.35f;
        ranger.cooldown = 0.7f;
        ranger.dashDirection = length > 0.01f ? direction : Forward(ranger.yaw);
        effects->Spawn(ranger.position + FVec3{0.0f, 0.9f, 0.0f}, FVec3{0.3f, 0.95f, 1.0f}, 0.6f, 0.05f, 0.3f);
    }
    if (ranger.state == FighterState::Dash)
    {
        ranger.stateTimer -= elapsed;
        MoveFighter(ranger, ranger.position + ranger.dashDirection * 2.0f, 17.0f, elapsed);
        if (ranger.stateTimer <= 0.0f)
        {
            ranger.state = FighterState::Idle;
        }
    }
    else if (length > 0.01f)
    {
        MoveFighter(ranger, ranger.position + direction * 2.0f, RANGER_SPEED, elapsed);
    }
    else
    {
        ranger.model.moving = std::max(0.0f, ranger.model.moving - elapsed * 5.0f);
        // face the locked target while standing still
        if (lockedTarget >= 0)
        {
            ranger.yaw = ApproachAngle(ranger.yaw, YawTowards(ranger.position, fighters[static_cast<size_t>(lockedTarget)].position), 6.0f * elapsed);
        }
    }
}

void Battle::UpdatePartner(Fighter &fighter, const Int32 index, const Float elapsed)
{
    (void)index;
    fighter.cooldown = std::max(0.0f, fighter.cooldown - elapsed);
    fighter.invulnerable = std::max(0.0f, fighter.invulnerable - elapsed);
    const Key key = fighter.slot == 0 ? Key::J : Key::K;
    const Bool can_act = fighter.alive && (fighter.state == FighterState::Idle || fighter.state == FighterState::Return) &&
                         fighter.cooldown <= 0.0f;

    if (fighter.alive && input::WasPressed(key) && can_act)
    {
        fighter.charging = true;
        fighter.charge = 0.0f;
    }
    if (fighter.charging)
    {
        fighter.charge += elapsed;
        if (fighter.charge >= CHARGE_TIME && std::fmod(fighter.charge, 0.18f) < elapsed)
        {
            effects->Spawn(fighter.position + FVec3{0.0f, 0.2f, 0.0f}, GetElementColor(fighter.element), fighter.radius * 3.0f,
                           fighter.radius * 0.8f, 0.25f, render::Shape::Ring);
        }
        if (!input::IsDown(key) || !fighter.alive)
        {
            fighter.charging = false;
            if (fighter.alive && lockedTarget >= 0)
            {
                fighter.chargedAttack = fighter.charge >= CHARGE_TIME;
                fighter.state = FighterState::Dash;
                fighter.stateTimer = 1.4f;
                fighter.target = lockedTarget;
                fighter.hasHit = false;
            }
        }
    }

    switch (fighter.state)
    {
    case FighterState::Idle:
    case FighterState::Return:
    {
        const FVec3 spot = FormationSpot(fighter.slot);
        const Float distance = Distance2D(spot, fighter.position);
        if (distance > 0.3f)
        {
            MoveFighter(fighter, spot, fighter.speed * (distance > 4.0f ? 1.6f : 1.0f), elapsed);
        }
        else
        {
            fighter.model.moving = std::max(0.0f, fighter.model.moving - elapsed * 5.0f);
            fighter.state = FighterState::Idle;
            if (lockedTarget >= 0)
            {
                fighter.yaw = ApproachAngle(fighter.yaw, YawTowards(fighter.position, fighters[static_cast<size_t>(lockedTarget)].position), 5.0f * elapsed);
            }
        }
        break;
    }
    case FighterState::Dash:
    {
        fighter.stateTimer -= elapsed;
        if (fighter.target < 0 || !fighters[static_cast<size_t>(fighter.target)].alive)
        {
            fighter.target = lockedTarget;
        }
        if (fighter.target < 0 || fighter.stateTimer <= 0.0f)
        {
            fighter.state = FighterState::Return;
            fighter.chargedAttack = false;
            break;
        }
        Fighter &target = fighters[static_cast<size_t>(fighter.target)];
        const Float reach = fighter.radius + target.radius + 0.4f;
        if (Distance2D(fighter.position, target.position) > reach)
        {
            MoveFighter(fighter, target.position, fighter.speed * 2.6f, elapsed);
        }
        else
        {
            fighter.yaw = YawTowards(fighter.position, target.position);
            if (fighter.chargedAttack)
            {
                const FVec3 center = target.position;
                for (Fighter &other : fighters)
                {
                    if (other.kind == FighterKind::Enemy && other.alive && Distance2D(other.position, center) < 3.5f + other.radius)
                    {
                        Damage(fighter, other, 2.3f);
                    }
                }
                effects->Spawn(center + FVec3{0.0f, 0.3f, 0.0f}, GetElementColor(fighter.element), 1.0f, 8.0f, 0.4f, render::Shape::ThinRing);
                shake = std::max(shake, 0.35f);
            }
            else
            {
                Damage(fighter, target, 1.0f);
            }
            fighter.model.squash = -0.6f;
            fighter.state = FighterState::Recover;
            fighter.stateTimer = fighter.chargedAttack ? 0.45f : 0.25f;
            fighter.cooldown = fighter.chargedAttack ? 0.9f : 0.45f;
            fighter.chargedAttack = false;
        }
        break;
    }
    case FighterState::Recover:
        fighter.stateTimer -= elapsed;
        fighter.model.moving = std::max(0.0f, fighter.model.moving - elapsed * 5.0f);
        if (fighter.stateTimer <= 0.0f)
        {
            fighter.state = FighterState::Return;
        }
        break;
    case FighterState::Surge:
    {
        fighter.stateTimer -= elapsed;
        const FVec3 goal = fighter.dashDirection;  // holds the surge center
        const FVec3 offset{fighter.slot == 0 ? -1.4f : 1.4f, 0.0f, 0.0f};
        MoveFighter(fighter, goal + offset, fighter.speed * 3.0f, elapsed);
        fighter.model.position.y = 0.0f;
        if (fighter.stateTimer <= 0.0f)
        {
            fighter.state = FighterState::Return;
        }
        break;
    }
    case FighterState::KO:
        fighter.koTimer += elapsed;
        fighter.model.pitch = std::min(1.4f, fighter.koTimer * 4.0f);
        if (fighter.koTimer > 1.2f)
        {
            fighter.model.visible = false;
        }
        break;
    default:
        break;
    }
}

void Battle::UpdateEnemy(Fighter &fighter, const Int32 index, const Float elapsed)
{
    (void)index;
    fighter.cooldown = std::max(0.0f, fighter.cooldown - elapsed);
    fighter.retarget -= elapsed;
    if (!fighter.alive)
    {
        fighter.koTimer += elapsed;
        fighter.model.scale = std::max(0.0f, GetSpecies(fighter.species).size * (1.0f - fighter.koTimer * 2.5f));
        if (fighter.koTimer > 0.4f)
        {
            fighter.model.visible = false;
        }
        return;
    }
    if (fighter.retarget <= 0.0f || fighter.target < 0 || !fighters[static_cast<size_t>(fighter.target)].alive)
    {
        fighter.target = FindNearestPlayerSide(fighter.position);
        fighter.retarget = RandomRange(random, 1.5f, 3.0f);
    }
    if (fighter.target < 0)
    {
        return;
    }
    Fighter &target = fighters[static_cast<size_t>(fighter.target)];
    const Float distance = Distance2D(fighter.position, target.position);
    const SpeciesId kind = static_cast<SpeciesId>(fighter.species);
    const Float reach = fighter.radius + target.radius + (fighter.isBoss ? 0.6f : 0.35f);

    // the boss calls in Gloomites
    if (fighter.isBoss && fighter.state == FighterState::Idle)
    {
        fighter.summonTimer -= elapsed;
        Int32 minions = CountAliveEnemies() - 1;
        if (fighter.summonTimer <= 0.0f && minions < 3)
        {
            fighter.state = FighterState::Summon;
            fighter.stateTimer = 1.0f;
            fighter.summonTimer = 13.0f;
            Pop(fighter.position + FVec3{0.0f, 4.5f, 0.0f}, "Riftmaw calls for aid!", FVec3{0.95f, 0.3f, 0.85f}, 1.0f);
        }
    }

    switch (fighter.state)
    {
    case FighterState::Idle:
    {
        if (kind == SpeciesId::Shardfang && distance < 9.0f && distance > 3.0f && fighter.cooldown <= 0.0f)
        {
            fighter.state = FighterState::Windup;
            fighter.stateTimer = 0.8f;
            fighter.hasHit = false;
            fighter.chargedAttack = true;  // marks a line charge
            break;
        }
        if (distance > reach)
        {
            MoveFighter(fighter, target.position, fighter.speed * (fighter.isBoss ? 1.0f : 0.8f), elapsed);
        }
        else if (fighter.cooldown <= 0.0f)
        {
            fighter.state = FighterState::Windup;
            fighter.stateTimer = fighter.isBoss ? 1.2f : 0.55f;
            fighter.chargedAttack = false;
        }
        else
        {
            fighter.model.moving = std::max(0.0f, fighter.model.moving - elapsed * 5.0f);
            fighter.yaw = ApproachAngle(fighter.yaw, YawTowards(fighter.position, target.position), 6.0f * elapsed);
        }
        break;
    }
    case FighterState::Windup:
    {
        fighter.stateTimer -= elapsed;
        fighter.model.moving = 0.0f;
        fighter.yaw = ApproachAngle(fighter.yaw, YawTowards(fighter.position, target.position), 4.0f * elapsed);
        const Float total = fighter.isBoss ? 1.2f : (fighter.chargedAttack ? 0.8f : 0.55f);
        const Float progress = 1.0f - std::max(0.0f, fighter.stateTimer) / total;
        fighter.model.squash = -0.25f * progress;
        fighter.telegraph.visible = true;
        fighter.telegraph.position = fighter.position;
        const Float area = fighter.isBoss ? 5.5f : fighter.radius + 1.2f;
        fighter.telegraph.scale = area * 2.0f * (0.3f + 0.7f * progress);
        fighter.telegraph.Apply();
        if (fighter.stateTimer <= 0.0f)
        {
            fighter.telegraph.visible = false;
            fighter.telegraph.Apply();
            if (fighter.chargedAttack)
            {
                fighter.state = FighterState::Charge;
                fighter.stateTimer = 0.6f;
                fighter.dashDirection = Forward(fighter.yaw);
            }
            else if (fighter.isBoss)
            {
                // ground slam
                for (Fighter &other : fighters)
                {
                    if (other.kind != FighterKind::Enemy && other.alive && Distance2D(other.position, fighter.position) < 5.5f + other.radius)
                    {
                        Damage(fighter, other, 1.6f);
                    }
                }
                effects->Spawn(fighter.position + FVec3{0.0f, 0.3f, 0.0f}, FVec3{0.95f, 0.2f, 0.7f}, 1.0f, 12.0f, 0.5f, render::Shape::ThinRing);
                effects->Burst(fighter.position + FVec3{0.0f, 0.5f, 0.0f}, FVec3{0.6f, 0.2f, 0.8f}, 16, 1.6f);
                shake = 0.6f;
                fighter.state = FighterState::Recover;
                fighter.stateTimer = 1.3f;
                fighter.cooldown = 1.5f;
            }
            else
            {
                if (distance < reach + 0.9f)
                {
                    Damage(fighter, target, 1.0f);
                }
                fighter.model.squash = -0.5f;
                fighter.state = FighterState::Recover;
                fighter.stateTimer = 0.6f;
                fighter.cooldown = RandomRange(random, 0.9f, 1.6f);
            }
        }
        break;
    }
    case FighterState::Charge:
    {
        fighter.stateTimer -= elapsed;
        MoveFighter(fighter, fighter.position + fighter.dashDirection * 3.0f, 15.0f, elapsed);
        if (!fighter.hasHit)
        {
            for (Fighter &other : fighters)
            {
                if (other.kind != FighterKind::Enemy && other.alive &&
                    Distance2D(other.position, fighter.position) < fighter.radius + other.radius + 0.2f)
                {
                    Damage(fighter, other, 1.5f);
                    fighter.hasHit = true;
                    break;
                }
            }
        }
        if (fighter.stateTimer <= 0.0f)
        {
            fighter.state = FighterState::Recover;
            fighter.stateTimer = 1.0f;
            fighter.cooldown = 2.5f;
            fighter.chargedAttack = false;
        }
        break;
    }
    case FighterState::Summon:
        fighter.stateTimer -= elapsed;
        fighter.model.squash = 0.2f;
        if (fighter.stateTimer <= 0.0f)
        {
            for (Int32 i = 0; i < 2; ++i)
            {
                const Float a = RandomRange(random, 0.0f, 2.0f * math::PI);
                const FVec3 p = fighter.position + FVec3{std::cos(a) * 3.5f, 0.0f, std::sin(a) * 3.5f};
                pendingSummons.push_back(world->Move(p, p, 0.8f));
            }
            fighter.state = FighterState::Recover;
            fighter.stateTimer = 0.8f;
        }
        break;
    case FighterState::Recover:
        fighter.stateTimer -= elapsed;
        fighter.model.moving = std::max(0.0f, fighter.model.moving - elapsed * 5.0f);
        if (fighter.stateTimer <= 0.0f)
        {
            fighter.state = FighterState::Idle;
        }
        break;
    default:
        fighter.state = FighterState::Idle;
        break;
    }
}

void Battle::StartSurge()
{
    if (surge < 100.0f || lockedTarget < 0)
    {
        return;
    }
    Int32 participants = 0;
    for (Fighter &fighter : fighters)
    {
        if (fighter.kind == FighterKind::Partner && fighter.alive)
        {
            participants += 1;
        }
    }
    if (participants == 0)
    {
        return;
    }
    surge = 0.0f;
    const FVec3 center = fighters[static_cast<size_t>(lockedTarget)].position;
    for (Fighter &fighter : fighters)
    {
        if (fighter.kind == FighterKind::Partner && fighter.alive)
        {
            fighter.state = FighterState::Surge;
            fighter.stateTimer = 0.6f;
            fighter.charging = false;
            fighter.dashDirection = center;
        }
    }
    banner = participants > 1 ? "TWIN SURGE!" : "SURGE!";
    bannerTimer = 1.2f;
    shake = 0.8f;
    // damage resolves immediately; partners rush in for the visuals
    for (Fighter &partner : fighters)
    {
        if (partner.kind != FighterKind::Partner || !partner.alive)
        {
            continue;
        }
        partner.chargedAttack = true;
        for (Fighter &enemy : fighters)
        {
            if (enemy.kind == FighterKind::Enemy && enemy.alive && Distance2D(enemy.position, center) < SURGE_RADIUS + enemy.radius)
            {
                Damage(partner, enemy, participants > 1 ? 2.4f : 3.0f);
            }
        }
        partner.chargedAttack = false;
        const FVec3 color = GetElementColor(partner.element);
        effects->Spawn(center + FVec3{0.0f, 0.5f, 0.0f}, color, 1.0f, SURGE_RADIUS * 2.2f, 0.7f, render::Shape::ThinRing);
        effects->Spawn(center + FVec3{0.0f, 1.5f, 0.0f}, color, 0.5f, 5.0f, 0.5f);
        effects->Burst(center + FVec3{0.0f, 1.0f, 0.0f}, color, 24, 2.0f);
    }
    surge = 0.0f;
}

void Battle::SwapPartner(const Int32 slot)
{
    if (swapCooldown > 0.0f)
    {
        return;
    }
    const std::vector<Int32> reserves = GetReserves();
    if (reserves.empty())
    {
        Pop(fighters[0].position + FVec3{0.0f, 2.6f, 0.0f}, "No reserve Dynamon", FVec3{0.8f, 0.8f, 0.8f}, 0.8f);
        swapCooldown = 0.5f;
        return;
    }
    const Int32 index = GetPartnerIndex(slot);
    if (index >= 0)
    {
        Fighter &old = fighters[static_cast<size_t>(index)];
        // remember its hp for the rest of the battle
        state->creatures[static_cast<size_t>(old.creatureIndex)].hp = static_cast<Int32>(std::ceil(old.hp));
        old.model.Destroy();
        old.telegraph.Destroy();
        fighters.erase(fighters.begin() + index);
        // fix indices pointing past the erased fighter
        for (Fighter &f : fighters)
        {
            if (f.target == index)
            {
                f.target = -1;
            }
            else if (f.target > index)
            {
                f.target -= 1;
            }
        }
        if (lockedTarget > index)
        {
            lockedTarget -= 1;
        }
    }
    const Int32 creature_index = reserves.front();
    if (slot == 0)
    {
        state->partnerLeft = creature_index;
    }
    else
    {
        state->partnerRight = creature_index;
    }
    AddPartner(creature_index, slot);
    Pop(fighters[0].position + FVec3{0.0f, 2.6f, 0.0f},
        std::string("Go, ") + GetSpecies(state->creatures[static_cast<size_t>(creature_index)].species).name + "!",
        FVec3{0.6f, 1.0f, 0.8f}, 1.0f);
    swapCooldown = 3.0f;
}

BattleOutcome Battle::Update(const Float elapsed, CameraView &camera)
{
    if (!active)
    {
        return BattleOutcome::Ongoing;
    }
    time += elapsed;
    bannerTimer = std::max(0.0f, bannerTimer - elapsed);
    swapCooldown = std::max(0.0f, swapCooldown - elapsed);
    shake = std::max(0.0f, shake - elapsed * 1.5f);

    if (pendingOutcome == BattleOutcome::Ongoing)
    {
        UpdateTargetLock();
        UpdateRanger(elapsed);
        if (input::WasPressed(Key::L))
        {
            StartSurge();
        }
        if (input::WasPressed(Key::Q))
        {
            SwapPartner(0);
        }
        if (input::WasPressed(Key::E))
        {
            SwapPartner(1);
        }
        for (size_t i = 1; i < fighters.size(); ++i)
        {
            Fighter &fighter = fighters[i];
            if (fighter.kind == FighterKind::Partner)
            {
                UpdatePartner(fighter, static_cast<Int32>(i), elapsed);
            }
            else
            {
                UpdateEnemy(fighter, static_cast<Int32>(i), elapsed);
            }
        }
        for (const FVec3 &p : pendingSummons)
        {
            AddFighter(FighterKind::Enemy, static_cast<Int32>(SpeciesId::Gloomite), p);
            effects->Burst(p + FVec3{0.0f, 1.0f, 0.0f}, FVec3{0.9f, 0.2f, 0.85f}, 10, 1.0f);
        }
        pendingSummons.clear();
        KeepApart();

        // outcome checks
        Bool any_partner = false;
        for (const Fighter &f : fighters)
        {
            any_partner |= f.kind == FighterKind::Partner && f.alive;
        }
        if (!fighters[0].alive || fighters[0].hp <= 0.0f)
        {
            pendingOutcome = BattleOutcome::Defeat;
            banner = "RANGER DOWN";
            bannerTimer = 2.5f;
            endTimer = 2.5f;
        }
        else if (!any_partner && GetReserves().empty())
        {
            pendingOutcome = BattleOutcome::Defeat;
            banner = "ALL PARTNERS DOWN";
            bannerTimer = 2.5f;
            endTimer = 2.5f;
        }
        else if (!any_partner)
        {
            // bring in a reserve automatically
            SwapPartner(GetPartnerIndex(0) >= 0 ? 1 : 0);
        }
        if (pendingOutcome == BattleOutcome::Ongoing && CountAliveEnemies() == 0)
        {
            if (wave + 1 < static_cast<Int32>(setup.waves.size()))
            {
                waveDelay += elapsed;
                if (waveDelay > 1.5f)
                {
                    waveDelay = 0.0f;
                    wave += 1;
                    SpawnWave(wave);
                }
            }
            else
            {
                pendingOutcome = BattleOutcome::Victory;
                banner = setup.isPortal ? "RIFT SEALED!" : "VICTORY!";
                bannerTimer = 2.5f;
                endTimer = 2.2f;
            }
        }
    }
    else
    {
        // victory or defeat pose while the banner shows
        for (Fighter &fighter : fighters)
        {
            fighter.model.moving = std::max(0.0f, fighter.model.moving - elapsed * 4.0f);
            if (fighter.kind == FighterKind::Enemy && !fighter.alive)
            {
                UpdateEnemy(fighter, 0, elapsed);
            }
        }
        endTimer -= elapsed;
    }

    // apply visuals
    Fighter &ranger = fighters[0];
    rangerModel->position = ranger.position;
    rangerModel->yaw = ranger.yaw;
    rangerModel->moving = ranger.model.moving;
    rangerModel->walkCycle = ranger.model.walkCycle;
    rangerModel->time = time;
    rangerModel->squash = std::max(0.0f, ranger.model.squash);
    ranger.model.squash = std::max(0.0f, ranger.model.squash - elapsed * 5.0f);
    rangerModel->visible = ranger.invulnerable <= 0.0f || std::fmod(time, 0.1f) < 0.05f;
    rangerModel->Apply();
    for (size_t i = 1; i < fighters.size(); ++i)
    {
        Fighter &fighter = fighters[i];
        fighter.model.position = fighter.position;
        fighter.model.yaw = fighter.yaw;
        fighter.model.time = time;
        if (fighter.model.squash > 0.0f)
        {
            fighter.model.squash = std::max(0.0f, fighter.model.squash - elapsed * 5.0f);
        }
        else if (fighter.model.squash < 0.0f)
        {
            fighter.model.squash = std::min(0.0f, fighter.model.squash + elapsed * 3.0f);
        }
        fighter.model.Apply();
    }
    arenaRing.time = time;
    arenaRing.Apply();

    for (FloatingText &text : texts)
    {
        text.age += elapsed;
        text.position.y += elapsed * 1.2f;
    }
    texts.erase(std::remove_if(texts.begin(), texts.end(), [](const FloatingText &t) { return t.age >= t.lifetime; }), texts.end());

    // camera: behind the ranger along the battle camera yaw, looking toward the action
    FVec3 focus = ranger.position * 0.7f + setup.center * 0.3f;
    if (lockedTarget >= 0)
    {
        focus = focus * 0.8f + fighters[static_cast<size_t>(lockedTarget)].position * 0.2f;
    }
    const FVec3 back = Forward(cameraYaw) * -15.0f;
    const FVec3 desired_eye = focus + back + FVec3{0.0f, 12.0f, 0.0f};
    const Float follow = std::min(1.0f, elapsed * 5.0f);
    camera.eye = math::GetLerp(camera.eye, desired_eye, follow);
    camera.target = math::GetLerp(camera.target, focus + FVec3{0.0f, 1.0f, 0.0f}, follow);
    if (shake > 0.0f)
    {
        const Float s = shake * 0.25f;
        camera.eye = camera.eye + FVec3{RandomRange(random, -s, s), RandomRange(random, -s, s), RandomRange(random, -s, s)};
    }

    if (pendingOutcome != BattleOutcome::Ongoing && endTimer <= 0.0f)
    {
        return pendingOutcome;
    }
    return BattleOutcome::Ongoing;
}

void Battle::DrawBar(const FVec2 &position, const FVec2 &size, const Float fraction, const FVec3 &color, const char *label)
{
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 a(position.x, position.y);
    const ImVec2 b(position.x + size.x, position.y + size.y);
    draw->AddRectFilled(a, b, IM_COL32(10, 14, 22, 200), 4.0f);
    const Float f = std::clamp(fraction, 0.0f, 1.0f);
    if (f > 0.0f)
    {
        draw->AddRectFilled(a, ImVec2(position.x + size.x * f, b.y), ToColor(color), 4.0f);
    }
    draw->AddRect(a, b, IM_COL32(255, 255, 255, 90), 4.0f);
    if (label != nullptr)
    {
        draw->AddText(render::GetFonts().small, 15.0f, ImVec2(a.x + 6.0f, a.y + (size.y - 15.0f) * 0.5f), IM_COL32(255, 255, 255, 235), label);
    }
}

void Battle::DrawHud(const CameraView &camera)
{
    if (!active)
    {
        return;
    }
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const FVec2 screen{display.x, display.y};
    const render::Fonts &fonts = render::GetFonts();

    // enemy bars and telegraph names
    for (const Fighter &fighter : fighters)
    {
        if (fighter.kind != FighterKind::Enemy || !fighter.alive || fighter.isBoss)
        {
            continue;
        }
        FVec2 p;
        const Float height = 1.9f * GetSpecies(fighter.species).size + 0.5f;
        if (WorldToScreen(camera, fighter.position + FVec3{0.0f, height, 0.0f}, screen, p))
        {
            DrawBar(FVec2{p.x - 36.0f, p.y}, FVec2{72.0f, 8.0f}, fighter.hp / fighter.maxHp, FVec3{0.95f, 0.3f, 0.6f}, nullptr);
        }
    }
    // partner tags
    for (const Fighter &fighter : fighters)
    {
        if (fighter.kind != FighterKind::Partner || !fighter.alive)
        {
            continue;
        }
        FVec2 p;
        const Float height = 2.0f * GetSpecies(fighter.species).size + 0.6f;
        if (WorldToScreen(camera, fighter.position + FVec3{0.0f, height, 0.0f}, screen, p))
        {
            const char *key = fighter.slot == 0 ? "J" : "K";
            draw->AddCircleFilled(ImVec2(p.x, p.y), 13.0f, ToColor(GetElementColor(fighter.element), 0.9f));
            draw->AddText(fonts.body, 19.0f, ImVec2(p.x - 6.0f, p.y - 10.0f), IM_COL32(10, 10, 20, 255), key);
            if (fighter.charging)
            {
                const Float f = std::min(1.0f, fighter.charge / CHARGE_TIME);
                draw->PathArcTo(ImVec2(p.x, p.y), 18.0f, -math::PI * 0.5f, -math::PI * 0.5f + f * 2.0f * math::PI, 32);
                draw->PathStroke(f >= 1.0f ? IM_COL32(255, 230, 80, 255) : IM_COL32(255, 255, 255, 220), 0, 4.0f);
            }
        }
    }

    // floating texts
    for (const FloatingText &text : texts)
    {
        FVec2 p;
        if (WorldToScreen(camera, text.position, screen, p))
        {
            const Float alpha = 1.0f - std::max(0.0f, (text.age - text.lifetime * 0.6f) / (text.lifetime * 0.4f));
            const Float size = 24.0f * text.size;
            const ImVec2 extent = fonts.large->CalcTextSizeA(size, 1000.0f, 0.0f, text.text.c_str());
            draw->AddText(fonts.large, size, ImVec2(p.x - extent.x * 0.5f + 2.0f, p.y + 2.0f), IM_COL32(0, 0, 0, static_cast<int>(alpha * 180)), text.text.c_str());
            draw->AddText(fonts.large, size, ImVec2(p.x - extent.x * 0.5f, p.y), ToColor(text.color, alpha), text.text.c_str());
        }
    }

    // boss bar
    for (const Fighter &fighter : fighters)
    {
        if (fighter.isBoss && fighter.alive)
        {
            const Float width = std::min(620.0f, display.x * 0.6f);
            const FVec2 position{(display.x - width) * 0.5f, 62.0f};
            draw->AddText(fonts.large, 24.0f, ImVec2(position.x, position.y - 30.0f), IM_COL32(255, 120, 220, 255), "RIFTMAW  -  Rift Guardian");
            DrawBar(position, FVec2{width, 18.0f}, fighter.hp / fighter.maxHp, FVec3{0.9f, 0.2f, 0.6f}, nullptr);
        }
    }

    // bottom panel: ranger and partners
    const Float panel_y = display.y - 150.0f;
    draw->AddRectFilled(ImVec2(16.0f, panel_y - 10.0f), ImVec2(400.0f, display.y - 14.0f), IM_COL32(6, 12, 22, 190), 10.0f);
    const Fighter &ranger = fighters[0];
    char line[128];
    std::snprintf(line, sizeof(line), "Ranger  %d / %d", static_cast<int>(std::ceil(ranger.hp)), static_cast<int>(ranger.maxHp));
    DrawBar(FVec2{28.0f, panel_y}, FVec2{360.0f, 24.0f}, ranger.hp / ranger.maxHp, FVec3{0.3f, 0.8f, 1.0f}, line);
    for (Int32 slot = 0; slot < 2; ++slot)
    {
        const Int32 index = GetPartnerIndex(slot);
        const Float y = panel_y + 36.0f + slot * 46.0f;
        if (index < 0)
        {
            draw->AddText(fonts.small, 15.0f, ImVec2(28.0f, y + 4.0f), IM_COL32(160, 170, 190, 255),
                          slot == 0 ? "[J] empty slot  (Q: send in reserve)" : "[K] empty slot  (E: send in reserve)");
            continue;
        }
        const Fighter &partner = fighters[static_cast<size_t>(index)];
        const SpeciesInfo &info = GetSpecies(partner.species);
        const Creature &creature = state->creatures[static_cast<size_t>(partner.creatureIndex)];
        std::snprintf(line, sizeof(line), "[%s] %s  Lv%d  %s  %d/%d", slot == 0 ? "J" : "K", info.name, creature.level,
                      GetElementName(info.element), static_cast<int>(std::ceil(partner.hp)), static_cast<int>(partner.maxHp));
        const FVec3 color = partner.alive ? GetElementColor(info.element) : FVec3{0.4f, 0.4f, 0.4f};
        DrawBar(FVec2{28.0f, y}, FVec2{360.0f, 22.0f}, partner.hp / partner.maxHp, color * 0.8f, line);
        if (partner.cooldown > 0.0f && partner.alive)
        {
            DrawBar(FVec2{28.0f, y + 24.0f}, FVec2{360.0f, 4.0f}, 1.0f - partner.cooldown / 0.9f, FVec3{0.8f, 0.8f, 0.8f}, nullptr);
        }
    }

    // surge gauge
    {
        const Float width = 300.0f;
        const FVec2 position{(display.x - width) * 0.5f, display.y - 58.0f};
        const Bool full = surge >= 100.0f;
        const Float pulse = full ? 0.75f + 0.25f * std::sin(time * 8.0f) : 1.0f;
        DrawBar(position, FVec2{width, 22.0f}, surge / 100.0f,
                full ? FVec3{1.0f, 0.85f * pulse, 0.3f} : FVec3{0.7f, 0.5f, 1.0f}, full ? "SURGE READY  -  press [L]" : "Surge");
    }

    // controls
    const char *help = "WASD move   Space dash   J/K partner attack (hold to charge)   Tab switch target   Q/E swap reserve   L surge";
    const ImVec2 help_size = fonts.small->CalcTextSizeA(15.0f, 2000.0f, 0.0f, help);
    draw->AddText(fonts.small, 15.0f, ImVec2(display.x - help_size.x - 18.0f, display.y - 26.0f), IM_COL32(200, 215, 235, 200), help);

    // banner
    if (bannerTimer > 0.0f)
    {
        const Float alpha = std::min(1.0f, bannerTimer * 2.0f);
        const ImVec2 size = fonts.title->CalcTextSizeA(56.0f, 2000.0f, 0.0f, banner.c_str());
        const ImVec2 position((display.x - size.x) * 0.5f, display.y * 0.28f);
        draw->AddText(fonts.title, 56.0f, ImVec2(position.x + 3.0f, position.y + 3.0f), IM_COL32(0, 0, 0, static_cast<int>(alpha * 200)), banner.c_str());
        draw->AddText(fonts.title, 56.0f, position, ToColor(FVec3{1.0f, 0.92f, 0.6f}, alpha), banner.c_str());
    }
}

BattleRewards Battle::Finish(const BattleOutcome outcome)
{
    BattleRewards rewards;
    if (outcome == BattleOutcome::Victory)
    {
        rewards.xp = xpPool;
        for (const Int32 creature_index : partnersUsed)
        {
            Creature &creature = state->creatures[static_cast<size_t>(creature_index)];
            const Int32 before = creature.level;
            AddXp(creature, xpPool);
            std::string text = std::string(GetSpecies(creature.species).name) + " gained " + std::to_string(xpPool) + " XP";
            if (creature.level > before)
            {
                text += "  -  reached level " + std::to_string(creature.level) + "!";
            }
            rewards.lines.push_back(text);
        }
        // mineral drops
        const Int32 drops = setup.isPortal ? 4 : 1 + static_cast<Int32>(fighters.size() > 3 ? 1 : 0);
        for (Int32 i = 0; i < drops; ++i)
        {
            const Int32 mineral = std::uniform_int_distribution<Int32>(0, 5)(random);
            rewards.minerals.push_back(mineral);
        }
        if (setup.isPortal)
        {
            rewards.minerals.push_back(static_cast<Int32>(MineralId::PrismCore));
        }
        for (const Int32 mineral : rewards.minerals)
        {
            state->minerals[static_cast<size_t>(mineral)] += 1;
            rewards.lines.push_back(std::string("Found ") + GetMineral(mineral).name);
        }
        state->battlesWon += 1;
    }
    // everyone recovers after a battle
    for (Creature &creature : state->creatures)
    {
        creature.hp = GetMaxHp(creature);
    }
    for (Fighter &fighter : fighters)
    {
        fighter.model.Destroy();
        fighter.telegraph.Destroy();
    }
    fighters.clear();
    texts.clear();
    arenaRing.Destroy();
    lockMarker.Destroy();
    active = false;
    return rewards;
}
} // namespace dynamon
