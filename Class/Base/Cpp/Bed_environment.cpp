#include "Class/Base/Header/Bed_environment.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>

Bed_environment::Bed_environment(int numb_row, int numb_crop_row, double length, double width)
    : numb_row_(numb_row), numb_crop_row_(numb_crop_row), length_(length), width_(width) {
    if (numb_row < 0) throw Invalid_argument_exception("numb_row", "must be non-negative");
    if (numb_crop_row < 0) throw Invalid_argument_exception("numb_crop_row", "must be non-negative");
    if (!std::isfinite(length) || length < 0.5)
        throw Invalid_argument_exception("length", "Длина грядки должна быть не менее 0.5 м.");
    if (!std::isfinite(width) || width < 0.5)
        throw Invalid_argument_exception("width", "Ширина грядки должна быть не менее 0.5 м.");
}

int Bed_environment::get_numb_row() const noexcept { return numb_row_; }
int Bed_environment::get_numb_crop_row() const noexcept { return numb_crop_row_; }
double Bed_environment::get_soil_ph() const noexcept { return soil_ph_; }
double Bed_environment::get_moisture() const noexcept { return moisture_; }
double Bed_environment::get_readiness() const noexcept { return readiness_; }
double Bed_environment::get_co2_level() const noexcept { return co2_level_; }
double Bed_environment::get_length() const noexcept { return length_; }
double Bed_environment::get_width() const noexcept { return width_; }
double Bed_environment::get_position_x() const noexcept { return position_x_; }
double Bed_environment::get_position_y() const noexcept { return position_y_; }
bool Bed_environment::has_position() const noexcept { return position_x_ >= 0.0 && position_y_ >= 0.0; }

void Bed_environment::set_position(double x, double y) {
    if (!std::isfinite(x) || !std::isfinite(y) || x < 0.0 || y < 0.0)
        throw Invalid_argument_exception("bed_position", "Координаты грядки должны быть неотрицательными числами.");
    position_x_ = x;
    position_y_ = y;
}
void Bed_environment::set_numb_row(int value) {
    if (value < 0) throw Invalid_argument_exception("numb_row", "must be non-negative");
    numb_row_ = value;
}
void Bed_environment::set_numb_crop_row(int value) {
    if (value < 0) throw Invalid_argument_exception("numb_crop_row", "must be non-negative");
    numb_crop_row_ = value;
}
void Bed_environment::set_soil_ph(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 14.0)
        throw Invalid_argument_exception("soil_ph", "must be finite and in [0, 14]");
    soil_ph_ = value;
}
void Bed_environment::set_moisture(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 100.0)
        throw Invalid_argument_exception("moisture", "must be finite and in [0, 100]");
    moisture_ = value;
}
void Bed_environment::set_readiness(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 100.0)
        throw Invalid_argument_exception("readiness", "must be finite and in [0, 100]");
    readiness_ = value;
}
void Bed_environment::set_co2_level(double value) {
    if (!std::isfinite(value) || value < 0.0)
        throw Invalid_argument_exception("co2_level", "must be finite and non-negative");
    co2_level_ = value;
}
void Bed_environment::set_length(double value) {
    if (!std::isfinite(value) || value < 0.5)
        throw Invalid_argument_exception("length", "Длина грядки должна быть не менее 0.5 м.");
    length_ = value;
}
void Bed_environment::set_width(double value) {
    if (!std::isfinite(value) || value < 0.5)
        throw Invalid_argument_exception("width", "Ширина грядки должна быть не менее 0.5 м.");
    width_ = value;
}
void Bed_environment::set_weather_growth_factor(double value) noexcept {
    if (!std::isfinite(value)) weather_growth_factor_ = 1.0;
    else if (value < 0.0) weather_growth_factor_ = 0.0;
    else if (value > 2.0) weather_growth_factor_ = 2.0;
    else weather_growth_factor_ = value;
}
