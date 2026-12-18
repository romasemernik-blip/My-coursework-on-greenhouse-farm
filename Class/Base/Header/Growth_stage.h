#pragma once
#include <string>

// Числовые значения являются частью формата beds.txt.
// Сохраняем Mature=4 и Dead=5, чтобы загрузка сохранений не превращала
// созревшие растения в погибшие после изменения порядка перечисления.
enum class Growth_stage {
    Seed = 0,
    Vegetative = 1,
    Flowering = 2,
    Fruiting = 3,
    Mature = 4,
    Dead = 5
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