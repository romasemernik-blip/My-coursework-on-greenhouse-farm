#include "Class/Base/Header/Plant_environment.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>

double             Plant_environment::get_optimal_temperature() const noexcept { return optimal_temperature_; }
double             Plant_environment::get_optimal_co2() const noexcept { return optimal_co2_; }
double             Plant_environment::get_optimal_ph() const noexcept { return optimal_ph_; }
double             Plant_environment::get_culture_growth_speed() const noexcept { return culture_growth_speed_; }
void Plant_environment::set_optimal_temperature(double value) {
    if (!std::isfinite(value) || value < -20.0 || value > 80.0) throw Invalid_argument_exception("optimal_temperature", "must be finite and in [-20, 80]");
    optimal_temperature_ = value;
}
void Plant_environment::set_optimal_humidity(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 100.0)
        throw Invalid_argument_exception("optimal_humidity", "must be finite and in [0, 100]");
    optimal_humidity_ = value;
}
void Plant_environment::set_optimal_co2(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 10000.0)
        throw Invalid_argument_exception("optimal_co2", "must be finite and in [0, 10000]");
    optimal_co2_ = value;
}
void Plant_environment::set_optimal_ph(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 14.0)
        throw Invalid_argument_exception("optimal_ph", "must be finite and in [0, 14]");
    optimal_ph_ = value;
}
void Plant_environment::set_culture_growth_speed(double value) {
    if (!std::isfinite(value) || value <= 0.0 || value > 10.0) throw Invalid_argument_exception("culture_growth_speed", "must be in (0, 10]");
    culture_growth_speed_ = value;
}
double Plant_environment::get_optimal_humidity() const noexcept { return optimal_humidity_; }
