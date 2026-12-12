#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Solar_panel.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>

Solar_panel::Solar_panel(std::string_view name, double generation_rate)
    : Permanent_equipment(name, 0.0), generation_rate_(generation_rate) {
    set_generation_rate(generation_rate);
}
std::string Solar_panel::get_type() const { return "Solar_panel"; }
double Solar_panel::get_generation_rate() const noexcept { return generation_rate_; }
void Solar_panel::set_generation_rate(double value) {
    if (!std::isfinite(value) || value <= 0.0)
        throw Invalid_argument_exception("generation_rate", "Мощность солнечной панели должна быть положительной.");
    generation_rate_ = value;
}
