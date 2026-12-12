#pragma once
#include "primitive/fvec3.h"

#include "compiled/warning_off.h"
#include <array>
#include "compiled/warning_on.h"

namespace dynamon
{
// Three elements in a cycle: Pyre beats Gale, Gale beats Terra, Terra beats Pyre.
enum class Element
{
    Pyre,
    Gale,
    Terra,
    Void,  // enemies; neutral against everything
    Count
};

enum class Stage
{
    Child,   // cannot battle, helps search in the field
    Adult,   // battles
    Evolved, // battles, strongest form
    Enemy
};

enum class BodyShape
{
    Quadruped,
    Biped,
    Floater
};

struct BodyPlan
{
    BodyShape shape = BodyShape::Quadruped;
    FVec3 primary;
    FVec3 secondary;
    FVec3 accent;     // glowing parts
    Int32 horns = 0;  // 0..3
    Bool wings = false;
    Bool tail = true;
    Bool spikes = false;
};

struct SpeciesInfo
{
    const char *name;
    Element element;
    Stage stage;
    Int32 evolvesInto;  // species index, -1 if none
    Int32 baseHp;
    Int32 baseAtk;
    Int32 baseDef;
    Float speed;        // battle movement speed
    Float size;         // model scale
    const char *description;
    BodyPlan body;
};

enum class SpeciesId : Int32
{
    Cindrel,
    Pyrovane,
    Solvarion,
    Zephlit,
    Galeclaw,
    Tempestral,
    Mossk,
    Bouldrake,
    Terragon,
    Gloomite,
    Shardfang,
    Riftmaw,
    Count
};

constexpr Int32 SPECIES_COUNT = static_cast<Int32>(SpeciesId::Count);

[[nodiscard]]
const SpeciesInfo &GetSpecies(const Int32 index);
[[nodiscard]]
inline const SpeciesInfo &GetSpecies(const SpeciesId id)
{
    return GetSpecies(static_cast<Int32>(id));
}

struct MineralInfo
{
    const char *name;
    Int32 hp;
    Int32 atk;
    Int32 def;
    Int32 evo;          // evolution energy
    Int32 element;      // Element index it resonates with, -1 = any
    const char *description;
    FVec3 color;
};

enum class MineralId : Int32
{
    EmberQuartz,
    TideQuartz,
    MossQuartz,
    PyreCrystal,
    GaleCrystal,
    TerraCrystal,
    PrismCore,
    Count
};

constexpr Int32 MINERAL_COUNT = static_cast<Int32>(MineralId::Count);

[[nodiscard]]
const MineralInfo &GetMineral(const Int32 index);

[[nodiscard]]
const char *GetElementName(const Element element);
[[nodiscard]]
FVec3 GetElementColor(const Element element);
// Damage multiplier when attacker hits defender.
[[nodiscard]]
Float GetElementMultiplier(const Element attacker, const Element defender);
[[nodiscard]]
const char *GetStageName(const Stage stage);
} // namespace dynamon
