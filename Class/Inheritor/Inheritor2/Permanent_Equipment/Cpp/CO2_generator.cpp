#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_generator.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>

CO2_generator::CO2_generator(std::string_view name, double energy_requirement, double generation_rate)
    : Permanent_equipment(name, energy_requirement) {
    set_generation_rate(generation_rate);
}
std::string CO2_generator::get_type() const { return "CO2_generator"; }
double CO2_generator::get_generation_rate() const noexcept { return generation_rate_; }
void CO2_generator::set_generation_rate(double value) {
    if (!std::isfinite(value) || value <= 0.0 || value > 1000.0)
        throw Invalid_argument_exception("co2_generation_rate", "Производительность генератора CO₂ должна быть от 0 до 1000 ppm/ч.");
    generation_rate_ = value;
}
