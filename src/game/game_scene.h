#pragma once
#include "ecs/core/scene_runner.h"
#include "ecs/core/types.h"
#include "game/battle.h"
#include "game/common.h"
#include "game/minigames.h"
#include "game/state.h"
#include "game/world.h"
#include "render/model.h"
#include "resource/raw_texture.h"

#include "compiled/warning_off.h"
#include <future>
#include <optional>
#include <string>
#include <vector>
#include "compiled/warning_on.h"

namespace dynamon
{
enum class Mode
{
    Title,
    Field,
    Dig,
    Lab,
    Awaken,
    Evolve,
    Battle,
    Results,
    Pause,
    DemoComplete
};

enum Objective : Int32
{
    OBJECTIVE_SCAN = 0,
    OBJECTIVE_EXCAVATE,
    OBJECTIVE_AWAKEN,
    OBJECTIVE_FEED,
    OBJECTIVE_EVOLVE,
    OBJECTIVE_BATTLE,
    OBJECTIVE_PORTAL,
    OBJECTIVE_COUNT
};

class GameScene final : public ecs::SceneRunner
{
  public:
    explicit GameScene(ecs::Scene *scene);
    void Update(const double elapsed_seconds) override;

  private:
    // setup
    void Setup();
    void CreateCameraAndLights();
    void StartNewGame();
    Bool ContinueGame();
    void ApplyStateToWorld();
    void RefreshChildModel();

    // modes
    void UpdateTitle(const Float elapsed);
    void UpdateField(const Float elapsed);
    void UpdateFieldCamera(const Float elapsed);
    void UpdateChild(const Float elapsed);
    void UpdateLab(const Float elapsed);
    void UpdateEvolve(const Float elapsed);
    void UpdateBattle(const Float elapsed);
    void UpdateResults();
    void UpdatePause();
    void UpdateDemoComplete();
    void StartBattle(const BattleSetup &setup);
    void StartPortalBattle();
    void BeginExcavation(DigSite &site);
    void FinishExcavation();
    void OpenLab();
    void CloseLab();
    void ShowPreview(const Int32 creature_index);

    // ui
    void DrawFieldHud();
    void DrawMinimap();
    void DrawObjectives();
    void DrawToasts(const Float elapsed);
    void DrawDialogue();
    void DrawHelp();
    void DrawLabWindow();
    void DrawPrompt(const std::string &text);
    void Toast(const std::string &text);
    void Say(const std::vector<std::string> &lines);
    void CompleteObjective(const Objective objective);
    [[nodiscard]]
    Bool IsObjectiveDone(const Objective objective) const;
    void Save();

    // camera / screenshots
    void ApplyCamera();
    void UpdateAutoTest(const Float elapsed);

    Bool initialized = false;
    Mode mode = Mode::Title;
    Mode pauseReturn = Mode::Field;
    GameState state;
    World world;
    Effects effects;
    Battle battle;
    Excavation excavation;
    Awakening awakening;

    ecs::EntityID cameraEntity = ecs::INVALID_ENTITY_ID;
    CameraView view;
    Float cameraYaw = 0.0f;
    Float cameraPitch = 0.42f;
    Float cameraDistance = 9.5f;
    Float titleAngle = 0.0f;

    render::Model ranger;
    FVec3 playerPosition{0.0f, 0.0f, 6.0f};
    Float playerYaw = 0.0f;
    Float playerMoving = 0.0f;

    render::Model child;
    Int32 childSpecies = -1;
    FVec3 childPosition{1.5f, 0.0f, 4.0f};
    Float childYaw = 0.0f;
    Int32 childTargetSite = -1;
    Float childAlertTimer = 0.0f;

    render::Model pedestal;
    render::Model preview;
    Int32 previewCreature = -1;
    Int32 previewSpecies = -1;
    FVec3 pedestalPosition{-5.0f, 0.0f, -6.5f};

    Int32 activeDigSite = -1;
    Int32 activeFossil = -1;
    Int32 activePack = -1;
    Int32 labSelected = 0;
    Int32 labTab = 0;
    Float scanCooldown = 0.0f;
    Float time = 0.0f;

    Int32 evolveCreature = -1;
    Int32 evolveFrom = -1;
    Int32 evolveTo = -1;
    Float evolveTimer = 0.0f;
    Bool evolveSwapped = false;

    Bool showHelp = false;
    Bool confirmPortal = false;
    struct ToastEntry
    {
        std::string text;
        Float timer = 0.0f;
    };
    std::vector<ToastEntry> toasts;
    std::vector<std::string> dialogue;
    size_t dialogueIndex = 0;
    std::vector<std::string> resultLines;
    std::string resultTitle;
    BattleOutcome lastOutcome = BattleOutcome::Ongoing;

    // automated screenshot run (-AutoTest <dir>)
    Int32 autoFrame = 0;
    Int32 autoStep = 0;
    std::optional<std::future<resource::RawTexture>> screenshot;
    std::string screenshotPath;
};
} // namespace dynamon
