#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"
Ventilation_equipment::Ventilation_equipment(std::string_view name, double energy_requirement)
    : Permanent_equipment(name, energy_requirement) {}
std::string Ventilation_equipment::get_type() const { return "Ventilation_equipment"; }
