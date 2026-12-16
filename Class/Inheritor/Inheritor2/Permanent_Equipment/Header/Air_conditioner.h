#pragma once
#include "Class/Inheritor/Equipment/Header/Permanent_Equipment.h"

class Air_conditioner : public Permanent_equipment {
private:
    double target_temperature_ = 22.0;
public:
    Air_conditioner() = default;
    Air_conditioner(std::string_view name, double energy_requirement, double target_temperature = 22.0);
    std::string get_type() const override;
    double get_target_temperature() const noexcept;
    void set_target_temperature(double value);
};
