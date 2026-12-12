#include "game/state.h"

#include "utils/logger.h"

#include "compiled/warning_off.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include "compiled/warning_on.h"

namespace dynamon
{
Int32 GetMaxHp(const Creature &creature)
{
    const SpeciesInfo &info = GetSpecies(creature.species);
    return info.baseHp + creature.bonusHp + (creature.level - 1) * (info.baseHp / 8 + 2);
}

Int32 GetAtk(const Creature &creature)
{
    const SpeciesInfo &info = GetSpecies(creature.species);
    return info.baseAtk + creature.bonusAtk + (creature.level - 1) * (info.baseAtk / 8 + 1);
}

Int32 GetDef(const Creature &creature)
{
    const SpeciesInfo &info = GetSpecies(creature.species);
    return info.baseDef + creature.bonusDef + (creature.level - 1) * (info.baseDef / 8 + 1);
}

Int32 GetXpToNext(const Creature &creature)
{
    return 20 + creature.level * 15;
}

Bool AddXp(Creature &creature, const Int32 amount)
{
    Bool levelled = false;
    creature.xp += amount;
    while (creature.xp >= GetXpToNext(creature) && creature.level < 30)
    {
        creature.xp -= GetXpToNext(creature);
        creature.level += 1;
        levelled = true;
    }
    return levelled;
}

Bool CanEvolve(const Creature &creature)
{
    return creature.evo >= 100 && GetSpecies(creature.species).evolvesInto >= 0;
}

Bool Evolve(Creature &creature)
{
    if (!CanEvolve(creature))
    {
        return false;
    }
    creature.species = GetSpecies(creature.species).evolvesInto;
    creature.evo = 0;
    creature.hp = GetMaxHp(creature);
    return true;
}

Bool CanBattle(const Creature &creature)
{
    const Stage stage = GetSpecies(creature.species).stage;
    return stage == Stage::Adult || stage == Stage::Evolved;
}

std::string Feed(Creature &creature, const Int32 mineral_index)
{
    const MineralInfo &mineral = GetMineral(mineral_index);
    const SpeciesInfo &species = GetSpecies(creature.species);
    Int32 evo = mineral.evo;
    if (mineral.element >= 0 && mineral.element != static_cast<Int32>(species.element))
    {
        evo = evo / 4;  // wrong element crystals carry little usable energy
    }
    if (species.stage == Stage::Adult)
    {
        evo = (evo * 3) / 5;  // adults need more energy to evolve again
    }
    if (species.evolvesInto < 0)
    {
        evo = 0;
    }
    creature.bonusHp += mineral.hp;
    creature.bonusAtk += mineral.atk;
    creature.bonusDef += mineral.def;
    creature.evo = std::min(100, creature.evo + evo);
    creature.hp = GetMaxHp(creature);

    std::string text = std::string(species.name) + " ate " + mineral.name + ":";
    if (mineral.hp > 0)
    {
        text += " HP+" + std::to_string(mineral.hp);
    }
    if (mineral.atk > 0)
    {
        text += " ATK+" + std::to_string(mineral.atk);
    }
    if (mineral.def > 0)
    {
        text += " DEF+" + std::to_string(mineral.def);
    }
    if (evo > 0)
    {
        text += " EVO+" + std::to_string(evo);
    }
    return text;
}

Creature AwakenFossil(const Fossil &fossil, const Float resonance)
{
    Creature creature;
    creature.species = fossil.species;
    creature.level = 1;
    // Careful excavation and a strong resonance give a better start
    const Float quality = static_cast<Float>(fossil.quality) / 100.0f;
    const Float bonus = quality * 0.6f + std::clamp(resonance, 0.0f, 1.0f) * 0.4f;
    creature.bonusHp = static_cast<Int32>(bonus * 10.0f);
    creature.bonusAtk = static_cast<Int32>(bonus * 3.0f);
    creature.bonusDef = static_cast<Int32>(bonus * 3.0f);
    creature.evo = static_cast<Int32>(bonus * 20.0f);
    creature.hp = GetMaxHp(creature);
    return creature;
}

GameState CreateNewGame()
{
    GameState state;
    Creature partner;
    partner.species = static_cast<Int32>(SpeciesId::Pyrovane);
    partner.level = 2;
    partner.hp = GetMaxHp(partner);
    state.creatures.push_back(partner);

    Creature child;
    child.species = static_cast<Int32>(SpeciesId::Cindrel);
    child.evo = 20;
    child.hp = GetMaxHp(child);
    state.creatures.push_back(child);

    state.partnerLeft = 0;
    state.fieldChild = 1;
    state.minerals[static_cast<size_t>(MineralId::EmberQuartz)] = 2;
    state.minerals[static_cast<size_t>(MineralId::MossQuartz)] = 1;
    return state;
}

std::string GetSavePath()
{
    std::filesystem::path directory;
    if (const char *data_home = std::getenv("XDG_DATA_HOME"); data_home != nullptr && *data_home)
    {
        directory = std::filesystem::path(data_home) / "dynamon";
    }
    else if (const char *home = std::getenv("HOME"); home != nullptr && *home)
    {
        directory = std::filesystem::path(home) / ".local" / "share" / "dynamon";
    }
    else if (const char *app_data = std::getenv("APPDATA"); app_data != nullptr && *app_data)
    {
        directory = std::filesystem::path(app_data) / "dynamon";
    }
    else
    {
        directory = ".";
    }
    return (directory / "save.json").string();
}

Bool HasSaveGame()
{
    std::error_code error;
    return std::filesystem::exists(GetSavePath(), error);
}

Bool SaveGame(const GameState &state)
{
    nlohmann::json json;
    json["version"] = 1;
    nlohmann::json creatures = nlohmann::json::array();
    for (const Creature &c : state.creatures)
    {
        creatures.push_back(
            {{"species", c.species},
             {"level", c.level},
             {"xp", c.xp},
             {"bonusHp", c.bonusHp},
             {"bonusAtk", c.bonusAtk},
             {"bonusDef", c.bonusDef},
             {"evo", c.evo}}
        );
    }
    json["creatures"] = creatures;
    nlohmann::json fossils = nlohmann::json::array();
    for (const Fossil &f : state.fossils)
    {
        fossils.push_back({{"species", f.species}, {"quality", f.quality}});
    }
    json["fossils"] = fossils;
    json["minerals"] = state.minerals;
    json["partnerLeft"] = state.partnerLeft;
    json["partnerRight"] = state.partnerRight;
    json["fieldChild"] = state.fieldChild;
    json["clearedDigSites"] = state.clearedDigSites;
    json["portalClosed"] = state.portalClosed;
    json["objective"] = state.objective;
    json["playerX"] = state.playerX;
    json["playerZ"] = state.playerZ;
    json["battlesWon"] = state.battlesWon;

    const std::filesystem::path path(GetSavePath());
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    std::ofstream file(path);
    if (!file)
    {
        LOGERROR("Could not write save file %s", path.string().c_str());
        return false;
    }
    file << json.dump(2);
    return static_cast<Bool>(file);
}

Bool LoadGame(GameState &state)
{
    std::ifstream file(GetSavePath());
    if (!file)
    {
        return false;
    }
    const nlohmann::json json = nlohmann::json::parse(file, nullptr, false);
    if (json.is_discarded() || !json.is_object())
    {
        LOGERROR("Save file %s is not valid JSON", GetSavePath().c_str());
        return false;
    }

    GameState loaded;
    const auto read_int = [](const nlohmann::json &object, const char *key, const Int32 fallback)
    {
        const auto it = object.find(key);
        return it != object.end() && it->is_number_integer() ? it->get<Int32>() : fallback;
    };
    if (const auto it = json.find("creatures"); it != json.end() && it->is_array())
    {
        for (const auto &entry : *it)
        {
            if (!entry.is_object())
            {
                continue;
            }
            Creature c;
            c.species = std::clamp(read_int(entry, "species", 0), 0, SPECIES_COUNT - 1);
            c.level = std::clamp(read_int(entry, "level", 1), 1, 30);
            c.xp = std::max(0, read_int(entry, "xp", 0));
            c.bonusHp = std::max(0, read_int(entry, "bonusHp", 0));
            c.bonusAtk = std::max(0, read_int(entry, "bonusAtk", 0));
            c.bonusDef = std::max(0, read_int(entry, "bonusDef", 0));
            c.evo = std::clamp(read_int(entry, "evo", 0), 0, 100);
            c.hp = GetMaxHp(c);
            loaded.creatures.push_back(c);
        }
    }
    if (const auto it = json.find("fossils"); it != json.end() && it->is_array())
    {
        for (const auto &entry : *it)
        {
            if (!entry.is_object())
            {
                continue;
            }
            Fossil f;
            f.species = std::clamp(read_int(entry, "species", 0), 0, SPECIES_COUNT - 1);
            f.quality = std::clamp(read_int(entry, "quality", 50), 0, 100);
            loaded.fossils.push_back(f);
        }
    }
    if (const auto it = json.find("minerals"); it != json.end() && it->is_array())
    {
        for (size_t i = 0; i < loaded.minerals.size() && i < it->size(); ++i)
        {
            if ((*it)[i].is_number_integer())
            {
                loaded.minerals[i] = std::max(0, (*it)[i].get<Int32>());
            }
        }
    }
    const Int32 count = static_cast<Int32>(loaded.creatures.size());
    const auto read_slot = [&](const char *key)
    {
        const Int32 value = read_int(json, key, -1);
        return value >= 0 && value < count ? value : -1;
    };
    loaded.partnerLeft = read_slot("partnerLeft");
    loaded.partnerRight = read_slot("partnerRight");
    loaded.fieldChild = read_slot("fieldChild");
    if (const auto it = json.find("clearedDigSites"); it != json.end() && it->is_array())
    {
        for (const auto &entry : *it)
        {
            if (entry.is_number_integer())
            {
                loaded.clearedDigSites.push_back(entry.get<Int32>());
            }
        }
    }
    if (const auto it = json.find("portalClosed"); it != json.end() && it->is_boolean())
    {
        loaded.portalClosed = it->get<Bool>();
    }
    loaded.objective = std::max(0, read_int(json, "objective", 0));
    loaded.battlesWon = std::max(0, read_int(json, "battlesWon", 0));
    if (const auto it = json.find("playerX"); it != json.end() && it->is_number())
    {
        loaded.playerX = it->get<Float>();
    }
    if (const auto it = json.find("playerZ"); it != json.end() && it->is_number())
    {
        loaded.playerZ = it->get<Float>();
    }
    state = std::move(loaded);
    return true;
}
} // namespace dynamon
