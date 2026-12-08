#pragma once

#include <string_view>

// Параметры среды и целевые условия роста растения.
class Plant_environment {
private:
    friend class Plant;
    double optimal_temperature_ = 22.0;
    double optimal_humidity_ = 60.0;
    double optimal_co2_ = 800.0;
    double optimal_ph_ = 6.5;
    double culture_growth_speed_ = 1.0;

public:
    double get_optimal_temperature() const noexcept;
    double get_optimal_humidity() const noexcept;
    double get_optimal_co2() const noexcept;
    double get_optimal_ph() const noexcept;
    double get_culture_growth_speed() const noexcept;

    void set_optimal_temperature(double value);
    void set_optimal_humidity(double value);
    void set_optimal_co2(double value);
    void set_optimal_ph(double value);
    void set_culture_growth_speed(double value);
};
