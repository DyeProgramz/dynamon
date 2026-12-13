#include "game/game_scene.h"

#include "core/application.h"
#include "core/command_line.h"
#include "ecs/components/directional_light.h"
#include "ecs/components/perspective_camera.h"
#include "ecs/components/transform.h"
#include "ecs/core/scene.h"
#include "ecs/systems/camera_system.h"
#include "game/input.h"
#include "game/visuals.h"
#include "graphics/renderer.h"
#include "math/evogine_math.h"
#include "render/imgui_layer.h"
#include "render/shapes.h"
#include "resource/asset_manager.h"
#include "utils/logger.h"

#include "compiled/warning_off.h"
#include <imgui.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include "compiled/warning_on.h"

namespace
{
// Automated screenshot run used to check rendering: -AutoTest <directory>
std::string autoTestDirectory;
COMMAND_LINE_OPTION("-AutoTest", autoTestDirectory);
} // namespace

namespace dynamon
{
namespace
{
using input::Key;

const char *OBJECTIVE_TEXT[OBJECTIVE_COUNT] = {
    "Scan for buried signals  [F]",
    "Excavate a dig site  [E]",
    "Awaken a fossil at the Lab terminal",
    "Feed minerals to a Dynamon",
    "Evolve a Dynamon",
    "Defeat a Voidling pack",
    "Seal the Rift Portal (north)",
};

constexpr Float PLAYER_SPEED = 6.0f;
constexpr Float PLAYER_RUN = 10.0f;
constexpr Float INTERACT_RANGE = 3.0f;

ImU32 Rgb(const FVec3 &c, const Float alpha = 1.0f)
{
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, alpha));
}

ImVec4 Vec4(const FVec3 &c, const Float alpha = 1.0f)
{
    return ImVec4(c.x, c.y, c.z, alpha);
}

FVec3 Forward(const Float yaw)
{
    return FVec3{std::sin(yaw), 0.0f, std::cos(yaw)};
}

void CenteredText(ImDrawList *draw, ImFont *font, const Float size, const ImVec2 &center, const ImU32 color, const char *text)
{
    const ImVec2 extent = font->CalcTextSizeA(size, 4000.0f, 0.0f, text);
    draw->AddText(font, size, ImVec2(center.x - extent.x * 0.5f, center.y - extent.y * 0.5f), color, text);
}

void ShadowText(ImDrawList *draw, ImFont *font, const Float size, const ImVec2 &position, const ImU32 color, const char *text)
{
    draw->AddText(font, size, ImVec2(position.x + 2, position.y + 2), IM_COL32(0, 0, 0, 170), text);
    draw->AddText(font, size, position, color, text);
}

void Bar(ImDrawList *draw, const ImVec2 &a, const ImVec2 &size, const Float fraction, const FVec3 &color)
{
    draw->AddRectFilled(a, ImVec2(a.x + size.x, a.y + size.y), IM_COL32(15, 22, 34, 230), 4.0f);
    draw->AddRectFilled(a, ImVec2(a.x + size.x * std::clamp(fraction, 0.0f, 1.0f), a.y + size.y), Rgb(color), 4.0f);
}

std::string CreatureLabel(const Creature &creature)
{
    const SpeciesInfo &info = GetSpecies(creature.species);
    char text[96];
    std::snprintf(text, sizeof(text), "%s  Lv%d", info.name, creature.level);
    return text;
}

// A big friendly button on the foreground draw list, for menus drawn without windows.
Bool MenuButton(ImDrawList *draw, const ImVec2 &center, const ImVec2 &size, const char *label, const Bool enabled, const Bool focused)
{
    const ImVec2 a(center.x - size.x * 0.5f, center.y - size.y * 0.5f);
    const ImVec2 b(center.x + size.x * 0.5f, center.y + size.y * 0.5f);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const Bool hovered = mouse.x >= a.x && mouse.x <= b.x && mouse.y >= a.y && mouse.y <= b.y;
    const Bool highlight = enabled && (hovered || focused);
    draw->AddRectFilled(a, b, highlight ? IM_COL32(30, 130, 180, 235) : IM_COL32(10, 30, 48, 210), 12.0f);
    draw->AddRect(a, b, highlight ? IM_COL32(160, 240, 255, 255) : IM_COL32(80, 150, 190, 150), 12.0f, 0, 2.0f);
    CenteredText(draw, render::GetFonts().large, 24.0f, center, enabled ? IM_COL32(240, 250, 255, 255) : IM_COL32(120, 130, 140, 255), label);
    return enabled && hovered && input::WasMousePressed(0);
}
} // namespace

GameScene::GameScene(ecs::Scene *target_scene) : ecs::SceneRunner(target_scene) {}

void GameScene::Setup()
{
    render::InitializeShapes();
    CreateCameraAndLights();
    state = CreateNewGame();
    world.Build(scene, state);
    effects.Initialize(scene);

    ranger.Create(scene);
    BuildRangerModel(ranger);
    ranger.position = playerPosition;
    ranger.Apply();

    pedestal.Create(scene);
    pedestal.AddPart(render::Shape::Cylinder, render::MaterialDesc{FVec3{0.85f, 0.88f, 0.9f}, 0.0f, 0.4f, 0.3f}, FVec3{0.0f, 0.2f, 0.0f}, FVec3{2.6f, 0.4f, 2.6f});
    pedestal.AddPart(render::Shape::Ring, render::MaterialDesc{FVec3{0.3f, 0.95f, 1.0f}, 3.0f, 0.4f, 0.0f}, FVec3{0.0f, 0.42f, 0.0f}, FVec3{2.4f, 1.0f, 2.4f}, render::Anim::Pulse, 0.0f, 0.5f);
    pedestal.position = pedestalPosition;
    pedestal.Apply();

    initialized = true;
    LOGINFO("Dynamon ready. Save file: %s", GetSavePath().c_str());
}

void GameScene::CreateCameraAndLights()
{
    cameraEntity = scene->CreateNewEntity();
    scene->Assign<ecs::components::Transform>(cameraEntity);
    auto *camera = scene->Assign<ecs::components::PerspectiveCamera>(cameraEntity);
    camera->zNear = 0.15f;
    camera->zFar = 1500.0f;
    camera->yFOVDegrees = view.fovDegrees;
    camera->aspectRatio = 16.0f / 9.0f;

    const auto add_light = [this](const FVec3 &direction, const FVec3 &radiance, const FVec3 &ambient)
    {
        const ecs::EntityID light_entity = scene->CreateNewEntity();
        auto *transform = scene->Assign<ecs::components::Transform>(light_entity);
        Float yaw = 0.0f;
        Float pitch = 0.0f;
        math::GetYawPitchFromDirection(direction, yaw, pitch);
        transform->localRotation = math::GetQuatFromYawPitch(yaw, pitch);
        auto *light = scene->Assign<ecs::components::DirectionalLight>(light_entity);
        light->diffuse = radiance;
        light->specular = radiance * 0.5f;
        light->ambient = ambient;
    };
    add_light(FVec3{-0.45f, -0.75f, 0.5f}, FVec3{3.0f, 2.85f, 2.6f}, FVec3{0.42f, 0.46f, 0.55f});
    add_light(FVec3{0.5f, -0.35f, -0.6f}, FVec3{0.55f, 0.65f, 0.9f}, FVec3{0.0f, 0.0f, 0.0f});

    view.eye = FVec3{0.0f, 30.0f, -40.0f};
    view.target = FVec3{0.0f, 0.0f, 10.0f};
}

void GameScene::ApplyCamera()
{
    auto *transform = scene->Get<ecs::components::Transform>(cameraEntity);
    if (transform == nullptr)
    {
        return;
    }
    Float yaw = 0.0f;
    Float pitch = 0.0f;
    math::GetYawPitchFromDirection(view.target - view.eye, yaw, pitch);
    transform->localPosition = view.eye;
    transform->localRotation = math::GetQuatFromYawPitch(yaw, pitch);
    scene->OnChange<ecs::components::Transform>(cameraEntity);
    ecs::UpdatePerspectiveCamera(transform, scene->Get<ecs::components::PerspectiveCamera>(cameraEntity));
}

// ---------------------------------------------------------------------------------------------
// game flow

void GameScene::StartNewGame()
{
    state = CreateNewGame();
    playerPosition = FVec3{state.playerX, 0.0f, state.playerZ};
    playerYaw = 0.0f;
    cameraYaw = 0.0f;
    ApplyStateToWorld();
    mode = Mode::Field;
    Say({
        "ARC: Systems online. Welcome to Rift Valley, Ranger.",
        "ARC: A rift portal opened up north of here. Voidlings have been pouring out of it ever since.",
        "ARC: Dynamon fossils are buried all over this valley. Dig them up, wake them, and they'll fight beside you.",
        "ARC: Press [F] to pulse the scanner. Buried signals show up as glowing beacons. Your Cindrel can sniff some out too.",
        "ARC: Walk up to a beacon and press [E] to excavate. The Lab terminal (just south) handles awakening, feeding and evolution.",
        "ARC: Pyrovane is ready to fight. Touch a Voidling pack to start a battle. Good luck!",
    });
}

Bool GameScene::ContinueGame()
{
    GameState loaded;
    if (!LoadGame(loaded))
    {
        Toast("Could not load the save file");
        return false;
    }
    state = loaded;
    playerPosition = FVec3{state.playerX, 0.0f, state.playerZ};
    ApplyStateToWorld();
    mode = Mode::Field;
    Toast("Welcome back, Ranger");
    return true;
}

