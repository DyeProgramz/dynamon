#pragma once
#include "game/data.h"
#include "render/model.h"

namespace dynamon
{
// Builds the model for a species into an empty, created Model.
void BuildCreatureModel(render::Model &model, const Int32 species);
// The player character: a field ranger in an excavation suit.
void BuildRangerModel(render::Model &model);
} // namespace dynamon
