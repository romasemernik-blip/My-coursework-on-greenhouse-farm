#pragma once
#include "Class/Inheritor/Equipment/Header/Permanent_Equipment.h"

class CO2_regulator : public Permanent_equipment {
private:
    double target_co2_ = 800.0;
public:
    CO2_regulator() = default;
    CO2_regulator(std::string_view name, double energy_requirement, double target_co2 = 800.0);
    std::string get_type() const override;
    double get_target_co2() const noexcept;
    void set_target_co2(double value);
};
