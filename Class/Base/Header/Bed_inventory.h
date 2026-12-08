#pragma once
#include <cstddef>
#include <memory>
#include "Class/Template/Collection.h"
#include "Class/Base/Header/Plant.h"
#include "Class/Base/Header/Equipment.h"

// Состав грядки отделён от её геометрии и микроклимата.
class Bed_inventory {
private:
    Collection<std::unique_ptr<Plant>> plants_;
    Collection<std::unique_ptr<Equipment>> equipments_;
public:
    double get_occupied_plant_area() const noexcept;
    double get_free_plant_area(double total_area) const noexcept;
    bool can_fit_plants(std::size_t count, double plant_area, double total_area) const noexcept;
    void add_plant(std::unique_ptr<Plant> plant, double total_area);
    void add_equipment(std::unique_ptr<Equipment> equipment);
    std::unique_ptr<Plant> remove_plant(std::size_t index);
    std::unique_ptr<Equipment> remove_equipment(std::size_t index);
    void clear_plants();
    void clear_equipments();
    std::size_t get_plant_count() const noexcept;
    const Collection<std::unique_ptr<Plant>>& get_plants() const noexcept { return plants_; }
    std::size_t get_equipment_count() const noexcept;
    Plant* get_plant(std::size_t index);
    const Plant* get_plant(std::size_t index) const;
    Equipment* get_equipment(std::size_t index);
    const Equipment* get_equipment(std::size_t index) const;
};
