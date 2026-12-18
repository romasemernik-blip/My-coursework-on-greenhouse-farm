#pragma once
#include <string>
#include <string_view>
#include <cmath>
#include <memory>
#include "Class/Base/Header/Bed_inventory.h"
#include "Class/Base/Header/Bed_environment.h"
#include "Class/Base/Header/Plant.h"
#include "Class/Base/Header/Equipment.h"

class Bed : public Bed_inventory, public Bed_environment {
public:
    using Bed_inventory::get_free_plant_area;
    using Bed_inventory::can_fit_plants;
    using Bed_inventory::add_plant;

    Bed() = default;
    Bed(int numb_row, int numb_crop_row, double length, double width);
    Bed(const Bed& other) = delete;
    Bed(Bed&& other) noexcept = default;
    Bed& operator=(const Bed& other) = delete;
    Bed& operator=(Bed&& other) noexcept = default;
    ~Bed() = default;

    double get_area() const noexcept;
    double get_light_intensity() const noexcept;
    const std::string& get_agronomist_name() const noexcept;
    void set_agronomist_name(std::string_view name);
    const std::string& get_product_warehouse_name() const noexcept;
    void set_product_warehouse_name(std::string_view name);
    void set_light_intensity(double value);
    bool get_lighting_on() const noexcept;
    void set_lighting_on(bool value) noexcept;
    double get_free_plant_area() const noexcept { return Bed_inventory::get_free_plant_area(get_area()); }
    bool can_fit_plants(std::size_t count, double plant_area) const noexcept { return Bed_inventory::can_fit_plants(count, plant_area, get_area()); }
    void add_plant(std::unique_ptr<Plant> plant) { Bed_inventory::add_plant(std::move(plant), get_area()); }

    void update(double dt);
private:
    std::string product_warehouse_name_ = "Основной склад";
};