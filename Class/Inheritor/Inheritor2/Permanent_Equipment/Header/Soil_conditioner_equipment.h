#pragma once
#include "Class/Inheritor/Equipment/Header/Permanent_Equipment.h"
class Bed;

// Регулирует кислотность почвы, пока устройство включено. Ускорение роста выполняется удобрениями.
class Soil_conditioner_equipment : public Permanent_equipment {
public:
    Soil_conditioner_equipment() = default;
    Soil_conditioner_equipment(std::string_view name, double energy_requirement);
    std::string get_type() const override;
    void apply_to_bed(Bed& bed, double elapsed_hours) const;
};
