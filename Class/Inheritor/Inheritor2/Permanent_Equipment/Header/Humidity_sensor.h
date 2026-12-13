#pragma once
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Sensor.h"

// Пассивно измеряет влажность почвы; не запускает полив автоматически.
class Humidity_sensor : public Sensor {
    double environment_value_ = 0.0;
public:
    Humidity_sensor() = default;
    Humidity_sensor(std::string_view name, double energy_requirement);
    std::string get_type() const override;
    double read() override;
    std::string get_measured_parameter() const override;
    void set_environment_value(double value);
    bool is_too_humid_for_dry_crops() const noexcept;
};
