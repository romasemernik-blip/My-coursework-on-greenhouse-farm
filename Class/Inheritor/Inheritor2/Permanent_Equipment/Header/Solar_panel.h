#pragma once
#include "Class/Inheritor/Equipment/Header/Permanent_Equipment.h"
#include <string_view>

class Solar_panel final : public Permanent_equipment {
    double generation_rate_ = 0.0; // energy units generated per simulated hour
public:
    Solar_panel() = default;
    Solar_panel(std::string_view name, double generation_rate);
    std::string get_type() const override;
    double get_generation_rate() const noexcept;
    void set_generation_rate(double value);
};