void GameScene::ApplyStateToWorld()
{
    world.ResetFromState(state);
    childPosition = playerPosition + FVec3{1.5f, 0.0f, -1.5f};
    childTargetSite = -1;
    RefreshChildModel();
}

void GameScene::RefreshChildModel()
{
    Int32 species = -1;
    if (state.fieldChild >= 0 && state.fieldChild < static_cast<Int32>(state.creatures.size()))
    {
        const Creature &creature = state.creatures[static_cast<size_t>(state.fieldChild)];
        if (GetSpecies(creature.species).stage == Stage::Child)
        {
            species = creature.species;
        }
        else
        {
            state.fieldChild = -1;
        }
    }
    if (species == childSpecies && child.IsCreated() == (species >= 0))
    {
        return;
    }
    child.Destroy();
    childSpecies = species;
    if (species >= 0)
    {
        child.Create(scene);
        BuildCreatureModel(child, species);
        child.position = childPosition;
        child.Apply();
    }
}

void GameScene::Toast(const std::string &text)
{
    toasts.push_back(ToastEntry{text, 4.0f});
    if (toasts.size() > 5)
    {
        toasts.erase(toasts.begin());
    }
}

void GameScene::Say(const std::vector<std::string> &lines)
{
    dialogue = lines;
    dialogueIndex = 0;
}

Bool GameScene::IsObjectiveDone(const Objective objective) const
{
    return (state.objective & (1 << objective)) != 0;
}

void GameScene::CompleteObjective(const Objective objective)
{
    if (IsObjectiveDone(objective))
    {
        return;
    }
    state.objective |= 1 << objective;
    Toast(std::string("Field Guide: ") + OBJECTIVE_TEXT[objective] + "  -  done!");
}

void GameScene::Save()
{
    state.playerX = playerPosition.x;
    state.playerZ = playerPosition.z;
    if (SaveGame(state))
    {
        Toast("Game saved");
    }
    else
    {
        Toast("Saving failed");
    }
}

// ---------------------------------------------------------------------------------------------
// update

void GameScene::Update(const double elapsed_seconds)
{
    if (!render::IsImGuiReady())
    {
        render::InitializeImGui();
        if (!initialized)
        {
            Setup();
        }
        ApplyCamera();
        ecs::SceneRunner::Update(elapsed_seconds);
        return;
    }
    const Float elapsed = std::min(static_cast<Float>(elapsed_seconds), 0.05f);
    time += elapsed;
    input::BeginFrame();
    scanCooldown = std::max(0.0f, scanCooldown - elapsed);

    switch (mode)
    {
    case Mode::Title:
        UpdateTitle(elapsed);
        break;
    case Mode::Field:
        UpdateField(elapsed);
        break;
    case Mode::Dig:
    {
        const MinigameResult result = excavation.Update(elapsed);
        if (result == MinigameResult::Finished)
        {
            FinishExcavation();
        }
        else if (result == MinigameResult::Cancelled)
        {
            mode = Mode::Field;
            Toast("You left the dig site for now");
        }
        break;
    }
    case Mode::Lab:
        UpdateLab(elapsed);
        break;
    case Mode::Awaken:
    {
        UpdateLab(elapsed);
        const MinigameResult result = awakening.Update(elapsed);
        if (result == MinigameResult::Finished && activeFossil >= 0 &&
            activeFossil < static_cast<Int32>(state.fossils.size()))
        {
            const Fossil fossil = state.fossils[static_cast<size_t>(activeFossil)];
            state.fossils.erase(state.fossils.begin() + activeFossil);
            state.creatures.push_back(AwakenFossil(fossil, awakening.GetScore()));
            const Int32 index = static_cast<Int32>(state.creatures.size()) - 1;
            if (state.fieldChild < 0)
            {
                state.fieldChild = index;
                RefreshChildModel();
            }
            labSelected = index;
            labTab = 0;
            CompleteObjective(OBJECTIVE_AWAKEN);
            Toast(std::string(GetSpecies(fossil.species).name) + " joined your team! Feed it minerals to help it grow.");
            mode = Mode::Lab;
            effects.Burst(pedestalPosition + FVec3{0.0f, 1.0f, 0.0f}, GetElementColor(GetSpecies(fossil.species).element), 30, 1.5f);
        }
        else if (result == MinigameResult::Cancelled)
        {
            mode = Mode::Lab;
        }
        break;
    }
    case Mode::Evolve:
        UpdateEvolve(elapsed);
        break;
    case Mode::Battle:
        UpdateBattle(elapsed);
        break;
    case Mode::Results:
        UpdateResults();
        break;
    case Mode::Pause:
        UpdatePause();
        break;
    case Mode::DemoComplete:
        UpdateDemoComplete();
        break;
    }

    const Bool packs_active = mode == Mode::Field && dialogue.empty();
    world.Update(elapsed, playerPosition, packs_active);
    effects.Update(elapsed);
    if (mode != Mode::Battle)
    {
        ranger.time = time;
        ranger.Apply();
    }
    DrawToasts(elapsed);
    if (!autoTestDirectory.empty())
    {
        UpdateAutoTest(elapsed);
    }
    ApplyCamera();
    input::EndFrame();
    ecs::SceneRunner::Update(elapsed_seconds);
}

// ---------------------------------------------------------------------------------------------
// title

void GameScene::UpdateTitle(const Float elapsed)
{
    titleAngle += elapsed * 0.06f;
    const FVec3 focus{0.0f, 0.0f, 18.0f};
    view.eye = focus + FVec3{std::sin(titleAngle) * 62.0f, 30.0f, -std::cos(titleAngle) * 62.0f};
    view.target = focus + FVec3{0.0f, 2.0f, 0.0f};
    ranger.visible = false;
    child.visible = false;

    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const render::Fonts &fonts = render::GetFonts();
    draw->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(display.x, display.y * 0.45f), IM_COL32(0, 10, 25, 170), IM_COL32(0, 10, 25, 170), IM_COL32(0, 10, 25, 0), IM_COL32(0, 10, 25, 0));
    const Float pulse = 0.85f + 0.15f * std::sin(time * 2.0f);
    CenteredText(draw, fonts.title, 96.0f, ImVec2(display.x * 0.5f + 4, display.y * 0.2f + 4), IM_COL32(0, 0, 0, 160), "DYNAMON");
    CenteredText(draw, fonts.title, 96.0f, ImVec2(display.x * 0.5f, display.y * 0.2f), Rgb(FVec3{0.45f * pulse, 0.92f * pulse, 1.0f}), "DYNAMON");
    CenteredText(draw, fonts.large, 26.0f, ImVec2(display.x * 0.5f, display.y * 0.2f + 70), IM_COL32(255, 220, 160, 255), "Rift Valley  -  Demo");

    static Int32 focus_index = 0;
    const Bool has_save = HasSaveGame();
    const char *labels[] = {"New Game", "Continue", "Controls", "Quit"};
    const Bool enabled[] = {true, has_save, true, true};
    if (input::WasPressed(Key::Down) || input::WasPressed(Key::S))
    {
        focus_index = (focus_index + 1) % 4;
    }
    if (input::WasPressed(Key::Up) || input::WasPressed(Key::W))
    {
        focus_index = (focus_index + 3) % 4;
    }
    Int32 chosen = -1;
    for (Int32 i = 0; i < 4; ++i)
    {
        if (MenuButton(draw, ImVec2(display.x * 0.5f, display.y * 0.5f + i * 66.0f), ImVec2(300, 52), labels[i], enabled[i], focus_index == i))
        {
            chosen = i;
        }
    }
    if (input::WasPressed(Key::Enter) && enabled[focus_index])
    {
        chosen = focus_index;
    }
    CenteredText(draw, fonts.small, 15.0f, ImVec2(display.x * 0.5f, display.y - 30.0f), IM_COL32(200, 215, 235, 200),
                 "An original creature-excavation action RPG demo built on evogine");
    if (showHelp)
    {
        DrawHelp();
    }
    switch (chosen)
    {
    case 0:
        showHelp = false;
        StartNewGame();
        break;
    case 1:
        showHelp = false;
        ContinueGame();
        break;
    case 2:
        showHelp = !showHelp;
        break;
    case 3:
        core::Application::GetInstance()->Quit();
        break;
    default:
        break;
    }
    if (mode != Mode::Title)
    {
        ranger.visible = true;
        child.visible = true;
        view.eye = playerPosition + FVec3{0.0f, 4.0f, -9.0f};
        view.target = playerPosition + FVec3{0.0f, 1.5f, 0.0f};
    }
}

// ---------------------------------------------------------------------------------------------
// field

void GameScene::UpdateFieldCamera(const Float elapsed)
{
    if (input::IsMouseDown(1) && !ImGui::GetIO().WantCaptureMouse)
    {
        const FVec2 delta = input::GetMouseDelta();
        cameraYaw += delta.x * 0.006f;
        cameraPitch = std::clamp(cameraPitch + delta.y * 0.004f, 0.08f, 1.2f);
    }
    if (input::IsDown(Key::Q))
    {
        cameraYaw -= elapsed * 2.2f;
    }
    if (input::IsDown(Key::E) && false)
    {
        cameraYaw += elapsed * 2.2f;
    }
    if (input::IsDown(Key::R))
    {
        cameraYaw += elapsed * 2.2f;
    }
    cameraDistance = std::clamp(cameraDistance - input::GetWheel() * 0.8f, 4.5f, 18.0f);
    const FVec3 focus = playerPosition + FVec3{0.0f, 1.6f, 0.0f};
    FVec3 desired = focus - Forward(cameraYaw) * (std::cos(cameraPitch) * cameraDistance) +
                    FVec3{0.0f, std::sin(cameraPitch) * cameraDistance, 0.0f};
    desired.y = std::max(desired.y, 0.6f);
    const Float follow = std::min(1.0f, elapsed * 10.0f);
    view.eye = math::GetLerp(view.eye, desired, follow);
    view.target = math::GetLerp(view.target, focus, follow);
}

