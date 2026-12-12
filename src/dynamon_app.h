#pragma once
#include "ecs/core/game_application.h"

#include "compiled/warning_off.h"
#include <memory>
#include "compiled/warning_on.h"

namespace ecs
{
struct Scene;
}

class DynamonApp final : public GameApplication
{
  public:
    DynamonApp();
    ~DynamonApp() override;
    Bool DerrivedInitialize() override;
    Bool UpdateLoop(const Double elapsed_seconds) override;

  private:
    std::unique_ptr<ecs::Scene> ecsScene;
};
