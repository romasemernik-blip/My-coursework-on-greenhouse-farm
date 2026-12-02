#pragma once
#include "Class/Inheritor/Equipment/Header/Permanent_Equipment.h"
#include <string_view>
class Ventilation_equipment : public Permanent_equipment {
public:
    Ventilation_equipment() = default;
    Ventilation_equipment(std::string_view name, double energy_requirement);
    std::string get_type() const override;
};