void GameScene::UpdateField(const Float elapsed)
{
    const Bool talking = !dialogue.empty();
    if (talking)
    {
        if (input::WasPressed(Key::Enter) || input::WasPressed(Key::Space) || input::WasMousePressed(0))
        {
            dialogueIndex += 1;
            if (dialogueIndex >= dialogue.size())
            {
                dialogue.clear();
            }
        }
    }

    // movement
    FVec3 move{0.0f, 0.0f, 0.0f};
    if (!talking && !confirmPortal)
    {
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
    }
    const Float length = math::GetLength(move);
    if (length > 0.01f)
    {
        const Bool running = input::IsDown(Key::LShift) || input::IsDown(Key::RShift);
        const Float speed = running ? PLAYER_RUN : PLAYER_SPEED;
        const FVec3 direction = move / length;
        playerPosition = world.Move(playerPosition, playerPosition + direction * (speed * elapsed), 0.45f);
        playerYaw = ApproachAngle(playerYaw, std::atan2(direction.x, direction.z), 12.0f * elapsed);
        playerMoving = std::min(1.0f, playerMoving + elapsed * 6.0f);
        ranger.walkCycle += elapsed * speed * 1.7f;
    }
    else
    {
        playerMoving = std::max(0.0f, playerMoving - elapsed * 6.0f);
    }
    ranger.position = playerPosition;
    ranger.yaw = playerYaw;
    ranger.moving = playerMoving;
    ranger.visible = true;
    UpdateFieldCamera(elapsed);
    UpdateChild(elapsed);

    if (talking)
    {
        DrawFieldHud();
        DrawDialogue();
        return;
    }

    // portal confirmation
    if (confirmPortal)
    {
        DrawFieldHud();
        ImDrawList *draw = ImGui::GetForegroundDrawList();
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        const render::Fonts &fonts = render::GetFonts();
        draw->AddRectFilled(ImVec2(display.x * 0.5f - 320, display.y * 0.5f - 110), ImVec2(display.x * 0.5f + 320, display.y * 0.5f + 110), IM_COL32(10, 6, 20, 235), 14.0f);
        draw->AddRect(ImVec2(display.x * 0.5f - 320, display.y * 0.5f - 110), ImVec2(display.x * 0.5f + 320, display.y * 0.5f + 110), IM_COL32(230, 90, 220, 200), 14.0f, 0, 2.0f);
        CenteredText(draw, fonts.large, 26.0f, ImVec2(display.x * 0.5f, display.y * 0.5f - 66), IM_COL32(255, 150, 240, 255), "Enter the Rift?");
        CenteredText(draw, fonts.body, 19.0f, ImVec2(display.x * 0.5f, display.y * 0.5f - 24), IM_COL32(220, 225, 240, 255), "Three waves of Voidlings, then the Rift Guardian.");
        CenteredText(draw, fonts.body, 19.0f, ImVec2(display.x * 0.5f, display.y * 0.5f + 4), IM_COL32(220, 225, 240, 255), "Evolved, levelled partners are recommended.");
        const Bool yes = MenuButton(draw, ImVec2(display.x * 0.5f - 110, display.y * 0.5f + 62), ImVec2(190, 46), "Enter [Y]", true, false);
        const Bool no = MenuButton(draw, ImVec2(display.x * 0.5f + 110, display.y * 0.5f + 62), ImVec2(190, 46), "Not yet [N]", true, false);
        if (yes || input::WasPressed(Key::Y))
        {
            confirmPortal = false;
            StartPortalBattle();
        }
        else if (no || input::WasPressed(Key::N) || input::WasPressed(Key::Backspace))
        {
            confirmPortal = false;
        }
        return;
    }

    // scanner
    if (input::WasPressed(Key::F) && scanCooldown <= 0.0f)
    {
        scanCooldown = 3.0f;
        const Int32 found = world.Scan(playerPosition, effects);
        Int32 visible = 0;
        for (const DigSite &site : world.digSites)
        {
            visible += !site.cleared && site.revealTimer > 0.0f ? 1 : 0;
        }
        if (found > 0)
        {
            Toast("Scanner: " + std::to_string(found) + " new buried signal(s) detected!");
            CompleteObjective(OBJECTIVE_SCAN);
        }
        else if (visible > 0)
        {
            Toast("Scanner: signals refreshed");
            CompleteObjective(OBJECTIVE_SCAN);
        }
        else
        {
            Toast("Scanner: nothing within range. Try somewhere else.");
        }
    }
    else if (input::WasPressed(Key::F))
    {
        Toast("Scanner recharging...");
    }

    // child search command
    if (input::WasPressed(Key::C))
    {
        if (childSpecies < 0)
        {
            Toast("No child Dynamon is following you. Assign one at the Lab.");
        }
        else
        {
            Int32 best = -1;
            Float best_distance = 32.0f;
            for (const DigSite &site : world.digSites)
            {
                const Float d = Distance2D(site.position, playerPosition);
                if (!site.cleared && d < best_distance)
                {
                    best_distance = d;
                    best = site.id;
                }
            }
            if (best >= 0)
            {
                childTargetSite = best;
                Toast(std::string(GetSpecies(childSpecies).name) + " caught a scent and runs off!");
            }
            else
            {
                Toast(std::string(GetSpecies(childSpecies).name) + " sniffs around but finds nothing nearby.");
            }
        }
    }

    // contact with Voidlings
    for (VoidPack &pack : world.packs)
    {
        if (!pack.alive || Distance2D(pack.position, playerPosition) > 1.9f)
        {
            continue;
        }
        Bool has_partner = false;
        for (const Int32 slot : {state.partnerLeft, state.partnerRight})
        {
            has_partner |= slot >= 0 && CanBattle(state.creatures[static_cast<size_t>(slot)]);
        }
        if (!has_partner)
        {
            Toast("You have no adult partner! Set one at the Lab terminal.");
            const FVec3 away = math::GetNormalized(Flat(playerPosition - pack.position) + FVec3{0.001f, 0.0f, 0.0f});
            playerPosition = world.Move(playerPosition, playerPosition + away * 4.0f, 0.45f);
            break;
        }
        BattleSetup setup;
        setup.waves = {pack.enemies};
        setup.packId = pack.id;
        setup.center = world.Move(playerPosition * 0.5f + pack.position * 0.5f, playerPosition * 0.5f + pack.position * 0.5f, 3.0f);
        pack.model.visible = false;
        pack.model.Apply();
        activePack = pack.id;
        StartBattle(setup);
        return;
    }

    // interaction
    std::string prompt;
    DigSite *near_site = nullptr;
    for (DigSite &site : world.digSites)
    {
        if (!site.cleared && Distance2D(site.position, playerPosition) < INTERACT_RANGE)
        {
            near_site = &site;
        }
    }
    const Bool near_lab = Distance2D(world.labTerminal, playerPosition) < INTERACT_RANGE + 0.5f;
    const Bool near_portal = !world.portalClosed && Distance2D(world.portalPosition, playerPosition) < 9.0f;
    if (near_site != nullptr)
    {
        if (near_site->revealTimer > 0.0f || near_site->sensed)
        {
            prompt = near_site->kind == DigKind::Fossil ? "[E] Excavate fossil signal" : "[E] Excavate mineral signal";
        }
        else
        {
            prompt = "Something is buried here...  [F] scan to pinpoint it";
        }
    }
    else if (near_lab)
    {
        prompt = "[E] Use Lab terminal";
    }
    else if (near_portal)
    {
        prompt = "[E] Approach the Rift Portal";
    }
    if (input::WasPressed(Key::E))
    {
        if (near_site != nullptr && (near_site->revealTimer > 0.0f || near_site->sensed))
        {
            BeginExcavation(*near_site);
            return;
        }
        if (near_lab)
        {
            OpenLab();
            return;
        }
        if (near_portal)
        {
            confirmPortal = true;
        }
    }

    if (input::WasPressed(Key::H) || input::WasPressed(Key::F1))
    {
        showHelp = !showHelp;
    }
    if (input::WasPressed(Key::M) || input::WasPressed(Key::Escape))
    {
        pauseReturn = Mode::Field;
        mode = Mode::Pause;
    }

    DrawFieldHud();
    if (!prompt.empty())
    {
        DrawPrompt(prompt);
    }
    if (showHelp)
    {
        DrawHelp();
    }
}

