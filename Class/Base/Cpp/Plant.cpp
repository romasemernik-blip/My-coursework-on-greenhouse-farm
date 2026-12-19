#include "Class/Base/Header/Plant.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>
#include <algorithm>
#include <cctype>

Plant::Plant(std::string_view id, std::string_view type, double height, double water_requirement, double optimal_temperature, double optimal_humidity)
    : Plant_identity(), height_(height), water_requirement_(water_requirement) 
{
    set_id(id);
    set_type(type);
    set_optimal_temperature(optimal_temperature);
    set_optimal_humidity(optimal_humidity);
    if (!std::isfinite(height) || height < 0.0)
        throw Invalid_argument_exception("height", "must be finite and non-negative");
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
            stage_duration_hours_ = 24.0;
            break;
        case Growth_stage::Vegetative:
            stage_ = Growth_stage::Flowering;
            stage_duration_hours_ = 24.0;
            break;
        case Growth_stage::Flowering:
            stage_ = Growth_stage::Fruiting;
            stage_duration_hours_ = 48.0;
            break;
        case Growth_stage::Fruiting:
            // Сбор разрешается только после полного завершения плодоношения.
            stage_ = Growth_stage::Mature;
            mature_age_hours_ = 0.0;
            stage_progress_ = 1.0;
            return;
        case Growth_stage::Mature:
        case Growth_stage::Dead:
            stage_progress_ = 1.0;
            return;
        }
    }
}

void Plant::accelerate_growth(double hours) {
    if (!std::isfinite(hours) || hours < 0.0)
        throw Invalid_argument_exception("growth_boost", "must be finite and non-negative");
    if (get_is_dead() || get_is_mature() || hours == 0.0) return;
    const double effective_hours = std::min(hours, get_hours_until_mature());
    advance_stage(hours);
    height_ += 0.01 * effective_hours;
}

void Plant::kill() {
    stage_ = Growth_stage::Dead;
    stage_progress_ = 0.0;
}

