#include "Class/Base/Header/Plant.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>
#include <algorithm>
#include <cctype>

Plant::Plant(std::string_view id, std::string_view type, double height, double water_requirement, double optimal_temperature, double optimal_humidity)
    : Plant_identity(), height_(height), water_requirement_(water_requirement), optimal_temperature_(optimal_temperature), optimal_humidity_(optimal_humidity) 
{
    set_id(id);
    set_type(type);
    if (height < 0.0) 
        throw Invalid_argument_exception("height", "must be non-negative");
    if (!std::isfinite(water_requirement) || water_requirement < 0.0)
        throw Invalid_argument_exception("water_requirement", "must be finite and non-negative");
    if (!std::isfinite(optimal_temperature) || optimal_temperature < -20.0 || optimal_temperature > 80.0)
        throw Invalid_argument_exception("optimal_temperature", "must be finite and in [-20, 80]");
    if (!std::isfinite(optimal_humidity) || optimal_humidity < 0.0 || optimal_humidity > 100.0)
        throw Invalid_argument_exception("optimal_humidity", "must be finite and in [0, 100]");
}

void Plant::grow(double dt) {
    if (get_is_dead()) return;
    advance_stage(dt);
    height_ += 0.01 * dt;
}

void Plant::advance_stage(double dt) {
    if (dt < 0.0) 
        throw Invalid_argument_exception("dt", "must be non-negative");
    if (stage_ == Growth_stage::Dead) return;

    stage_progress_ += dt / stage_duration_hours_;

    while (stage_progress_ >= 1.0) {
        stage_progress_ -= 1.0;
        switch (stage_) {
        case Growth_stage::Seed:
            stage_ = Growth_stage::Vegetative;
            stage_duration_hours_ = 48.0;
            break;
        case Growth_stage::Vegetative:
            stage_ = Growth_stage::Flowering;
            stage_duration_hours_ = 36.0;
            break;
        case Growth_stage::Flowering:
            stage_ = Growth_stage::Fruiting;
            stage_duration_hours_ = 72.0;
            break;
        case Growth_stage::Fruiting:
            stage_ = Growth_stage::Dead;
            stage_progress_ = 0.0;
            return;
        case Growth_stage::Dead:
            return;
        }
    }
}

void Plant::kill() {
    stage_ = Growth_stage::Dead;
    stage_progress_ = 0.0;
}

void Plant::damage(double amount) {
    if (!std::isfinite(amount) || amount < 0.0) 
        throw Invalid_argument_exception("amount", "must be finite and non-negative");
    
    current_health_ -= amount;
    if (current_health_ <= 0.0) {
        current_health_ = 0.0;
        kill();
    }
}

void Plant::heal(double amount) {
    if (!std::isfinite(amount) || amount < 0.0) 
        throw Invalid_argument_exception("amount", "must be finite and non-negative");
    
    current_health_ += amount;
    if (current_health_ > 100.0) 
        current_health_ = 100.0;
}

void Plant::update(double dt, double bed_moisture, double bed_ph, double light_intensity, double bed_co2, double weather_factor) {
    if (get_is_dead()) return;

    if (!std::isfinite(dt) || dt <= 0.0) return;

    const double moisture_factor = std::clamp(1.0 - std::abs(bed_moisture - optimal_humidity_) / std::max(1.0, optimal_humidity_), 0.0, 1.0);
    const double ph_factor = std::clamp(1.0 - std::abs(bed_ph - optimal_ph_) / 3.5, 0.0, 1.0);
    const double light_factor = std::clamp(light_intensity / std::max(1.0, get_optimal_light_intensity()), 0.0, 1.2);
    const double co2_factor = std::clamp(bed_co2 / std::max(1.0, optimal_co2_), 0.15, 1.15);
    const double condition = moisture_factor * ph_factor * std::min(1.0, light_factor) * std::min(1.0, co2_factor);
    if (condition < 0.48) damage((0.8 + (0.48 - condition) * 8.0) * dt);
    else heal(0.12 * dt);
    if (get_is_dead()) return;
    const double growth_speed = std::clamp(condition * std::clamp(weather_factor, 0.15, 1.15) * culture_growth_speed_, 0.02, 1.5);
    advance_stage(dt * growth_speed);
    height_ += 0.01 * dt * growth_speed;
}

