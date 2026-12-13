#pragma once
#include "Class/Inheritor/Equipment/Header/Single_use_Equipment.h"
class Bed;

// Одноразовый дозатор раствора для коррекции кислотности выбранной грядки.
class Soil_conditioner_equipment : public Single_use_equipment {
public:
    Soil_conditioner_equipment() = default;
    Soil_conditioner_equipment(std::string_view name, double energy_requirement,
                               double solution_left, double solution_per_use);
    std::string get_type() const override;
    void apply_to_bed(Bed& bed, double solution_amount);
};