void Plant::damage(double amount) {
    // Созревание — готовность к сбору, а не стадия гибели.
    // После созревания здоровье не уменьшается из-за продолжающегося ухода/погодных тиков.
    if (get_is_mature() || get_is_dead()) return;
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

void Plant::update(double dt, double bed_moisture, double bed_ph, double light_intensity, double bed_co2, double weather_factor, double bed_temperature) {
    if (get_is_dead()) return;
    if (!std::isfinite(dt) || dt <= 0.0) return;
    // Созревший урожай остаётся доступным для сбора три игровых суток.
    if (get_is_mature()) {
        mature_age_hours_ += dt;
        if (mature_age_hours_ >= 72.0) kill();
        return;
    }

    const bool potato = get_visual_id() == "potato";
    // Картофель менее чувствителен к колебаниям влажности, света и pH.
    const double moisture_tolerance = potato ? 1.65 : 1.50;
    const double moisture_deviation = std::abs(bed_moisture - optimal_humidity_);
    const double moisture_factor = std::clamp(1.0 - moisture_deviation / std::max(30.0, optimal_humidity_ * moisture_tolerance), 0.0, 1.0);
    const double ph_deviation = std::abs(bed_ph - optimal_ph_);
    const double ph_factor = std::clamp(1.0 - ph_deviation / (potato ? 4.5 : 4.0), 0.0, 1.0);
    const double light_ratio = light_intensity / std::max(1.0, get_optimal_light_intensity());
    const double light_factor = std::clamp(light_ratio, 0.0, 1.0);
    const double co2_factor = std::clamp(0.80 + (bed_co2 - 420.0) / 2500.0, 0.55, 1.10);
    const double temperature_deviation = std::abs(bed_temperature - optimal_temperature_);
    const double temperature_factor = std::clamp(1.0 - temperature_deviation / 28.0, 0.0, 1.0);
    const bool waterlogging = bed_moisture > std::min(99.0, optimal_humidity_ * (potato ? 2.60 : 2.40));
    const bool severe_drought = bed_moisture < std::max(2.0, optimal_humidity_ * (potato ? 0.025 : 0.04));
    const bool toxic_ph = ph_deviation > (potato ? 6.0 : 5.5);
    const bool light_starvation = light_ratio < (potato ? 0.01 : 0.015);
    const bool temperature_extreme = temperature_deviation > 25.0;
    const int severe_stressors = static_cast<int>(waterlogging) + static_cast<int>(severe_drought) +
                                 static_cast<int>(toxic_ph) + static_cast<int>(light_starvation) + static_cast<int>(temperature_extreme);
    const double condition =
        0.25 * moisture_factor + 0.15 * ph_factor + 0.20 * light_factor +
        0.15 * co2_factor + 0.25 * temperature_factor;
    // Если суммарное соответствие условиям ниже 20% (отклонение более 80%),
    // отсчитываем непрерывные 72 игровых часа критических условий.
    if (condition <= 0.20) {
        severe_deviation_hours_ += dt;
        if (severe_deviation_hours_ >= 72.0) {
            kill();
            return;
        }
    } else {
        severe_deviation_hours_ = 0.0;
    }

    if (severe_stressors > 0) {
        damage((0.10 + 0.12 * severe_stressors + (waterlogging ? 0.04 : 0.0)) * dt);
    } else if (condition < 0.48) {
        damage((0.06 + (0.48 - condition) * 0.22) * dt);
    } else if (condition < 0.72) {
        damage(0.025 * dt);
    } else {
        heal(0.18 * dt);
    }
    if (get_is_dead()) return;
    const double growth_speed = std::clamp(condition * std::clamp(weather_factor, 0.65, 1.05) * culture_growth_speed_ * (potato ? 1.10 : 1.0), 0.55, potato ? 1.35 : 1.25);
    growth_speed_factor_ = growth_speed;
    advance_stage(dt * growth_speed);
    height_ += 0.01 * dt * growth_speed;
}

double             Plant::get_height()              const noexcept { return height_; }
double             Plant::get_water_requirement()   const noexcept { return water_requirement_; }
double             Plant::get_current_health()      const noexcept { return current_health_; }
int                Plant::get_bed_slot_index() const noexcept { return bed_slot_index_; }
Growth_stage       Plant::get_stage()               const noexcept { return stage_; }
double             Plant::get_stage_progress()      const noexcept { return stage_progress_; }
double             Plant::get_stage_duration()      const noexcept { return stage_duration_hours_; }
double             Plant::get_mature_age_hours() const noexcept { return mature_age_hours_; }
double             Plant::get_severe_deviation_hours() const noexcept { return severe_deviation_hours_; }
void Plant::set_severe_deviation_hours(double value) {
    if (!std::isfinite(value) || value < 0.0)
        throw Invalid_argument_exception("severe_deviation_hours", "must be finite and non-negative");
    severe_deviation_hours_ = value;
}
void Plant::set_mature_age_hours(double value) {
    if (!std::isfinite(value) || value < 0.0) throw Invalid_argument_exception("mature_age", "must be non-negative");
    mature_age_hours_ = value;
    if (mature_age_hours_ >= 72.0 && get_is_mature()) kill();
}
bool               Plant::get_is_dead()             const noexcept { return stage_ == Growth_stage::Dead; }
bool               Plant::get_is_mature()           const noexcept { return stage_ == Growth_stage::Mature; }

double Plant::get_hours_until_mature() const noexcept {
    if (stage_ == Growth_stage::Mature || stage_ == Growth_stage::Dead) return 0.0;
    
    double remaining = (1.0 - stage_progress_) * stage_duration_hours_;
    
    switch (stage_) {
    case Growth_stage::Seed:
        remaining += 24.0 + 24.0 + 48.0;
        break;
    case Growth_stage::Vegetative:
        remaining += 24.0 + 48.0;
        break;
    case Growth_stage::Flowering:
        remaining += 48.0;
        break;
    case Growth_stage::Fruiting:
    case Growth_stage::Mature:
    case Growth_stage::Dead:
        break;
    default: break;
    }
    // Показываем оставшееся календарное игровое время с учётом
    // фактической скорости роста при текущих условиях.
    return remaining / std::max(0.08, growth_speed_factor_);
}

void Plant::set_height(double value) {
    if (!std::isfinite(value) || value < 0.0) 
        throw Invalid_argument_exception("height", "must be non-negative");
    height_ = value;
}

void Plant::set_water_requirement(double value) {
    if (!std::isfinite(value) || value < 0.0) 
        throw Invalid_argument_exception("water_requirement", "must be non-negative");
    water_requirement_ = value;
}

void Plant::set_current_health(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 100.0) 
        throw Invalid_argument_exception("current_health", "must be in [0, 100]");
    current_health_ = value;
}




void Plant::set_bed_slot_index(int value) {
    if (value < -1) throw Invalid_argument_exception("bed_slot_index", "must be >= -1");
    bed_slot_index_ = value;
}



void Plant::set_stage(Growth_stage value) {
    if (const auto stage_value = static_cast<int>(value);
        stage_value < static_cast<int>(Growth_stage::Seed) ||
        stage_value > static_cast<int>(Growth_stage::Dead)) {
        throw Invalid_argument_exception("growth_stage", "unknown growth stage");
    }
    stage_ = value;
}

void Plant::set_stage_progress(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 1.0) 
        throw Invalid_argument_exception("stage_progress", "must be in [0, 1]");
    stage_progress_ = value;
}

void Plant::set_stage_duration(double value) {
    if (!std::isfinite(value) || value <= 0.0) 
        throw Invalid_argument_exception("stage_duration", "must be positive");
    stage_duration_hours_ = value;
}