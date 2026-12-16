#pragma once
#include "Class/Inheritor/Equipment/Header/Permanent_Equipment.h"

class CO2_generator : public Permanent_equipment {
private:
    double generation_rate_ = 80.0;
public:
    CO2_generator() = default;
    CO2_generator(std::string_view name, double energy_requirement, double generation_rate = 80.0);
    std::string get_type() const override;
    double get_generation_rate() const noexcept;
    void set_generation_rate(double value);
};
