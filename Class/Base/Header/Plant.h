#pragma once
#include <string>
#include <string_view>
#include "Class/Base/Header/Growth_stage.h"
#include "Class/Base/Header/Plant_traits.h"
#include "Class/Base/Header/Plant_identity.h"
#include "Class/Base/Header/Plant_environment.h"

class Plant : public Plant_traits, public Plant_identity, public Plant_environment {
private:
    double height_ = 0.0;
    double water_requirement_ = 0.0;
    double current_health_ = 100.0;
    Growth_stage stage_ = Growth_stage::Seed;
    double stage_progress_ = 0.0;
    double stage_duration_hours_ = 24.0;
    double growth_speed_factor_ = 1.0;
    double mature_age_hours_ = 0.0;
    double severe_deviation_hours_ = 0.0;
    int bed_slot_index_ = -1;

public:
    Plant() = default;
    Plant(std::string_view id, std::string_view type, double height, double water_requirement, double optimal_temperature, double optimal_humidity);
    Plant(const Plant& other) = default;
    Plant(Plant&& other) noexcept = default;
    Plant& operator=(const Plant& other) = default;
    Plant& operator=(Plant&& other) noexcept = default;
    ~Plant() = default;

    void grow(double dt);
    void damage(double amount);
    void heal(double amount);
    void advance_stage(double dt);
    void accelerate_growth(double hours);
    void kill();

    double             get_height()              const noexcept;
    double             get_water_requirement()   const noexcept;
    double             get_current_health()      const noexcept;
    double             get_hours_until_mature()  const noexcept;
    int                get_bed_slot_index() const noexcept;
    Growth_stage       get_stage()               const noexcept;
    double             get_stage_progress()      const noexcept;
    double             get_stage_duration()      const noexcept;
    double             get_mature_age_hours() const noexcept;
    double             get_severe_deviation_hours() const noexcept;
    void               set_severe_deviation_hours(double value);
    void               set_mature_age_hours(double value);
    bool               get_is_dead()             const noexcept;
    bool               get_is_mature()           const noexcept;

    void set_height(double value);
    void set_water_requirement(double value);
    void set_current_health(double value);
    void set_bed_slot_index(int value);
    void set_stage(Growth_stage value);
    void set_stage_progress(double value);
    void set_stage_duration(double value);
    void update(double dt, double bed_moisture, double bed_ph, double light_intensity, double bed_co2, double weather_factor = 1.0, double bed_temperature = 20.0);
};