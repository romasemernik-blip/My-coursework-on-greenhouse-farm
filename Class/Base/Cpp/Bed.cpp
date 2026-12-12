#include "Class/Base/Header/Bed.h"
#include "Class/Exception/Header/All_exception.h"
#include <algorithm>
#include <cmath>
#include <string_view>

Bed::Bed(int numb_row, int numb_crop_row, double length, double width)
    : numb_row_(numb_row), numb_crop_row_(numb_crop_row), length_(length), width_(width) 
{
    if (numb_row < 0) {
        throw Invalid_argument_exception("numb_row", "must be non-negative");
    }
    if (numb_crop_row < 0) {
        throw Invalid_argument_exception("numb_crop_row", "must be non-negative");
    }
    if (length < 0.5) {
        throw Invalid_argument_exception("length", "Длина грядки должна быть не менее 0.5 м.");
    }
    if (width < 0.5) {
        throw Invalid_argument_exception("width", "Ширина грядки должна быть не менее 0.5 м.");
    }
}

double Bed::get_area() const noexcept { return length_ * width_; }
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
int Bed::get_numb_row() const noexcept { return numb_row_; }
int Bed::get_numb_crop_row() const noexcept { return numb_crop_row_; }
double Bed::get_soil_ph() const noexcept { return soil_ph_; }
double Bed::get_moisture() const noexcept { return moisture_; }
double Bed::get_readiness() const noexcept { return readiness_; }
double Bed::get_co2_level() const noexcept { return co2_level_; }
double Bed::get_length() const noexcept { return length_; }
double Bed::get_width() const noexcept { return width_; }
double Bed::get_position_x() const noexcept { return position_x_; }
double Bed::get_position_y() const noexcept { return position_y_; }
bool Bed::has_position() const noexcept { return position_x_ >= 0.0 && position_y_ >= 0.0; }
void Bed::set_position(double x, double y) {
    if (!std::isfinite(x) || !std::isfinite(y) || x < 0.0 || y < 0.0)
        throw Invalid_argument_exception("bed_position", "Координаты грядки должны быть неотрицательными числами.");
    position_x_ = x;
    position_y_ = y;
}

void Bed::set_numb_row(int value) {
    if (value < 0) {
        throw Invalid_argument_exception("numb_row", "must be non-negative");
    }
    numb_row_ = value;
}

void Bed::set_numb_crop_row(int value) {
    if (value < 0) {
        throw Invalid_argument_exception("numb_crop_row", "must be non-negative");
    }
    numb_crop_row_ = value;
}

void Bed::set_soil_ph(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 14.0) throw Invalid_argument_exception("soil_ph", "must be finite and in [0, 14]");
    soil_ph_ = value;
}

void Bed::set_moisture(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 100.0) throw Invalid_argument_exception("moisture", "must be finite and in [0, 100]");
    moisture_ = value;
}

void Bed::set_readiness(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 100.0) throw Invalid_argument_exception("readiness", "must be finite and in [0, 100]");
    readiness_ = value;
}

void Bed::set_co2_level(double value) {
    if (!std::isfinite(value) || value < 0.0) throw Invalid_argument_exception("co2_level", "must be finite and non-negative");
    co2_level_ = value;
}

void Bed::set_length(double value) {
    if (!std::isfinite(value) || value < 0.5) throw Invalid_argument_exception("length", "Длина грядки должна быть не менее 0.5 м.");
    length_ = value;
}

void Bed::set_width(double value) {
    if (!std::isfinite(value) || value < 0.5) throw Invalid_argument_exception("width", "Ширина грядки должна быть не менее 0.5 м.");
    width_ = value;
}

void Bed::update(double dt) {
    const double actual_light = lighting_on_ ? light_intensity_ : std::max(20.0, light_intensity_ * 0.65);
    for (std::size_t index = 0; index < get_plant_count(); ++index) {
        Plant* plant = get_plant(index);
        if (plant) {
            plant->update(dt, moisture_, soil_ph_, actual_light, co2_level_, weather_growth_factor_);
        }
    }
}