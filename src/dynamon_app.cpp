#include "dynamon_app.h"
#include "game/game_scene.h"
#include "core/scene_manager.h"
#include "ecs/core/scene.h"

DynamonApp::DynamonApp() = default;
DynamonApp::~DynamonApp() = default;

Bool DynamonApp::DerrivedInitialize()
{
    ecsScene = std::make_unique<ecs::Scene>();
    core::SceneManager::GetInstance()->AddScene("Dynamon", new dynamon::GameScene(ecsScene.get()));
    return true;
}

Bool DynamonApp::UpdateLoop(const Double)
{
    return true;
}
