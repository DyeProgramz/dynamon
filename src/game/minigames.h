#pragma once
#include "game/data.h"
#include "primitive/fvec2.h"

#include "compiled/warning_off.h"
#include <array>
#include <random>
#include <string>
#include <vector>
#include "compiled/warning_on.h"

namespace dynamon
{
enum class MinigameResult
{
    Ongoing,
    Finished,
    Cancelled
};

// Dig a fossil or minerals out of layered rock. Drill is fast but can damage what it
// uncovers, the chisel is slow and gentle, sonar shows what is hidden for a moment.
class Excavation
{
  public:
    static constexpr Int32 WIDTH = 13;
    static constexpr Int32 HEIGHT = 9;

    void Begin(const Bool is_fossil, const Int32 fossil_species, const UInt32 seed);
    MinigameResult Update(const Float elapsed);

    // results
    Bool isFossil = false;
    Int32 fossilSpecies = 0;
    Int32 quality = 100;
    std::vector<Int32> minerals;
    std::string summary;

  private:
    enum class Tool
    {
        Drill,
        Chisel,
        Sonar
    };
    struct Cell
    {
        Int32 depth = 3;
        Bool fossil = false;
        Int32 gem = -1;       // mineral index
        Bool gemBroken = false;
        Bool collected = false;
    };
    struct Chip
    {
        FVec2 position;
        FVec2 velocity;
        Float life = 0.0f;
        UInt32 color = 0;
    };
    Cell &At(const Int32 x, const Int32 y);
    void Hit(const Int32 x, const Int32 y, const Bool drill, const FVec2 &screen);
    void Finish(const Bool timed_out);
    [[nodiscard]]
    Bool IsComplete();

    std::array<Cell, WIDTH * HEIGHT> cells{};
    std::vector<Chip> chips;
    std::mt19937 random{1};
    Tool tool = Tool::Chisel;
    Float timeLeft = 60.0f;
    Float timeTotal = 60.0f;
    Float integrity = 100.0f;
    Float drillTick = 0.0f;
    Float sonarTimer = 0.0f;
    Float sonarCooldown = 0.0f;
    Float shake = 0.0f;
    Float doneTimer = -1.0f;
    Bool finished = false;
    Int32 fossilCells = 0;
};

// Wake a fossil by holding a resonance needle inside a drifting target band.
class Awakening
{
  public:
    void Begin(const Int32 species, const Int32 quality);
    MinigameResult Update(const Float elapsed);
    [[nodiscard]]
    Float GetScore() const;

    Int32 species = 0;

  private:
    Float needle = 0.0f;
    Float velocity = 0.0f;
    Float bandCenter = 0.5f;
    Float bandWidth = 0.16f;
    Float resonance = 0.0f;  // 0..1, wakes at 1
    Float timeInBand = 0.0f;
    Float timeTotal = 0.0f;
    Float timeLeft = 25.0f;
    Float time = 0.0f;
    Int32 quality = 100;
    Float doneTimer = -1.0f;
};
} // namespace dynamon
