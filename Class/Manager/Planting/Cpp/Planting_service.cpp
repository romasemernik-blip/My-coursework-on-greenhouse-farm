#include "Class/Manager/Planting/Header/Planting_service.h"
#include "Class/Base/Header/Plant.h"
#include "Class/Exception/Header/All_exception.h"
#include <atomic>
#include <cmath>
#include <memory>
#include <string>

std::size_t Planting_service::maximum_capacity(const Bed& bed) const noexcept {
    return static_cast<std::size_t>(std::floor((bed.get_free_plant_area() + 1e-9) / plant_footprint_area));
}

std::vector<Plant*> Planting_service::plant(Bed& bed, const Plant_type_data& type, std::size_t count,
                             const std::string& agronomist_name, std::size_t preferred_slot) const {
    if (count == 0) throw Invalid_argument_exception("count", "Количество растений должно быть положительным");
    if (agronomist_name.empty()) throw Invalid_argument_exception("agronomist", "Не выбран ответственный агроном");
    const auto capacity = static_cast<std::size_t>(std::floor((bed.get_area() + 1e-9) / plant_footprint_area));
    if (count > maximum_capacity(bed))
        throw Invalid_argument_exception("capacity", "На грядке недостаточно свободного места для выбранного количества растений");
    std::vector<bool> occupied(capacity, false);
    const auto& existing_plants = bed.get_plants();
    std::size_t fallback_slot = 0;
    for (const auto& existing_ptr : existing_plants) {
        const std::size_t current_fallback_slot = fallback_slot++;
        if (!existing_ptr) continue;

        const int configured_slot = existing_ptr->get_bed_slot_index();
        const std::size_t occupied_slot = configured_slot < 0
            ? current_fallback_slot : static_cast<std::size_t>(configured_slot);
        if (occupied_slot < occupied.size()) occupied[occupied_slot] = true;
    }
    std::vector<std::size_t> chosen_slots;
    chosen_slots.reserve(count);
    // Нормализуем пользовательский индекс до сложения: это исключает
    // переполнение size_t при очень большом значении preferred_slot.
    const std::size_t start_slot = preferred_slot % capacity;
    std::size_t slot = start_slot;
    auto slot_state = occupied.begin() + static_cast<std::ptrdiff_t>(slot);
    for (std::size_t scanned = 0;
         scanned < capacity && chosen_slots.size() < count;
         ++scanned) {
        if (!*slot_state) {
            *slot_state = true;
            chosen_slots.push_back(slot);
        }
        ++slot_state;
        if (++slot == capacity) {
            slot = 0;
            slot_state = occupied.begin();
        }
    }
    if (chosen_slots.size() != count)
        throw Invalid_argument_exception("capacity", "Не удалось найти выбранное количество свободных мест");
    static std::atomic<unsigned long long> sequence{1};
    std::vector<Plant*> planted;
    planted.reserve(count);
    for (std::size_t slot : chosen_slots) {
        const std::string id = std::string("plant_") + std::to_string(sequence.fetch_add(1));
        auto plant = std::make_unique<Plant>(id, type.get_type_name(), 1.0,
            type.get_water_requirement(), type.get_optimal_temperature(), type.get_optimal_humidity());
        plant->set_occupied_area(plant_footprint_area);
        plant->set_visual_id(type.get_visual_id());
        plant->set_optimal_light_intensity(type.get_optimal_light_intensity());
        plant->set_culture_growth_speed(type.get_growth_speed());
        plant->set_bed_slot_index(static_cast<int>(slot));
        planted.push_back(plant.get());
        bed.add_plant(std::move(plant));
    }
    bed.set_agronomist_name(agronomist_name);
    return planted;
}
