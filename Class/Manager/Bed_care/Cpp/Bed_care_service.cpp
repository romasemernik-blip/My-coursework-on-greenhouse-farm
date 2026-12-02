#include "Class/Manager/Bed_care/Header/Bed_care_service.h"
#include "Class/Exception/Header/All_exception.h"
#include <algorithm>

void Bed_care_service::water_bed(Bed& bed, double amount) const {
    if (amount < 0.0) throw Invalid_argument_exception("water", "Количество воды не может быть отрицательным");
    bed.set_moisture(std::min(100.0, bed.get_moisture() + amount));
}
void Bed_care_service::fertilize_bed(Bed& bed, double ph_delta) const {
    if (ph_delta < 0.0) throw Invalid_argument_exception("fertilizer", "Изменение pH не может быть отрицательным");
    bed.set_soil_ph(bed.get_soil_ph() + ph_delta);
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
    storage.add("Урожай", amount_per_plant * static_cast<double>(harvested.size()));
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
void Bed_care_service::fertilize_plant(Bed& bed, Plant& plant, double health_delta, double readiness_delta) const {
    plant.heal(health_delta);
    bed.set_readiness(std::min(100.0, bed.get_readiness() + readiness_delta));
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