void GameScene::UpdateChild(const Float elapsed)
{
    if (childSpecies < 0 || !child.IsCreated())
    {
        return;
    }
    childAlertTimer = std::max(0.0f, childAlertTimer - elapsed);
    // passive sensing: the child notices signals close to the ranger
    if (childTargetSite < 0)
    {
        for (DigSite &site : world.digSites)
        {
            if (!site.cleared && !site.sensed && site.revealTimer <= 0.0f && Distance2D(site.position, playerPosition) < 9.0f)
            {
                childTargetSite = site.id;
                Toast(std::string(GetSpecies(childSpecies).name) + " senses something buried nearby!");
                break;
            }
        }
    }
    FVec3 target = playerPosition + render::YawRotation(playerYaw) * FVec3{1.4f, 0.0f, -1.6f};
    Float speed = PLAYER_RUN * 0.9f;
    if (childTargetSite >= 0)
    {
        DigSite *site = nullptr;
        for (DigSite &candidate : world.digSites)
        {
            if (candidate.id == childTargetSite)
            {
                site = &candidate;
            }
        }
        if (site == nullptr || site->cleared || Distance2D(site->position, playerPosition) > 40.0f)
        {
            childTargetSite = -1;
        }
        else
        {
            target = site->position + FVec3{1.2f, 0.0f, 0.0f};
            speed = PLAYER_RUN * 1.1f;
            if (Distance2D(childPosition, target) < 1.0f)
            {
                if (!site->sensed)
                {
                    site->sensed = true;
                    childAlertTimer = 3.0f;
                    CompleteObjective(OBJECTIVE_SCAN);
                    effects.Burst(site->position + FVec3{0.0f, 0.6f, 0.0f}, GetElementColor(GetSpecies(childSpecies).element), 10, 0.8f);
                }
                // wait at the spot until the ranger gets close
                if (Distance2D(playerPosition, site->position) < 4.0f)
                {
                    childTargetSite = -1;
                }
            }
        }
    }
    const FVec3 delta = Flat(target - childPosition);
    const Float distance = math::GetLength(delta);
    if (distance > 0.35f)
    {
        const Float step = std::min(distance, speed * elapsed * std::min(1.0f, distance / 1.5f + 0.3f));
        childPosition = world.Move(childPosition, childPosition + delta * (step / distance), 0.35f);
        childYaw = ApproachAngle(childYaw, std::atan2(delta.x, delta.z), 10.0f * elapsed);
        child.moving = std::min(1.0f, child.moving + elapsed * 6.0f);
        child.walkCycle += elapsed * speed * 2.6f;
    }
    else
    {
        child.moving = std::max(0.0f, child.moving - elapsed * 6.0f);
        childYaw = ApproachAngle(childYaw, YawTowards(childPosition, playerPosition), 4.0f * elapsed);
    }
    if (distance > 30.0f)
    {
        childPosition = target;  // catch up if left far behind
    }
    child.position = childPosition + FVec3{0.0f, childAlertTimer > 0.0f ? std::fabs(std::sin(time * 12.0f)) * 0.4f : 0.0f, 0.0f};
    child.yaw = childYaw;
    child.time = time;
    child.visible = mode == Mode::Field || mode == Mode::Pause;
    child.Apply();
}

// ---------------------------------------------------------------------------------------------
// excavation

void GameScene::BeginExcavation(DigSite &site)
{
    activeDigSite = site.id;
    excavation.Begin(site.kind == DigKind::Fossil, site.fossilSpecies, static_cast<UInt32>(site.id * 7919 + state.battlesWon * 13 + 1));
    mode = Mode::Dig;
}

void GameScene::FinishExcavation()
{
    mode = Mode::Field;
    if (activeDigSite < 0)
    {
        return;
    }
    world.ClearDigSite(activeDigSite);
    state.clearedDigSites.push_back(activeDigSite);
    CompleteObjective(OBJECTIVE_EXCAVATE);
    if (excavation.isFossil)
    {
        state.fossils.push_back(Fossil{excavation.fossilSpecies, excavation.quality});
        Toast(excavation.summary);
        Toast("Take the fossil to the Lab terminal to awaken it.");
    }
    for (const Int32 mineral : excavation.minerals)
    {
        state.minerals[static_cast<size_t>(mineral)] += 1;
    }
    if (!excavation.minerals.empty())
    {
        std::string text = "Minerals:";
        for (const Int32 mineral : excavation.minerals)
        {
            text += std::string(" ") + GetMineral(mineral).name + ",";
        }
        text.pop_back();
        Toast(text);
    }
    effects.Burst(playerPosition + FVec3{0.0f, 1.0f, 0.0f}, FVec3{1.0f, 0.85f, 0.4f}, 16, 1.0f);
    activeDigSite = -1;
}

// ---------------------------------------------------------------------------------------------
// lab

void GameScene::OpenLab()
{
    mode = Mode::Lab;
    labSelected = std::clamp(labSelected, 0, std::max(0, static_cast<Int32>(state.creatures.size()) - 1));
    previewCreature = -2;  // forces a rebuild
}

void GameScene::CloseLab()
{
    mode = Mode::Field;
    preview.Destroy();
    previewCreature = -1;
    previewSpecies = -1;
    view.eye = playerPosition + FVec3{0.0f, 4.0f, -8.0f};
}

void GameScene::ShowPreview(const Int32 creature_index)
{
    Int32 species = -1;
    if (creature_index >= 0 && creature_index < static_cast<Int32>(state.creatures.size()))
    {
        species = state.creatures[static_cast<size_t>(creature_index)].species;
    }
    if (creature_index == previewCreature && species == previewSpecies)
    {
        return;
    }
    preview.Destroy();
    previewCreature = creature_index;
    previewSpecies = species;
    if (species >= 0)
    {
        preview.Create(scene);
        BuildCreatureModel(preview, species);
        preview.scale = std::min(preview.scale, 1.25f);
        preview.position = pedestalPosition + FVec3{0.0f, 0.4f, 0.0f};
        preview.yaw = 0.6f;
        preview.Apply();
    }
}

void GameScene::UpdateLab(const Float elapsed)
{
    // camera frames the pedestal on the left of the screen, the panel on the right
    const FVec3 target = pedestalPosition + FVec3{-2.3f, 1.2f, 0.0f};
    const FVec3 eye = target + FVec3{0.0f, 1.5f, 6.6f};
    const Float follow = std::min(1.0f, elapsed * 4.0f);
    view.eye = math::GetLerp(view.eye, eye, follow);
    view.target = math::GetLerp(view.target, target, follow);
    ranger.visible = false;
    child.visible = false;

    if (mode == Mode::Lab)
    {
        ShowPreview(state.creatures.empty() ? -1 : labSelected);
    }
    if (preview.IsCreated())
    {
        preview.yaw += elapsed * 0.5f;
        preview.time = time;
        preview.Apply();
    }
    pedestal.time = time;
    pedestal.Apply();

    if (mode == Mode::Lab)
    {
        DrawLabWindow();
        if (input::WasPressed(Key::Escape) || input::WasPressed(Key::Backspace))
        {
            CloseLab();
        }
    }
    if (mode == Mode::Field)
    {
        ranger.visible = true;
        child.visible = true;
    }
}

