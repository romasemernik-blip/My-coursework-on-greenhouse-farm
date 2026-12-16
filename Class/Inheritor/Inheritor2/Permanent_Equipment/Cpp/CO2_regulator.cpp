#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_regulator.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>

CO2_regulator::CO2_regulator(std::string_view name, double energy_requirement, double target_co2)
    : Permanent_equipment(name, energy_requirement) {
    set_target_co2(target_co2);
}
std::string CO2_regulator::get_type() const { return "CO2_regulator"; }
double CO2_regulator::get_target_co2() const noexcept { return target_co2_; }
void CO2_regulator::set_target_co2(double value) {
    if (!std::isfinite(value) || value < 300.0 || value > 2000.0)
        throw Invalid_argument_exception("target_co2", "Целевой уровень CO₂ должен быть от 300 до 2000 ppm.");
    target_co2_ = value;
}
