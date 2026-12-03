#include "Class/Base/Header/Bed_inventory.h"
#include "Class/Exception/Header/All_exception.h"
#include <algorithm>

 double Bed_inventory::get_occupied_plant_area() const noexcept {
    double total = 0.0;
    for (const auto& plant : plants_) total += plant->get_occupied_area();
    return total;
}
double Bed_inventory::get_free_plant_area(double total_area) const noexcept {
    return std::max(0.0, total_area - get_occupied_plant_area());
}
bool Bed_inventory::can_fit_plants(std::size_t count, double plant_area, double total_area) const noexcept {
    return plant_area > 0.0 && static_cast<double>(count) * plant_area <= get_free_plant_area(total_area) + 1e-9;
}
void Bed_inventory::add_plant(std::unique_ptr<Plant> plant, double total_area) {
    if (!plant) throw Invalid_argument_exception("plant", "must not be null");
    if (!can_fit_plants(1, plant->get_occupied_area(), total_area))
        throw Invalid_argument_exception("plant_area", "not enough free bed area");
    plants_.push_back(std::move(plant));
}
void Bed_inventory::add_equipment(std::unique_ptr<Equipment> equipment) {
    if (!equipment) throw Invalid_argument_exception("equipment", "must not be null");
    equipments_.push_back(std::move(equipment));
}
std::unique_ptr<Plant> Bed_inventory::remove_plant(std::size_t index) {
    if (index >= plants_.size()) throw Invalid_argument_exception("index", "plant index out of range");
    auto result = std::move(plants_[index]); plants_.remove_at(index); return result;
}
std::unique_ptr<Equipment> Bed_inventory::remove_equipment(std::size_t index) {
    if (index >= equipments_.size()) throw Invalid_argument_exception("index", "equipment index out of range");
    auto result = std::move(equipments_[index]); equipments_.remove_at(index); return result;
}
void Bed_inventory::clear_plants() { plants_.clear(); }
void Bed_inventory::clear_equipments() { equipments_.clear(); }
std::size_t Bed_inventory::get_plant_count() const noexcept { return plants_.size(); }
std::size_t Bed_inventory::get_equipment_count() const noexcept { return equipments_.size(); }
Plant* Bed_inventory::get_plant(std::size_t index) {
    if (index >= plants_.size()) {
        throw Invalid_argument_exception("index", "plant index out of range");
    }
    return plants_[index].get();
}
const Plant* Bed_inventory::get_plant(std::size_t index) const {
    if (index >= plants_.size()) {
        throw Invalid_argument_exception("index", "plant index out of range");
    }
    return plants_[index].get();
}
Equipment* Bed_inventory::get_equipment(std::size_t index) {
    if (index >= equipments_.size()) {
        throw Invalid_argument_exception("index", "equipment index out of range");
    }
    return equipments_[index].get();
}
const Equipment* Bed_inventory::get_equipment(std::size_t index) const {
    if (index >= equipments_.size()) {
        throw Invalid_argument_exception("index", "equipment index out of range");
    }
    return equipments_[index].get();
}