void GameScene::DrawLabWindow()
{
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const render::Fonts &fonts = render::GetFonts();
    const Float width = std::min(640.0f, display.x * 0.5f);
    ImGui::SetNextWindowPos(ImVec2(display.x - width - 20.0f, 20.0f));
    ImGui::SetNextWindowSize(ImVec2(width, display.y - 40.0f));
    ImGui::PushFont(fonts.body, 19.0f);
    ImGui::Begin("Field Lab", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);

    if (ImGui::BeginTabBar("lab_tabs"))
    {
        // ---- Dynamon ----
        if (ImGui::BeginTabItem("Dynamon"))
        {
            labTab = 0;
            if (state.creatures.empty())
            {
                ImGui::TextWrapped("You have no Dynamon yet.");
            }
            ImGui::BeginChild("creature_list", ImVec2(210.0f, -60.0f), ImGuiChildFlags_Borders);
            for (size_t i = 0; i < state.creatures.size(); ++i)
            {
                const Creature &creature = state.creatures[i];
                const SpeciesInfo &info = GetSpecies(creature.species);
                const Int32 index = static_cast<Int32>(i);
                std::string tag;
                if (state.partnerLeft == index)
                {
                    tag = "  [J]";
                }
                else if (state.partnerRight == index)
                {
                    tag = "  [K]";
                }
                else if (state.fieldChild == index)
                {
                    tag = "  [Field]";
                }
                ImGui::PushStyleColor(ImGuiCol_Text, Vec4(GetElementColor(info.element)));
                ImGui::Bullet();
                ImGui::PopStyleColor();
                ImGui::SameLine();
                const std::string label = std::string(info.name) + tag + (CanEvolve(creature) ? "  *" : "") + "##c" + std::to_string(i);
                if (ImGui::Selectable(label.c_str(), labSelected == index))
                {
                    labSelected = index;
                }
            }
            ImGui::EndChild();
            ImGui::SameLine();
            ImGui::BeginChild("creature_detail", ImVec2(0.0f, -60.0f));
            if (labSelected >= 0 && labSelected < static_cast<Int32>(state.creatures.size()))
            {
                Creature &creature = state.creatures[static_cast<size_t>(labSelected)];
                const SpeciesInfo &info = GetSpecies(creature.species);
                ImGui::PushFont(fonts.large, 26.0f);
                ImGui::TextColored(Vec4(GetElementColor(info.element)), "%s", info.name);
                ImGui::PopFont();
                ImGui::Text("%s  -  %s element  -  Level %d", GetStageName(info.stage), GetElementName(info.element), creature.level);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.75f, 0.8f, 0.9f, 1.0f));
                ImGui::TextWrapped("%s", info.description);
                ImGui::PopStyleColor();
                ImGui::Separator();
                ImGui::Text("HP  %d", GetMaxHp(creature));
                ImGui::SameLine(110);
                ImGui::Text("ATK %d", GetAtk(creature));
                ImGui::SameLine(220);
                ImGui::Text("DEF %d", GetDef(creature));
                char overlay[64];
                std::snprintf(overlay, sizeof(overlay), "XP %d / %d", creature.xp, GetXpToNext(creature));
                ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.5f, 0.85f, 0.4f, 1.0f));
                ImGui::ProgressBar(static_cast<Float>(creature.xp) / GetXpToNext(creature), ImVec2(-1, 0), overlay);
                ImGui::PopStyleColor();
                if (info.evolvesInto >= 0)
                {
                    std::snprintf(overlay, sizeof(overlay), "Evolution energy %d%%", creature.evo);
                    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, Vec4(GetElementColor(info.element)));
                    ImGui::ProgressBar(creature.evo / 100.0f, ImVec2(-1, 0), overlay);
                    ImGui::PopStyleColor();
                }
                else
                {
                    ImGui::TextDisabled("Final form");
                }
                if (info.stage == Stage::Child)
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1.0f), "Children can't battle. Evolve it to fight.");
                }

                // evolution
                if (CanEvolve(creature))
                {
                    const Float pulse = 0.6f + 0.4f * std::sin(time * 5.0f);
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f * pulse, 0.55f * pulse, 0.1f, 1.0f));
                    std::string label = std::string("EVOLVE into ") + GetSpecies(info.evolvesInto).name + "!";
                    if (ImGui::Button(label.c_str(), ImVec2(-1, 44)))
                    {
                        evolveCreature = labSelected;
                        evolveFrom = creature.species;
                        evolveTo = info.evolvesInto;
                        evolveTimer = 0.0f;
                        evolveSwapped = false;
                        mode = Mode::Evolve;
                    }
                    ImGui::PopStyleColor();
                }

                // team assignment
                ImGui::SeparatorText("Team");
                const Bool can_battle = CanBattle(creature);
                ImGui::BeginDisabled(!can_battle);
                if (ImGui::Button(state.partnerLeft == labSelected ? "Left partner [J]  (set)" : "Set as left partner [J]"))
                {
                    if (state.partnerRight == labSelected)
                    {
                        state.partnerRight = state.partnerLeft;
                    }
                    state.partnerLeft = labSelected;
                }
                ImGui::SameLine();
                if (ImGui::Button(state.partnerRight == labSelected ? "Right partner [K]  (set)" : "Set as right partner [K]"))
                {
                    if (state.partnerLeft == labSelected)
                    {
                        state.partnerLeft = state.partnerRight;
                    }
                    state.partnerRight = labSelected;
                }
                ImGui::EndDisabled();
                ImGui::BeginDisabled(info.stage != Stage::Child);
                if (ImGui::Button(state.fieldChild == labSelected ? "Field companion  (set)" : "Take along as field companion"))
                {
                    state.fieldChild = labSelected;
                    RefreshChildModel();
                }
                ImGui::EndDisabled();

                // feeding
                ImGui::SeparatorText("Feed minerals");
                Bool any = false;
                for (Int32 m = 0; m < MINERAL_COUNT; ++m)
                {
                    const Int32 count = state.minerals[static_cast<size_t>(m)];
                    if (count <= 0)
                    {
                        continue;
                    }
                    any = true;
                    const MineralInfo &mineral = GetMineral(m);
                    ImGui::PushID(m);
                    ImGui::PushStyleColor(ImGuiCol_Button, Vec4(mineral.color * 0.45f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Vec4(mineral.color * 0.65f));
                    if (ImGui::Button("Feed", ImVec2(70, 0)))
                    {
                        const std::string text = Feed(creature, m);
                        state.minerals[static_cast<size_t>(m)] -= 1;
                        Toast(text);
                        CompleteObjective(OBJECTIVE_FEED);
                        effects.Burst(pedestalPosition + FVec3{0.0f, 1.2f, 0.0f}, mineral.color, 12, 0.8f);
                        if (CanEvolve(creature))
                        {
                            Toast(std::string(GetSpecies(creature.species).name) + " is brimming with energy. It can evolve!");
                        }
                    }
                    ImGui::PopStyleColor(2);
                    ImGui::SameLine();
                    ImGui::TextColored(Vec4(mineral.color), "%s x%d", mineral.name, count);
                    if (ImGui::IsItemHovered())
                    {
                        ImGui::SetTooltip("%s", mineral.description);
                    }
                    ImGui::PopID();
                }
                if (!any)
                {
                    ImGui::TextDisabled("No minerals. Excavate mineral signals or win battles.");
                }
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        // ---- Fossils ----
        if (ImGui::BeginTabItem("Fossils"))
        {
            labTab = 1;
            if (state.fossils.empty())
            {
                ImGui::TextWrapped("No fossils in storage. Scan the valley for golden beacons and excavate them.");
            }
            for (size_t i = 0; i < state.fossils.size(); ++i)
            {
                const Fossil &fossil = state.fossils[i];
                const SpeciesInfo &info = GetSpecies(fossil.species);
                ImGui::PushID(static_cast<int>(i));
                ImGui::TextColored(Vec4(GetElementColor(info.element)), "%s fossil  (%s)", info.name, GetElementName(info.element));
                ImGui::SameLine();
                ImGui::TextDisabled("condition %d%%", fossil.quality);
                if (ImGui::Button("Awaken", ImVec2(140, 0)))
                {
                    activeFossil = static_cast<Int32>(i);
                    awakening.Begin(fossil.species, fossil.quality);
                    mode = Mode::Awaken;
                }
                ImGui::Separator();
                ImGui::PopID();
            }
            ImGui::EndTabItem();
        }

        // ---- Minerals ----
        if (ImGui::BeginTabItem("Minerals"))
        {
            labTab = 2;
            if (ImGui::BeginTable("minerals", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH))
            {
                ImGui::TableSetupColumn("Mineral", ImGuiTableColumnFlags_WidthFixed, 150.0f);
                ImGui::TableSetupColumn("Owned", ImGuiTableColumnFlags_WidthFixed, 60.0f);
                ImGui::TableSetupColumn("Effect");
                ImGui::TableHeadersRow();
                for (Int32 m = 0; m < MINERAL_COUNT; ++m)
                {
                    const MineralInfo &mineral = GetMineral(m);
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextColored(Vec4(mineral.color), "%s", mineral.name);
                    ImGui::TableNextColumn();
                    ImGui::Text("%d", state.minerals[static_cast<size_t>(m)]);
                    ImGui::TableNextColumn();
                    ImGui::TextWrapped("%s", mineral.description);
                }
                ImGui::EndTable();
            }
            ImGui::Spacing();
            ImGui::TextWrapped("Element crystals give most energy to Dynamon of the same element. Adults need more energy than children to evolve.");
            ImGui::EndTabItem();
        }

        // ---- System ----
        if (ImGui::BeginTabItem("System"))
        {
            labTab = 3;
            if (ImGui::Button("Save game", ImVec2(220, 44)))
            {
                Save();
            }
            ImGui::TextDisabled("%s", GetSavePath().c_str());
            ImGui::Spacing();
            ImGui::TextWrapped("Element cycle: Pyre beats Gale, Gale beats Terra, Terra beats Pyre. Voidlings are neutral.");
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 58.0f);
    if (ImGui::Button("Close  (Esc)", ImVec2(-1, 40)))
    {
        CloseLab();
    }
    ImGui::End();
    ImGui::PopFont();
}

