#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Humidity_sensor.h"
#include "Class/Exception/Header/All_exception.h"
#include <algorithm>
#include <cmath>

Humidity_sensor::Humidity_sensor(std::string_view name, double energy_requirement)
    : Sensor(name, energy_requirement, "%", 0.0, 100.0) {}
std::string Humidity_sensor::get_type() const { return "Humidity_sensor"; }
double Humidity_sensor::read() { set_last_value(environment_value_); return get_last_value(); }
std::string Humidity_sensor::get_measured_parameter() const { return "Влажность почвы"; }
void Humidity_sensor::set_environment_value(double value) {
    if (!std::isfinite(value)) throw Invalid_argument_exception("humidity_sensor_value", "must be finite");
    environment_value_ = std::clamp(value, get_min_value(), get_max_value());
}
bool Humidity_sensor::is_too_humid_for_dry_crops() const noexcept { return get_last_value() > 45.0; }
