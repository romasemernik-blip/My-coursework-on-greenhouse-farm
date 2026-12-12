#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Soil_conditioner_equipment.h"
#include "Class/Base/Header/Bed.h"
#include <algorithm>
#include <cmath>

Soil_conditioner_equipment::Soil_conditioner_equipment(std::string_view name, double energy_requirement)
    : Permanent_equipment(name, energy_requirement) {}

std::string Soil_conditioner_equipment::get_type() const { return "Soil_conditioner_equipment"; }

void Soil_conditioner_equipment::apply_to_bed(Bed& bed, double elapsed_hours) const {
    if (!std::isfinite(elapsed_hours) || elapsed_hours <= 0.0 || !get_is_on() ||
        get_is_broken() || get_repair_in_progress()) return;
    // Умеренно подкисляет почву: 0,01 pH за игровой час, не ниже 4,0.
    bed.set_soil_ph(std::max(4.0, bed.get_soil_ph() - 0.01 * elapsed_hours));
}
