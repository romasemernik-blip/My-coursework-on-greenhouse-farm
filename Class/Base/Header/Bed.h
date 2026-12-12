#pragma once
#include <string>
#include <string_view>
#include <cmath>
#include <memory>
#include "Class/Base/Header/Bed_inventory.h"
#include "Class/Base/Header/Plant.h"
#include "Class/Base/Header/Equipment.h"

class Bed : public Bed_inventory {
private:
    int numb_row_ = 0;
    int numb_crop_row_ = 0;
    double soil_ph_ = 7.0;
    double moisture_ = 50.0;
    double readiness_ = 0.0;
    double co2_level_ = 420.0;
    double weather_growth_factor_ = 1.0;
    double length_ = 0.0;
    double width_ = 0.0;
    double position_x_ = -1.0;
    double position_y_ = -1.0;
    double light_intensity_ = 60.0;
    bool lighting_on_ = false;
    std::string agronomist_name_;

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
    void set_light_intensity(double value);
    bool get_lighting_on() const noexcept;
    void set_lighting_on(bool value) noexcept;
    double get_free_plant_area() const noexcept { return Bed_inventory::get_free_plant_area(get_area()); }
    bool can_fit_plants(std::size_t count, double plant_area) const noexcept { return Bed_inventory::can_fit_plants(count, plant_area, get_area()); }
    void add_plant(std::unique_ptr<Plant> plant) { Bed_inventory::add_plant(std::move(plant), get_area()); }

    int                get_numb_row()        const noexcept;
    int                get_numb_crop_row()   const noexcept;
    double             get_soil_ph()         const noexcept;
    double             get_moisture()        const noexcept;
    double             get_readiness()       const noexcept;
    double             get_co2_level()       const noexcept;
    double             get_length()          const noexcept;
    double             get_width()           const noexcept;
    double get_position_x() const noexcept;
    double get_position_y() const noexcept;
    bool has_position() const noexcept;
    void set_position(double x, double y);

    void set_numb_row(int value);
    void set_numb_crop_row(int value);
    void set_soil_ph(double value);
    void set_moisture(double value);
    void set_readiness(double value);
    void set_co2_level(double value);
    void set_weather_growth_factor(double value) noexcept {
        if (!std::isfinite(value)) {
            weather_growth_factor_ = 1.0;
        } else if (value < 0.0) {
            weather_growth_factor_ = 0.0;
        } else if (value > 2.0) {
            weather_growth_factor_ = 2.0;
        } else {
            weather_growth_factor_ = value;
        }
    }
    void set_length(double value);
    void set_width(double value);
    void update (double dt);
};