#include "Class/Base/Header/Bed.h"
#include "Class/Exception/Header/All_exception.h"
#include <algorithm>
#include <cmath>
#include <string_view>

Bed::Bed(int numb_row, int numb_crop_row, double length, double width)
    : Bed_environment(numb_row, numb_crop_row, length, width) {
    // Ограничение является правилом предметной области, поэтому проверяется
    // не только в диалоге, но и при загрузке/создании грядки программно.
    const double area = length * width;
    if (!std::isfinite(area) || area > 64.0) {
        throw Invalid_argument_exception("bed_area",
            "Общая площадь грядки должна быть не более 64 м².");
    }
}

double Bed::get_area() const noexcept { return get_length() * get_width(); }
double Bed::get_light_intensity() const noexcept { return light_intensity_; }
const std::string& Bed::get_agronomist_name() const noexcept { return agronomist_name_; }
void Bed::set_agronomist_name(std::string_view name) { agronomist_name_ = name; }
void Bed::set_light_intensity(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 100.0) {
        throw Invalid_argument_exception("light_intensity", "must be in [0, 100]");
    }
    light_intensity_ = value;
}
bool Bed::get_lighting_on() const noexcept { return lighting_on_; }
void Bed::set_lighting_on(bool value) noexcept { lighting_on_ = value; }

void Bed::update(double dt) {
    const double actual_light = lighting_on_ ? light_intensity_ : std::max(20.0, light_intensity_ * 0.65);
    for (std::size_t index = 0; index < get_plant_count(); ++index) {
        Plant* plant = get_plant(index);
        if (plant) {
            plant->update(dt, moisture_, soil_ph_, actual_light, co2_level_, weather_growth_factor_, temperature_);
        }
    }
}
const std::string& Bed::get_product_warehouse_name() const noexcept {
    return product_warehouse_name_;
}

void Bed::set_product_warehouse_name(std::string_view name) {
    product_warehouse_name_ = name.empty() ? "Основной склад" : std::string(name);
}
