#include "game/data.h"

namespace dynamon
{
namespace
{
// clang-format off
const std::array<SpeciesInfo, SPECIES_COUNT> SPECIES = {{
    // ---- Pyre line ----
    {"Cindrel", Element::Pyre, Stage::Child, 1, 30, 6, 5, 4.5f, 0.55f,
     "A coal-bellied pup. Its back warms when buried signals are near.",
     {BodyShape::Quadruped, {0.92f, 0.38f, 0.16f}, {0.98f, 0.82f, 0.45f}, {1.0f, 0.55f, 0.1f}, 0, false, true, false}},
    {"Pyrovane", Element::Pyre, Stage::Adult, 2, 70, 16, 10, 6.5f, 1.0f,
     "Its horn vanes channel heat into short, searing lunges.",
     {BodyShape::Quadruped, {0.82f, 0.22f, 0.10f}, {0.30f, 0.12f, 0.08f}, {1.0f, 0.6f, 0.15f}, 2, false, true, true}},
    {"Solvarion", Element::Pyre, Stage::Evolved, -1, 110, 26, 16, 7.0f, 1.3f,
     "A crowned blaze-beast whose mane burns like a small sunrise.",
     {BodyShape::Quadruped, {0.95f, 0.45f, 0.08f}, {0.98f, 0.88f, 0.55f}, {1.0f, 0.85f, 0.3f}, 3, true, true, true}},
    // ---- Gale line ----
    {"Zephlit", Element::Gale, Stage::Child, 4, 26, 5, 5, 5.0f, 0.55f,
     "A downy floater that hums at the pitch of hidden crystals.",
     {BodyShape::Floater, {0.55f, 0.85f, 0.95f}, {0.95f, 0.98f, 1.0f}, {0.4f, 0.95f, 1.0f}, 0, true, false, false}},
    {"Galeclaw", Element::Gale, Stage::Adult, 5, 62, 18, 8, 7.5f, 1.0f,
     "Quick and lean, it slashes with blades of compressed air.",
     {BodyShape::Biped, {0.30f, 0.62f, 0.85f}, {0.88f, 0.94f, 0.98f}, {0.45f, 1.0f, 1.0f}, 1, true, true, false}},
    {"Tempestral", Element::Gale, Stage::Evolved, -1, 100, 30, 13, 8.5f, 1.3f,
     "Storm fronts gather where it spreads its four great wings.",
     {BodyShape::Biped, {0.22f, 0.40f, 0.78f}, {0.85f, 0.95f, 1.0f}, {0.6f, 0.95f, 1.0f}, 2, true, true, true}},
    // ---- Terra line ----
    {"Mossk", Element::Terra, Stage::Child, 7, 36, 5, 7, 3.8f, 0.55f,
     "A pebble-shelled sprout. It naps on top of buried minerals.",
     {BodyShape::Quadruped, {0.45f, 0.62f, 0.30f}, {0.55f, 0.45f, 0.32f}, {0.6f, 1.0f, 0.35f}, 0, false, false, false}},
    {"Bouldrake", Element::Terra, Stage::Adult, 8, 85, 14, 15, 5.0f, 1.05f,
     "Heavy and patient, it shrugs off blows with its slab-plated back.",
     {BodyShape::Quadruped, {0.40f, 0.50f, 0.28f}, {0.48f, 0.44f, 0.40f}, {0.55f, 1.0f, 0.4f}, 1, false, true, true}},
    {"Terragon", Element::Terra, Stage::Evolved, -1, 135, 23, 24, 5.5f, 1.35f,
     "A walking ridge of stone and root; the ground shakes when it charges.",
     {BodyShape::Biped, {0.36f, 0.46f, 0.24f}, {0.52f, 0.46f, 0.38f}, {0.65f, 1.0f, 0.45f}, 3, false, true, true}},
    // ---- Voidlings (enemies) ----
    {"Gloomite", Element::Void, Stage::Enemy, -1, 34, 7, 4, 5.5f, 0.7f,
     "A small Voidling that swarms anything carrying light.",
     {BodyShape::Floater, {0.16f, 0.10f, 0.24f}, {0.30f, 0.16f, 0.40f}, {0.95f, 0.2f, 0.85f}, 0, false, false, true}},
    {"Shardfang", Element::Void, Stage::Enemy, -1, 70, 11, 8, 6.0f, 1.0f,
     "A crystal-backed Voidling that charges in straight lines.",
     {BodyShape::Quadruped, {0.14f, 0.08f, 0.20f}, {0.35f, 0.18f, 0.45f}, {1.0f, 0.25f, 0.7f}, 2, false, true, true}},
    {"Riftmaw", Element::Void, Stage::Enemy, -1, 420, 16, 12, 3.5f, 2.1f,
     "The rift's guardian. It slams the ground and calls Gloomites to its side.",
     {BodyShape::Biped, {0.12f, 0.06f, 0.18f}, {0.28f, 0.12f, 0.36f}, {1.0f, 0.15f, 0.55f}, 3, true, true, true}},
}};

const std::array<MineralInfo, MINERAL_COUNT> MINERALS = {{
    {"Ember Quartz", 0, 3, 0, 8, -1, "Raises attack. A little evolution energy.", {0.95f, 0.35f, 0.25f}},
    {"Tide Quartz", 0, 0, 3, 8, -1, "Raises defense. A little evolution energy.", {0.30f, 0.55f, 0.98f}},
    {"Moss Quartz", 8, 0, 0, 8, -1, "Raises health. A little evolution energy.", {0.40f, 0.90f, 0.40f}},
    {"Pyre Crystal", 4, 2, 1, 30, static_cast<Int32>(Element::Pyre), "Rich energy for Pyre Dynamon (weak for others).", {1.0f, 0.55f, 0.1f}},
    {"Gale Crystal", 4, 2, 1, 30, static_cast<Int32>(Element::Gale), "Rich energy for Gale Dynamon (weak for others).", {0.4f, 0.95f, 1.0f}},
    {"Terra Crystal", 4, 2, 1, 30, static_cast<Int32>(Element::Terra), "Rich energy for Terra Dynamon (weak for others).", {0.6f, 1.0f, 0.35f}},
    {"Prism Core", 10, 4, 4, 60, -1, "A rare core. Large boost to everything.", {0.95f, 0.9f, 1.0f}},
}};
// clang-format on
} // namespace

const SpeciesInfo &GetSpecies(const Int32 index)
{
    if (index < 0 || index >= SPECIES_COUNT)
    {
        return SPECIES[0];
    }
    return SPECIES[static_cast<size_t>(index)];
}

const MineralInfo &GetMineral(const Int32 index)
{
    if (index < 0 || index >= MINERAL_COUNT)
    {
        return MINERALS[0];
    }
    return MINERALS[static_cast<size_t>(index)];
}

const char *GetElementName(const Element element)
{
    switch (element)
    {
    case Element::Pyre:
        return "Pyre";
    case Element::Gale:
        return "Gale";
    case Element::Terra:
        return "Terra";
    case Element::Void:
        return "Void";
    case Element::Count:
        break;
    }
    return "?";
}

FVec3 GetElementColor(const Element element)
{
    switch (element)
    {
    case Element::Pyre:
        return {1.0f, 0.5f, 0.15f};
    case Element::Gale:
        return {0.4f, 0.9f, 1.0f};
    case Element::Terra:
        return {0.55f, 0.95f, 0.35f};
    case Element::Void:
        return {0.9f, 0.25f, 0.85f};
    case Element::Count:
        break;
    }
    return {1.0f, 1.0f, 1.0f};
}

Float GetElementMultiplier(const Element attacker, const Element defender)
{
    if (attacker == Element::Void || defender == Element::Void)
    {
        return 1.0f;
    }
    const Int32 a = static_cast<Int32>(attacker);
    const Int32 d = static_cast<Int32>(defender);
    if ((a + 1) % 3 == d)
    {
        return 1.5f;  // attacker beats defender
    }
    if ((d + 1) % 3 == a)
    {
        return 0.7f;
    }
    return 1.0f;
}

const char *GetStageName(const Stage stage)
{
    switch (stage)
    {
    case Stage::Child:
        return "Child";
    case Stage::Adult:
        return "Adult";
    case Stage::Evolved:
        return "Evolved";
    case Stage::Enemy:
        return "Voidling";
    }
    return "?";
}
} // namespace dynamon
