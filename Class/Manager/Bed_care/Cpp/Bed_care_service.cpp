#include "Class/Manager/Bed_care/Header/Bed_care_service.h"
#include "Class/Exception/Header/All_exception.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <functional>

void Bed_care_service::water_bed(Bed& bed, double amount) const {
    if (!std::isfinite(amount) || amount < 0.0)
        throw Invalid_argument_exception("water", "Количество воды должно быть конечным и неотрицательным");
    const double current_moisture = bed.get_moisture();
    if (current_moisture >= 100.0)
        throw Invalid_argument_exception("water", "Влажность уже достигла 100%. Дальнейший полив недоступен.");
    // Последний полив доводит влажность ровно до 100%, но не превышает предел.
    bed.set_moisture(std::min(100.0, current_moisture + amount));
}
void Bed_care_service::fertilize_bed(Bed& bed, double ph_delta) const {
    if (!std::isfinite(ph_delta) || ph_delta < 0.0)
        throw Invalid_argument_exception("fertilizer", "Изменение pH должно быть конечным и неотрицательным");
    constexpr double maximum_soil_ph = 14.0;
    const double next_ph = bed.get_soil_ph() + ph_delta;
    if (next_ph > maximum_soil_ph)
        throw Invalid_argument_exception("fertilizer", "Удобрение заблокировано: pH не может превышать 14.0");
    bed.set_soil_ph(next_ph);
    // Удобрение даёт растениям дополнительный эквивалент времени роста.
    constexpr double growth_boost_hours = 18.0;
    for (std::size_t i = 0; i < bed.get_plant_count(); ++i) {
        Plant* plant = bed.get_plant(i);
        if (plant && !plant->get_is_dead() && !plant->get_is_mature())
            plant->accelerate_growth(growth_boost_hours);
    }
}
std::size_t Bed_care_service::collect_mature(Bed& bed, Storage& storage, double amount_per_plant,
        const std::function<void(Plant*)>& before_remove) const {
    std::vector<Plant*> harvested;
    std::vector<std::size_t> indices;
    for (std::size_t i = 0; i < bed.get_plant_count(); ++i) {
        Plant* plant = bed.get_plant(i);
        if (plant && plant->get_is_mature()) { harvested.push_back(plant); indices.push_back(i); }
    }
    if (harvested.empty()) return 0;
    std::map<std::string, std::size_t, std::less<>> crop_counts;
    for (const Plant* plant : harvested) ++crop_counts[plant->get_type()];
    const double total_yield = amount_per_plant * static_cast<double>(harvested.size());
    if (const double total_yield = amount_per_plant * static_cast<double>(harvested.size());
        total_yield > storage.get_free_space()) {
        throw Storage_overflow_exception(total_yield, storage.get_free_space());
    }
    for (const auto& [crop_name, crop_count] : crop_counts) {
        storage.add(crop_name, amount_per_plant * static_cast<double>(crop_count));
    }
    if (before_remove) for (Plant* plant : harvested) before_remove(plant);
    for (auto it = indices.rbegin(); it != indices.rend(); ++it) bed.remove_plant(*it);
    return harvested.size();
}
std::size_t Bed_care_service::remove_dead(Bed& bed, const std::function<void(Plant*)>& before_remove) const {
    std::size_t removed = 0;
    for (std::size_t i = 0; i < bed.get_plant_count();) {
        Plant* plant = bed.get_plant(i);
        if (plant && plant->get_is_dead()) {
            if (before_remove) before_remove(plant);
            bed.remove_plant(i);
            ++removed;
        } else ++i;
    }
    return removed;
}
void Bed_care_service::water_plant(Bed& bed, Plant&, double delta) const { water_bed(bed, delta); }
void Bed_care_service::fertilize_plant(Bed&, Plant& plant, double health_delta, double readiness_delta) const {
    plant.heal(health_delta);
    plant.accelerate_growth(18.0);
    (void)readiness_delta;
}
void Bed_care_service::collect_plant(Bed& bed, std::size_t index, Storage& storage, double amount,
        const std::function<void(Plant*)>& before_remove) const {
    if (index >= bed.get_plant_count()) throw Invalid_argument_exception("plant_index", "Растение не найдено");
    Plant* plant = bed.get_plant(index);
    if (!plant || !plant->get_is_mature()) throw Invalid_argument_exception("plant", "Растение ещё не созрело");
    storage.add(plant->get_type(), amount);
    if (before_remove) before_remove(plant);
    bed.remove_plant(index);
}
