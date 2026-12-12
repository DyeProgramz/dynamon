#pragma once
#include "game/data.h"

#include "compiled/warning_off.h"
#include <array>
#include <string>
#include <vector>
#include "compiled/warning_on.h"

namespace dynamon
{
struct Creature
{
    Int32 species = 0;
    Int32 level = 1;
    Int32 xp = 0;
    Int32 bonusHp = 0;   // from minerals and awakening quality
    Int32 bonusAtk = 0;
    Int32 bonusDef = 0;
    Int32 evo = 0;       // 0..100 evolution energy
    Int32 hp = 0;        // current hp, refilled after battles
};

struct Fossil
{
    Int32 species = 0;   // the child it will awaken into
    Int32 quality = 100; // 0..100, from how carefully it was excavated
};

struct GameState
{
    std::vector<Creature> creatures;
    std::vector<Fossil> fossils;
    std::array<Int32, MINERAL_COUNT> minerals{};
    // Indices into creatures, -1 when empty
    Int32 partnerLeft = -1;
    Int32 partnerRight = -1;
    Int32 fieldChild = -1;
    std::vector<Int32> clearedDigSites;  // dig site ids already excavated
    std::vector<Int32> defeatedPacks;    // packs defeated (they respawn on load)
    Bool portalClosed = false;
    Int32 objective = 0;
    Float playerX = 0.0f;
    Float playerZ = 6.0f;
    Int32 battlesWon = 0;
};

[[nodiscard]]
Int32 GetMaxHp(const Creature &creature);
[[nodiscard]]
Int32 GetAtk(const Creature &creature);
[[nodiscard]]
Int32 GetDef(const Creature &creature);
[[nodiscard]]
Int32 GetXpToNext(const Creature &creature);
// Returns true when the creature levelled up at least once.
Bool AddXp(Creature &creature, const Int32 amount);
[[nodiscard]]
Bool CanEvolve(const Creature &creature);
// Evolves in place, keeping bonuses; returns false if it cannot evolve.
Bool Evolve(Creature &creature);
[[nodiscard]]
Bool CanBattle(const Creature &creature);
// Applies one mineral. Returns a short description of what changed.
std::string Feed(Creature &creature, const Int32 mineral);
[[nodiscard]]
Creature AwakenFossil(const Fossil &fossil, const Float resonance);

[[nodiscard]]
GameState CreateNewGame();
[[nodiscard]]
std::string GetSavePath();
Bool SaveGame(const GameState &state);
Bool LoadGame(GameState &state);
[[nodiscard]]
Bool HasSaveGame();
} // namespace dynamon