double             Plant::get_height()              const noexcept { return height_; }
double             Plant::get_water_requirement()   const noexcept { return water_requirement_; }
double             Plant::get_current_health()      const noexcept { return current_health_; }
double             Plant::get_optimal_temperature() const noexcept { return optimal_temperature_; }
double             Plant::get_optimal_humidity()    const noexcept { return optimal_humidity_; }
double             Plant::get_optimal_co2() const noexcept { return optimal_co2_; }
double             Plant::get_optimal_ph() const noexcept { return optimal_ph_; }
int                Plant::get_bed_slot_index() const noexcept { return bed_slot_index_; }
double             Plant::get_culture_growth_speed() const noexcept { return culture_growth_speed_; }
Growth_stage       Plant::get_stage()               const noexcept { return stage_; }
double             Plant::get_stage_progress()      const noexcept { return stage_progress_; }
double             Plant::get_stage_duration()      const noexcept { return stage_duration_hours_; }
bool               Plant::get_is_dead()             const noexcept { return stage_ == Growth_stage::Dead; }
bool               Plant::get_is_mature()           const noexcept { return stage_ == Growth_stage::Fruiting; }

double Plant::get_hours_until_mature() const noexcept {
    if (stage_ == Growth_stage::Fruiting || stage_ == Growth_stage::Dead) return 0.0;
    
    double remaining = (1.0 - stage_progress_) * stage_duration_hours_;
    
    switch (stage_) {
    case Growth_stage::Seed:
        remaining += 48.0 + 36.0 + 72.0;
        break;
    case Growth_stage::Vegetative:
        remaining += 36.0 + 72.0;
        break;
    case Growth_stage::Flowering:
        remaining += 72.0;
        break;
    default: break;
    }
    return remaining;
}

void Plant::set_height(double value) {
    if (value < 0.0) 
        throw Invalid_argument_exception("height", "must be non-negative");
    height_ = value;
}

void Plant::set_water_requirement(double value) {
    if (value < 0.0) 
        throw Invalid_argument_exception("water_requirement", "must be non-negative");
    water_requirement_ = value;
}

void Plant::set_current_health(double value) {
    if (value < 0.0 || value > 100.0) 
        throw Invalid_argument_exception("current_health", "must be in [0, 100]");
    current_health_ = value;
}

void Plant::set_optimal_temperature(double value) {
    if (!std::isfinite(value) || value < -20.0 || value > 80.0) throw Invalid_argument_exception("optimal_temperature", "must be finite and in [-20, 80]");
    optimal_temperature_ = value;
}

void Plant::set_optimal_humidity(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 100.0)
        throw Invalid_argument_exception("optimal_humidity", "must be finite and in [0, 100]");
    optimal_humidity_ = value;
}

void Plant::set_optimal_co2(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 10000.0)
        throw Invalid_argument_exception("optimal_co2", "must be finite and in [0, 10000]");
    optimal_co2_ = value;
}

void Plant::set_bed_slot_index(int value) {
    if (value < -1) throw Invalid_argument_exception("bed_slot_index", "must be >= -1");
    bed_slot_index_ = value;
}

void Plant::set_optimal_ph(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 14.0)
        throw Invalid_argument_exception("optimal_ph", "must be finite and in [0, 14]");
    optimal_ph_ = value;
}

void Plant::set_culture_growth_speed(double value) {
    if (!std::isfinite(value) || value <= 0.0 || value > 10.0) throw Invalid_argument_exception("culture_growth_speed", "must be in (0, 10]");
    culture_growth_speed_ = value;
}

void Plant::set_stage(Growth_stage value) {
    stage_ = value;
}

void Plant::set_stage_progress(double value) {
    if (value < 0.0 || value > 1.0) 
        throw Invalid_argument_exception("stage_progress", "must be in [0, 1]");
    stage_progress_ = value;
}

void Plant::set_stage_duration(double value) {
    if (value <= 0.0) 
        throw Invalid_argument_exception("stage_duration", "must be positive");
    stage_duration_hours_ = value;
}