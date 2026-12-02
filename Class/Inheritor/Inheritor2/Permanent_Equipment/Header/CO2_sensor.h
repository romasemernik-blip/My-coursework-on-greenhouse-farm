#pragma once
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Sensor.h"
class CO2_sensor : public Sensor {
    double environment_value_ = 420.0;
public:
    CO2_sensor() = default;
    CO2_sensor(std::string_view name, double energy_requirement);
    std::string get_type() const override;
    double read() override;
    std::string get_measured_parameter() const override;
    void set_environment_value(double value);
};
