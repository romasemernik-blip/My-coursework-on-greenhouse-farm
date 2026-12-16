#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Air_conditioner.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>

Air_conditioner::Air_conditioner(std::string_view name, double energy_requirement, double target_temperature)
    : Permanent_equipment(name, energy_requirement) {
    set_target_temperature(target_temperature);
}
std::string Air_conditioner::get_type() const { return "Air_conditioner"; }
double Air_conditioner::get_target_temperature() const noexcept { return target_temperature_; }
void Air_conditioner::set_target_temperature(double value) {
    if (!std::isfinite(value) || value < 5.0 || value > 40.0)
        throw Invalid_argument_exception("target_temperature", "Целевая температура кондиционера должна быть от 5 до 40 °C.");
    target_temperature_ = value;
}