void GameScene::UpdateEvolve(const Float elapsed)
{
    evolveTimer += elapsed;
    UpdateLab(elapsed);
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const render::Fonts &fonts = render::GetFonts();
    const FVec3 color = GetElementColor(GetSpecies(evolveTo).element);

    // pulse the model faster and faster, then swap it in a flash
    if (!evolveSwapped)
    {
        const Float speed = 4.0f + evolveTimer * 10.0f;
        if (preview.IsCreated())
        {
            preview.squash = std::sin(evolveTimer * speed) * 0.4f;
        }
        if (std::fmod(evolveTimer, 0.25f) < elapsed)
        {
            effects.Spawn(pedestalPosition + FVec3{0.0f, 1.0f, 0.0f}, color, 3.5f, 0.2f, 0.4f, render::Shape::Ring);
        }
        if (evolveTimer > 2.6f)
        {
            evolveSwapped = true;
            Creature &creature = state.creatures[static_cast<size_t>(evolveCreature)];
            Evolve(creature);
            if (state.fieldChild == evolveCreature)
            {
                state.fieldChild = -1;
                RefreshChildModel();
            }
            // an adult that just grew up joins the battle team if there is room
            if (CanBattle(creature) && state.partnerLeft != evolveCreature && state.partnerRight != evolveCreature)
            {
                if (state.partnerLeft < 0)
                {
                    state.partnerLeft = evolveCreature;
                }
                else if (state.partnerRight < 0)
                {
                    state.partnerRight = evolveCreature;
                }
            }
            ShowPreview(evolveCreature);
            effects.Burst(pedestalPosition + FVec3{0.0f, 1.2f, 0.0f}, color, 40, 2.0f);
            effects.Spawn(pedestalPosition + FVec3{0.0f, 1.2f, 0.0f}, FVec3{1.0f, 1.0f, 1.0f}, 0.5f, 6.0f, 0.5f);
            CompleteObjective(OBJECTIVE_EVOLVE);
        }
    }
    else if (preview.IsCreated())
    {
        preview.squash = 0.0f;
    }
    const Float flash = evolveSwapped ? std::max(0.0f, 1.0f - (evolveTimer - 2.6f) * 1.5f) : 0.0f;
    if (flash > 0.0f)
    {
        draw->AddRectFilled(ImVec2(0, 0), display, Rgb(FVec3{1.0f, 1.0f, 1.0f}, flash));
    }
    char text[128];
    if (!evolveSwapped)
    {
        std::snprintf(text, sizeof(text), "%s is evolving...", GetSpecies(evolveFrom).name);
    }
    else
    {
        std::snprintf(text, sizeof(text), "%s evolved into %s!", GetSpecies(evolveFrom).name, GetSpecies(evolveTo).name);
    }
    draw->AddRectFilled(ImVec2(0, display.y - 130), ImVec2(display.x, display.y - 40), IM_COL32(0, 0, 0, 170));
    CenteredText(draw, fonts.title, 46.0f, ImVec2(display.x * 0.5f, display.y - 85), Rgb(color), text);
    if (evolveSwapped && evolveTimer > 3.6f)
    {
        CenteredText(draw, fonts.body, 19.0f, ImVec2(display.x * 0.5f, display.y - 22), IM_COL32(220, 230, 245, 255), "Press Enter");
        if (input::WasPressed(Key::Enter) || input::WasMousePressed(0) || input::WasPressed(Key::Space))
        {
            mode = Mode::Lab;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// battle

void GameScene::StartBattle(const BattleSetup &setup)
{
    child.visible = false;
    child.Apply();
    battle.Start(scene, &state, &world, &effects, &ranger, setup, playerPosition, cameraYaw);
    mode = Mode::Battle;
}

void GameScene::StartPortalBattle()
{
    Bool has_partner = false;
    for (const Int32 slot : {state.partnerLeft, state.partnerRight})
    {
        has_partner |= slot >= 0 && CanBattle(state.creatures[static_cast<size_t>(slot)]);
    }
    if (!has_partner)
    {
        Toast("You need an adult partner to enter the rift.");
        return;
    }
    BattleSetup setup;
    setup.isPortal = true;
    setup.waves = {
        {static_cast<Int32>(SpeciesId::Gloomite), static_cast<Int32>(SpeciesId::Gloomite), static_cast<Int32>(SpeciesId::Gloomite)},
        {static_cast<Int32>(SpeciesId::Shardfang), static_cast<Int32>(SpeciesId::Gloomite), static_cast<Int32>(SpeciesId::Shardfang)},
        {static_cast<Int32>(SpeciesId::Riftmaw)},
    };
    setup.center = world.portalPosition + FVec3{0.0f, 0.0f, -14.0f};
    playerPosition = setup.center + FVec3{0.0f, 0.0f, -8.0f};
    cameraYaw = 0.0f;
    StartBattle(setup);
}

void GameScene::UpdateBattle(const Float elapsed)
{
    const BattleOutcome outcome = battle.Update(elapsed, view);
    battle.DrawHud(view);
    if (outcome == BattleOutcome::Ongoing)
    {
        return;
    }
    const BattleSetup setup = battle.GetSetup();
    playerPosition = battle.GetRangerPosition();
    const BattleRewards rewards = battle.Finish(outcome);
    lastOutcome = outcome;
    resultLines = rewards.lines;
    ranger.visible = true;
    ranger.squash = 0.0f;
    if (outcome == BattleOutcome::Victory)
    {
        resultTitle = setup.isPortal ? "The Rift is sealed!" : "Victory!";
        CompleteObjective(OBJECTIVE_BATTLE);
        if (setup.packId >= 0)
        {
            world.DefeatPack(setup.packId);
        }
        if (setup.isPortal)
        {
            state.portalClosed = true;
            world.SetPortalClosed(true);
            CompleteObjective(OBJECTIVE_PORTAL);
        }
    }
    else
    {
        resultTitle = "Retreat!";
        resultLines.insert(resultLines.begin(), "ARC pulled you back to the Lab. Your Dynamon have recovered.");
        resultLines.push_back("Tip: feed minerals, evolve, and use element advantage (Pyre > Gale > Terra > Pyre).");
        playerPosition = world.labTerminal + FVec3{0.0f, 0.0f, 4.0f};
        // let the pack drift home
        for (VoidPack &pack : world.packs)
        {
            if (pack.id == setup.packId)
            {
                pack.position = pack.home;
            }
        }
    }
    childPosition = playerPosition + FVec3{1.5f, 0.0f, -1.5f};
    activePack = -1;
    mode = Mode::Results;
}

void GameScene::UpdateResults()
{
    UpdateFieldCamera(0.016f);
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const render::Fonts &fonts = render::GetFonts();
    const Float height = 150.0f + resultLines.size() * 28.0f;
    const ImVec2 a(display.x * 0.5f - 340, display.y * 0.5f - height * 0.5f);
    const ImVec2 b(display.x * 0.5f + 340, display.y * 0.5f + height * 0.5f);
    draw->AddRectFilled(a, b, IM_COL32(6, 14, 26, 235), 14.0f);
    draw->AddRect(a, b, IM_COL32(120, 220, 255, 160), 14.0f, 0, 2.0f);
    const FVec3 title_color = lastOutcome == BattleOutcome::Victory ? FVec3{1.0f, 0.88f, 0.45f} : FVec3{1.0f, 0.5f, 0.45f};
    CenteredText(draw, fonts.title, 44.0f, ImVec2(display.x * 0.5f, a.y + 44), Rgb(title_color), resultTitle.c_str());
    Float y = a.y + 90;
    for (const std::string &line : resultLines)
    {
        CenteredText(draw, fonts.body, 19.0f, ImVec2(display.x * 0.5f, y), IM_COL32(225, 235, 250, 255), line.c_str());
        y += 28.0f;
    }
    CenteredText(draw, fonts.small, 15.0f, ImVec2(display.x * 0.5f, b.y - 24), IM_COL32(160, 190, 220, 255), "Press Enter to continue");
    if (input::WasPressed(Key::Enter) || input::WasPressed(Key::Space) || input::WasMousePressed(0))
    {
        if (state.portalClosed && lastOutcome == BattleOutcome::Victory && resultTitle == "The Rift is sealed!")
        {
            mode = Mode::DemoComplete;
            Save();
        }
        else
        {
            mode = Mode::Field;
        }
    }
}

void GameScene::UpdateDemoComplete()
{
    titleAngle += 0.016f * 0.08f;
    const FVec3 focus = world.portalPosition;
    view.eye = focus + FVec3{std::sin(titleAngle) * 30.0f, 14.0f, -std::cos(titleAngle) * 30.0f};
    view.target = focus + FVec3{0.0f, 3.0f, 0.0f};
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const render::Fonts &fonts = render::GetFonts();
    draw->AddRectFilled(ImVec2(0, 0), display, IM_COL32(0, 8, 20, 150));
    CenteredText(draw, fonts.title, 72.0f, ImVec2(display.x * 0.5f, display.y * 0.28f), IM_COL32(140, 240, 255, 255), "DEMO COMPLETE");
    char text[160];
    std::snprintf(text, sizeof(text), "Dynamon in your team: %d     Battles won: %d     Dig sites cleared: %d / %d",
                  static_cast<int>(state.creatures.size()), state.battlesWon, static_cast<int>(state.clearedDigSites.size()),
                  static_cast<int>(world.digSites.size()));
    CenteredText(draw, fonts.body, 19.0f, ImVec2(display.x * 0.5f, display.y * 0.4f), IM_COL32(225, 235, 250, 255), text);
    CenteredText(draw, fonts.body, 19.0f, ImVec2(display.x * 0.5f, display.y * 0.45f), IM_COL32(225, 235, 250, 255),
                 "The rift is sealed and Rift Valley is safe, for now. Thanks for playing!");
    if (MenuButton(draw, ImVec2(display.x * 0.5f, display.y * 0.6f), ImVec2(320, 52), "Keep exploring", true, false) || input::WasPressed(Key::Enter))
    {
        mode = Mode::Field;
    }
    if (MenuButton(draw, ImVec2(display.x * 0.5f, display.y * 0.6f + 66), ImVec2(320, 52), "Title screen", true, false))
    {
        mode = Mode::Title;
    }
}

void GameScene::UpdatePause()
{
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const render::Fonts &fonts = render::GetFonts();
    draw->AddRectFilled(ImVec2(0, 0), display, IM_COL32(0, 6, 14, 150));
    CenteredText(draw, fonts.title, 56.0f, ImVec2(display.x * 0.5f, display.y * 0.22f), IM_COL32(200, 240, 255, 255), "PAUSED");
    const char *labels[] = {"Resume", "Save game", "Controls", "Title screen", "Quit game"};
    Int32 chosen = -1;
    for (Int32 i = 0; i < 5; ++i)
    {
        if (MenuButton(draw, ImVec2(display.x * 0.5f, display.y * 0.36f + i * 64.0f), ImVec2(300, 50), labels[i], true, false))
        {
            chosen = i;
        }
    }
    if (showHelp)
    {
        DrawHelp();
    }
    if (input::WasPressed(Key::M) || input::WasPressed(Key::Escape))
    {
        chosen = 0;
    }
    switch (chosen)
    {
    case 0:
        mode = pauseReturn;
        showHelp = false;
        break;
    case 1:
        Save();
        break;
    case 2:
        showHelp = !showHelp;
        break;
    case 3:
        showHelp = false;
        mode = Mode::Title;
        break;
    case 4:
        core::Application::GetInstance()->Quit();
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// HUD

void GameScene::DrawPrompt(const std::string &text)
{
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImFont *font = render::GetFonts().large;
    const ImVec2 size = font->CalcTextSizeA(24.0f, 4000.0f, 0.0f, text.c_str());
    const ImVec2 center(display.x * 0.5f, display.y * 0.72f);
    draw->AddRectFilled(ImVec2(center.x - size.x * 0.5f - 18, center.y - 22), ImVec2(center.x + size.x * 0.5f + 18, center.y + 22), IM_COL32(5, 15, 28, 210), 22.0f);
    draw->AddRect(ImVec2(center.x - size.x * 0.5f - 18, center.y - 22), ImVec2(center.x + size.x * 0.5f + 18, center.y + 22), IM_COL32(120, 230, 255, 200), 22.0f, 0, 2.0f);
    CenteredText(draw, font, 24.0f, center, IM_COL32(240, 250, 255, 255), text.c_str());
}

void GameScene::DrawObjectives()
{
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const render::Fonts &fonts = render::GetFonts();
    const ImVec2 origin(18.0f, 18.0f);
    draw->AddRectFilled(origin, ImVec2(origin.x + 370, origin.y + 40 + OBJECTIVE_COUNT * 25.0f), IM_COL32(5, 12, 24, 170), 10.0f);
    ShadowText(draw, fonts.large, 22.0f, ImVec2(origin.x + 12, origin.y + 8), IM_COL32(255, 220, 150, 255), "Field Guide");
    Bool first_open = true;
    for (Int32 i = 0; i < OBJECTIVE_COUNT; ++i)
    {
        const Bool done = IsObjectiveDone(static_cast<Objective>(i));
        const ImVec2 p(origin.x + 14, origin.y + 40 + i * 25.0f);
        ImU32 color = IM_COL32(150, 160, 175, 255);
        if (done)
        {
            color = IM_COL32(120, 230, 140, 255);
        }
        else if (first_open)
        {
            color = IM_COL32(255, 255, 255, 255);
            first_open = false;
        }
        draw->AddRect(ImVec2(p.x, p.y + 3), ImVec2(p.x + 14, p.y + 17), color, 3.0f, 0, 2.0f);
        if (done)
        {
            draw->AddLine(ImVec2(p.x + 3, p.y + 10), ImVec2(p.x + 6, p.y + 14), color, 2.5f);
            draw->AddLine(ImVec2(p.x + 6, p.y + 14), ImVec2(p.x + 12, p.y + 5), color, 2.5f);
        }
        draw->AddText(fonts.small, 16.0f, ImVec2(p.x + 24, p.y + 1), color, OBJECTIVE_TEXT[i]);
    }
}

void GameScene::DrawMinimap()
{
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const Float radius = 95.0f;
    const ImVec2 center(display.x - radius - 22.0f, radius + 22.0f);
    const Float scale = radius / 80.0f;
    draw->AddCircleFilled(center, radius + 4, IM_COL32(5, 12, 24, 200), 64);
    draw->AddCircleFilled(center, radius, IM_COL32(40, 80, 50, 200), 64);
    draw->AddCircle(center, radius + 2, IM_COL32(120, 220, 255, 180), 64, 2.0f);
    // map is drawn with the camera's forward pointing up
    const Float c = std::cos(cameraYaw);
    const Float s = std::sin(cameraYaw);
    const auto to_map = [&](const FVec3 &p)
    {
        const Float x = p.x - playerPosition.x;
        const Float z = p.z - playerPosition.z;
        const Float rx = x * c - z * s;
        const Float rz = x * s + z * c;
        ImVec2 out(center.x + rx * scale, center.y - rz * scale);
        const Float dx = out.x - center.x;
        const Float dy = out.y - center.y;
        const Float d = std::sqrt(dx * dx + dy * dy);
        if (d > radius - 6)
        {
            out = ImVec2(center.x + dx / d * (radius - 6), center.y + dy / d * (radius - 6));
        }
        return out;
    };
    const Float edge_c = 0.0f;
    (void)edge_c;
    // lab and portal
    const ImVec2 lab = to_map(world.labTerminal);
    draw->AddRectFilled(ImVec2(lab.x - 6, lab.y - 6), ImVec2(lab.x + 6, lab.y + 6), IM_COL32(90, 230, 255, 255), 2.0f);
    if (!world.portalClosed)
    {
        const ImVec2 portal = to_map(world.portalPosition);
        draw->AddCircleFilled(portal, 7.0f, IM_COL32(240, 80, 220, 255));
        draw->AddCircle(portal, 10.0f + std::sin(time * 4.0f) * 2.0f, IM_COL32(240, 80, 220, 200), 16, 2.0f);
    }
    for (const DigSite &site : world.digSites)
    {
        if (site.cleared || (site.revealTimer <= 0.0f && !site.sensed))
        {
            continue;
        }
        const ImVec2 p = to_map(site.position);
        draw->AddCircleFilled(p, 5.0f, site.kind == DigKind::Fossil ? IM_COL32(255, 210, 70, 255) : IM_COL32(80, 240, 255, 255));
    }
    for (const VoidPack &pack : world.packs)
    {
        if (pack.alive && Distance2D(pack.position, playerPosition) < 45.0f)
        {
            draw->AddCircleFilled(to_map(pack.position), 4.5f, IM_COL32(255, 70, 120, 255));
        }
    }
    // player arrow
    const Float yaw = playerYaw - cameraYaw;
    const ImVec2 tip(center.x + std::sin(yaw) * 10.0f, center.y - std::cos(yaw) * 10.0f);
    const ImVec2 left(center.x + std::sin(yaw + 2.5f) * 7.0f, center.y - std::cos(yaw + 2.5f) * 7.0f);
    const ImVec2 right(center.x + std::sin(yaw - 2.5f) * 7.0f, center.y - std::cos(yaw - 2.5f) * 7.0f);
    draw->AddTriangleFilled(tip, left, right, IM_COL32(255, 255, 255, 255));
    // north marker
    const ImVec2 north = ImVec2(center.x - s * (radius - 2), center.y - c * (radius - 2));
    draw->AddCircleFilled(north, 10.0f, IM_COL32(5, 12, 24, 230));
    CenteredText(draw, render::GetFonts().small, 15.0f, north, IM_COL32(255, 230, 160, 255), "N");
}

void GameScene::DrawFieldHud()
{
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const render::Fonts &fonts = render::GetFonts();
    DrawObjectives();
    DrawMinimap();

    // team panel
    const Float panel_h = 118.0f;
    const ImVec2 a(18.0f, display.y - panel_h - 18.0f);
    draw->AddRectFilled(a, ImVec2(a.x + 330, a.y + panel_h), IM_COL32(5, 12, 24, 180), 10.0f);
    ShadowText(draw, fonts.large, 20.0f, ImVec2(a.x + 12, a.y + 8), IM_COL32(255, 220, 150, 255), "Team");
    const struct
    {
        const char *key;
        Int32 index;
    } slots[] = {{"J", state.partnerLeft}, {"K", state.partnerRight}, {"Field", state.fieldChild}};
    for (Int32 i = 0; i < 3; ++i)
    {
        const Float y = a.y + 38 + i * 25.0f;
        std::string text = std::string("[") + slots[i].key + "]  ";
        FVec3 color{0.6f, 0.62f, 0.68f};
        if (slots[i].index >= 0 && slots[i].index < static_cast<Int32>(state.creatures.size()))
        {
            const Creature &creature = state.creatures[static_cast<size_t>(slots[i].index)];
            text += CreatureLabel(creature);
            color = GetElementColor(GetSpecies(creature.species).element);
            if (CanEvolve(creature))
            {
                text += "   (can evolve!)";
            }
        }
        else
        {
            text += "-";
        }
        draw->AddText(fonts.body, 18.0f, ImVec2(a.x + 14, y), Rgb(color), text.c_str());
    }

    // scanner charge
    const ImVec2 scan(a.x + 345, display.y - 60);
    draw->AddRectFilled(ImVec2(scan.x - 6, scan.y - 8), ImVec2(scan.x + 186, scan.y + 40), IM_COL32(5, 12, 24, 180), 10.0f);
    draw->AddText(fonts.small, 15.0f, scan, IM_COL32(170, 230, 255, 255), scanCooldown > 0.0f ? "[F] Scanner charging" : "[F] Scanner ready");
    Bar(draw, ImVec2(scan.x, scan.y + 20), ImVec2(174, 10), 1.0f - scanCooldown / 3.0f, FVec3{0.3f, 0.9f, 1.0f});

    const char *help = "WASD move   Shift run   RMB drag / Q R turn camera   Wheel zoom   F scan   C child search   E interact   M menu   H help";
    const ImVec2 help_size = fonts.small->CalcTextSizeA(15.0f, 4000.0f, 0.0f, help);
    draw->AddText(fonts.small, 15.0f, ImVec2(display.x - help_size.x - 18.0f, display.y - 26.0f), IM_COL32(200, 215, 235, 190), help);

    // the child's alert bubble
    if (childSpecies >= 0 && (childAlertTimer > 0.0f || childTargetSite >= 0))
    {
        FVec2 p;
        if (WorldToScreen(view, childPosition + FVec3{0.0f, 1.8f, 0.0f}, FVec2{display.x, display.y}, p))
        {
            draw->AddCircleFilled(ImVec2(p.x, p.y), 15.0f, IM_COL32(255, 230, 90, 240));
            CenteredText(draw, fonts.large, 24.0f, ImVec2(p.x, p.y), IM_COL32(40, 30, 10, 255), "!");
        }
    }
    // beacon labels
    for (const DigSite &site : world.digSites)
    {
        if (site.cleared || (site.revealTimer <= 0.0f && !site.sensed))
        {
            continue;
        }
        FVec2 p;
        const Float distance = Distance2D(site.position, playerPosition);
        if (distance < 60.0f && WorldToScreen(view, site.position + FVec3{0.0f, 6.4f, 0.0f}, FVec2{display.x, display.y}, p))
        {
            char text[64];
            std::snprintf(text, sizeof(text), "%s  %dm", site.kind == DigKind::Fossil ? "Fossil" : "Minerals", static_cast<int>(distance));
            CenteredText(draw, fonts.small, 15.0f, ImVec2(p.x, p.y), site.kind == DigKind::Fossil ? IM_COL32(255, 220, 110, 255) : IM_COL32(120, 240, 255, 255), text);
        }
    }
}

void GameScene::DrawToasts(const Float elapsed)
{
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImFont *font = render::GetFonts().body;
    Float y = mode == Mode::Battle ? 110.0f : 24.0f;
    for (ToastEntry &toast : toasts)
    {
        toast.timer -= elapsed;
        const Float alpha = std::clamp(toast.timer, 0.0f, 1.0f);
        const ImVec2 size = font->CalcTextSizeA(19.0f, 4000.0f, 0.0f, toast.text.c_str());
        const ImVec2 a(display.x * 0.5f - size.x * 0.5f - 14, y);
        draw->AddRectFilled(a, ImVec2(display.x * 0.5f + size.x * 0.5f + 14, y + 32), Rgb(FVec3{0.02f, 0.06f, 0.12f}, 0.85f * alpha), 8.0f);
        draw->AddText(font, 19.0f, ImVec2(a.x + 14, y + 6), Rgb(FVec3{0.92f, 0.97f, 1.0f}, alpha), toast.text.c_str());
        y += 38.0f;
    }
    toasts.erase(std::remove_if(toasts.begin(), toasts.end(), [](const ToastEntry &t) { return t.timer <= 0.0f; }), toasts.end());
}

void GameScene::DrawDialogue()
{
    if (dialogue.empty())
    {
        return;
    }
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const render::Fonts &fonts = render::GetFonts();
    const ImVec2 a(display.x * 0.5f - 460, display.y - 200);
    const ImVec2 b(display.x * 0.5f + 460, display.y - 70);
    draw->AddRectFilled(a, b, IM_COL32(4, 12, 24, 235), 14.0f);
    draw->AddRect(a, b, IM_COL32(110, 220, 255, 200), 14.0f, 0, 2.0f);
    // ARC portrait: a little floating drone
    const ImVec2 face(a.x + 60, a.y + 65);
    draw->AddCircleFilled(face, 38.0f, IM_COL32(20, 60, 90, 255));
    draw->AddCircle(face, 38.0f, IM_COL32(110, 230, 255, 255), 32, 3.0f);
    const Float blink = std::fmod(time, 3.5f) < 0.12f ? 2.0f : 10.0f;
    draw->AddRectFilled(ImVec2(face.x - 18, face.y - blink * 0.5f), ImVec2(face.x - 6, face.y + blink * 0.5f), IM_COL32(150, 245, 255, 255), 3.0f);
    draw->AddRectFilled(ImVec2(face.x + 6, face.y - blink * 0.5f), ImVec2(face.x + 18, face.y + blink * 0.5f), IM_COL32(150, 245, 255, 255), 3.0f);
    const std::string &line = dialogue[dialogueIndex];
    draw->AddText(fonts.body, 20.0f, ImVec2(a.x + 120, a.y + 22), IM_COL32(235, 245, 255, 255), line.c_str(), nullptr, b.x - a.x - 150);
    char counter[48];
    std::snprintf(counter, sizeof(counter), "%d / %d   Enter", static_cast<int>(dialogueIndex + 1), static_cast<int>(dialogue.size()));
    draw->AddText(fonts.small, 15.0f, ImVec2(b.x - 130, b.y - 26), IM_COL32(150, 200, 230, 255), counter);
}

void GameScene::DrawHelp()
{
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(620, 0));
    ImGui::PushFont(render::GetFonts().body, 19.0f);
    ImGui::Begin("Controls", &showHelp, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
    ImGui::SeparatorText("Field");
    ImGui::BulletText("WASD / arrows: move     Shift: run");
    ImGui::BulletText("Right mouse drag, Q / R: turn camera     Wheel: zoom");
    ImGui::BulletText("F: scanner pulse, reveals buried signals nearby");
    ImGui::BulletText("C: send your child Dynamon to sniff out a signal");
    ImGui::BulletText("E: excavate / use Lab terminal / approach the portal");
    ImGui::BulletText("M or Esc: pause menu     H: this help");
    ImGui::SeparatorText("Excavation");
    ImGui::BulletText("1 Drill (hold), 2 Chisel (click), 3 Sonar (click)");
    ImGui::BulletText("Uncover the find without striking it once exposed");
    ImGui::SeparatorText("Battle");
    ImGui::BulletText("WASD: move the ranger     Space / Shift: dash (dodges)");
    ImGui::BulletText("J / K: left / right partner attacks (hold to charge)");
    ImGui::BulletText("L: Surge, a combined attack when the gauge is full");
    ImGui::BulletText("Tab: switch target     Q / E: swap in a reserve");
    ImGui::SeparatorText("Lab");
    ImGui::BulletText("Awaken fossils, feed minerals, evolve, pick your team");
    ImGui::End();
    ImGui::PopFont();
}

// ---------------------------------------------------------------------------------------------
// automated screenshots: -AutoTest <directory>

void GameScene::UpdateAutoTest(const Float elapsed)
{
    (void)elapsed;
    autoFrame += 1;
    if (screenshot.has_value())
    {
        if (screenshot->wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        {
            return;
        }
        resource::RawTexture texture = screenshot->get();
        screenshot.reset();
        // OpenGL rows start at the bottom
        const size_t row = static_cast<size_t>(texture.width) * texture.nrOfChannels;
        std::vector<unsigned char> buffer(row);
        for (Int32 y = 0; y < texture.height / 2; ++y)
        {
            unsigned char *top = texture.pixels.data() + y * row;
            unsigned char *bottom = texture.pixels.data() + (texture.height - 1 - y) * row;
            std::memcpy(buffer.data(), top, row);
            std::memcpy(top, bottom, row);
            std::memcpy(bottom, buffer.data(), row);
        }
        resource::AssetManager::GetInstance()->Write<resource::RawTexture>(
            resource::AssetPath{screenshotPath, false},
            resource::AssetTraits{resource::GetExtensionHash(".png"), screenshotPath}, texture
        );
        LOGINFO("AutoTest wrote %s", screenshotPath.c_str());
        autoStep += 1;
        autoFrame = 0;
        return;
    }
    const auto capture = [this](const char *name)
    {
        std::error_code error;
        std::filesystem::create_directories(autoTestDirectory, error);
        screenshotPath = autoTestDirectory + "/" + name + ".png";
        screenshot = graphics::Renderer::GetInstance()->RequestScreenshot();
    };
    switch (autoStep)
    {
    case 0:
        if (autoFrame == 60)
        {
            capture("01_title");
        }
        break;
    case 1:
        if (autoFrame == 1)
        {
            StartNewGame();
        }
        if (autoFrame == 40)
        {
            capture("02_field_dialogue");
        }
        break;
    case 2:
        if (autoFrame == 1)
        {
            dialogue.clear();
            playerPosition = FVec3{16.0f, 0.0f, 10.0f};
            world.Scan(FVec3{22.0f, 0.0f, 16.0f}, effects);
            CompleteObjective(OBJECTIVE_SCAN);
        }
        if (autoFrame == 50)
        {
            capture("03_field_scan");
        }
        break;
    case 3:
        if (autoFrame == 1)
        {
            BeginExcavation(world.digSites[0]);
        }
        if (autoFrame == 20)
        {
            capture("04_excavation");
        }
        break;
    case 4:
        if (autoFrame == 1)
        {
            mode = Mode::Field;
            state.fossils.push_back(Fossil{static_cast<Int32>(SpeciesId::Zephlit), 88});
            state.minerals.fill(3);
            OpenLab();
        }
        if (autoFrame == 60)
        {
            capture("05_lab");
        }
        break;
    case 5:
        if (autoFrame == 1)
        {
            activeFossil = 0;
            awakening.Begin(static_cast<Int32>(SpeciesId::Zephlit), 88);
            mode = Mode::Awaken;
        }
        if (autoFrame == 40)
        {
            capture("06_awaken");
        }
        break;
    case 6:
        if (autoFrame == 1)
        {
            mode = Mode::Lab;
            state.creatures[1].evo = 100;
            evolveCreature = 1;
            evolveFrom = state.creatures[1].species;
            evolveTo = GetSpecies(evolveFrom).evolvesInto;
            evolveTimer = 0.0f;
            evolveSwapped = false;
            labSelected = 1;
            mode = Mode::Evolve;
        }
        if (autoFrame == 230)
        {
            capture("07_evolved");
        }
        break;
    case 7:
        if (autoFrame == 1)
        {
            mode = Mode::Evolve;
            CloseLab();
            playerPosition = FVec3{24.0f, 0.0f, -2.0f};
            BattleSetup setup;
            setup.waves = {{static_cast<Int32>(SpeciesId::Gloomite), static_cast<Int32>(SpeciesId::Shardfang), static_cast<Int32>(SpeciesId::Gloomite)}};
            setup.packId = 0;
            setup.center = FVec3{28.0f, 0.0f, 2.0f};
            StartBattle(setup);
        }
        if (autoFrame == 120)
        {
            capture("08_battle");
        }
        break;
    case 8:
        if (autoFrame == 1)
        {
            battle.Finish(BattleOutcome::Defeat);
            mode = Mode::Field;
            StartPortalBattle();
        }
        if (autoFrame == 90)
        {
            capture("09_portal_battle");
        }
        break;
    case 9:
        if (autoFrame == 1)
        {
            battle.Finish(BattleOutcome::Defeat);
            mode = Mode::Field;
            playerPosition = FVec3{0.0f, 0.0f, 40.0f};
            cameraYaw = 0.0f;
        }
        if (autoFrame == 60)
        {
            capture("10_portal_view");
        }
        break;
    default:
        core::Application::GetInstance()->Quit();
        break;
    }
}
} // namespace dynamon
