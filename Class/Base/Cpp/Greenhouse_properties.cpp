#include "Class/Base/Header/Greenhouse_properties.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>

double             Greenhouse_properties::get_current_energy() const noexcept { return current_energy_; }
void Greenhouse_properties::set_name(std::string_view value) {
    if (value.empty()) throw Invalid_argument_exception("name", "must not be empty");
    name_ = value;
}
void Greenhouse_properties::set_length(double value) {
    if (!std::isfinite(value) || value < 5.0 || value > 50.0) throw Invalid_argument_exception("length", "Длина теплицы должна быть от 5 до 50 м.");
    length_ = value;
}
void Greenhouse_properties::set_width(double value) {
    if (!std::isfinite(value) || value < 5.0 || value > 30.0) throw Invalid_argument_exception("width", "Ширина теплицы должна быть от 5 до 30 м.");
    width_ = value;
}
void Greenhouse_properties::set_height(double value) {
    if (!std::isfinite(value) || value < 2.0 || value > 8.0) throw Invalid_argument_exception("height", "Высота теплицы должна быть от 2 до 8 м.");
    height_ = value;
}
void Greenhouse_properties::set_max_energy(double value) {
    if (!std::isfinite(value) || value < 100.0 || value > 1000000.0) throw Invalid_argument_exception("max_energy", "Энергетический лимит должен быть от 100 до 1 000 000 ед.");
    max_energy_ = value;
    if (current_energy_ > max_energy_) current_energy_ = max_energy_;
}
void Greenhouse_properties::set_current_energy(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > max_energy_) throw Invalid_argument_exception("current_energy", "must be in [0, max_energy]");
    current_energy_ = value;
}
const std::string& Greenhouse_properties::get_name() const noexcept { return name_; }
double Greenhouse_properties::get_length() const noexcept { return length_; }
double Greenhouse_properties::get_width() const noexcept { return width_; }
double Greenhouse_properties::get_height() const noexcept { return height_; }
double Greenhouse_properties::get_max_energy() const noexcept { return max_energy_; }
