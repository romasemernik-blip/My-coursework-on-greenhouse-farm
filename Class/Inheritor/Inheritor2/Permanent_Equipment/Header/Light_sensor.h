#pragma once
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Sensor.h"

class Light_sensor : public Sensor {
private:
    double environment_value_ = 0.0;
public:
    Light_sensor() = default;
    Light_sensor(std::string_view name, double energy_requirement);
    std::string get_type() const override;
    double read() override;
    std::string get_measured_parameter() const override;
    void set_environment_value(double value);
};
