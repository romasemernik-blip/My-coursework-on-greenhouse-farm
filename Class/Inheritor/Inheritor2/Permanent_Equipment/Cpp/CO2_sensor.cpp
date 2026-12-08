#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include "Class/Exception/Header/All_exception.h"

#include <algorithm>
#include <cmath>

CO2_sensor::CO2_sensor(std::string_view name, double energy_requirement)
    : Sensor(name, energy_requirement, "ppm", 0.0, 5000.0) {}

std::string CO2_sensor::get_type() const {
    return "CO2_sensor";
}

double CO2_sensor::read() {
    set_last_value(environment_value_);
    return get_last_value();
}

std::string CO2_sensor::get_measured_parameter() const {
    return "Содержание CO2";
}

void CO2_sensor::set_environment_value(double value) {
    if (!std::isfinite(value)) {
        throw Invalid_argument_exception("co2_sensor_value", "must be finite");
    }
    environment_value_ = std::clamp(value, get_min_value(), get_max_value());
}
