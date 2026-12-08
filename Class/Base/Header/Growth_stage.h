#pragma once
#include <string>

enum class Growth_stage {
    Seed,
    Vegetative,
    Flowering,
    Fruiting,
    Dead,
    Mature
};

inline std::string growth_stage_to_string(Growth_stage stage) {
    switch (stage) {
    case Growth_stage::Seed:       return "Семя";
    case Growth_stage::Vegetative: return "Вегетативный рост";
    case Growth_stage::Flowering:  return "Цветение";
    case Growth_stage::Fruiting:   return "Плодоношение";
    case Growth_stage::Dead:       return "Погибло";
    case Growth_stage::Mature:     return "Взрослое растение";
    }
    return "Unknown";
}

inline bool growth_stage_is_mature(Growth_stage stage) {
    return stage == Growth_stage::Mature;
}

inline bool growth_stage_is_dead(Growth_stage stage) {
    return stage == Growth_stage::Dead;
}