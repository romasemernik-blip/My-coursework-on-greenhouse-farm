#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Exception/Header/All_exception.h"
#include <algorithm>
#include <cmath>

Light_sensor::Light_sensor(std::string_view name, double energy_requirement)
    : Sensor(name, energy_requirement, "%", 0.0, 100.0) {}

std::string Light_sensor::get_type() const { return "Light_sensor"; }

double Light_sensor::read() {
    set_last_value(environment_value_);
    return get_last_value();
}

std::string Light_sensor::get_measured_parameter() const { return "Освещённость"; }

void Light_sensor::set_environment_value(double value) {
    if (!std::isfinite(value)) throw Invalid_argument_exception("light_sensor_value", "must be finite");
    environment_value_ = std::clamp(value, get_min_value(), get_max_value());
}
