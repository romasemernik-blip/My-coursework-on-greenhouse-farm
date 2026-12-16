#pragma once
#include <string>
#include <string_view>

// Геометрия и параметры микроклимата грядки вынесены из класса состава.
class Bed_environment {
private:
    friend class Bed;
    int numb_row_ = 0;
    int numb_crop_row_ = 0;
    double soil_ph_ = 7.0;
    double moisture_ = 50.0;
    double readiness_ = 0.0;
    double co2_level_ = 420.0;
    double temperature_ = 20.0;
    double target_temperature_ = 22.0;
    double target_co2_ = 800.0;
    double weather_growth_factor_ = 1.0;
    double length_ = 0.0;
    double width_ = 0.0;
    double position_x_ = -1.0;
    double position_y_ = -1.0;
    double light_intensity_ = 60.0;
    bool lighting_on_ = false;
    std::string agronomist_name_;

public:
    Bed_environment() = default;
    Bed_environment(int numb_row, int numb_crop_row, double length, double width);
    int get_numb_row() const noexcept;
    int get_numb_crop_row() const noexcept;
    double get_soil_ph() const noexcept;
    double get_moisture() const noexcept;
    double get_readiness() const noexcept;
    double get_co2_level() const noexcept;
    double get_temperature() const noexcept;
    double get_target_temperature() const noexcept;
    double get_target_co2() const noexcept;
    double get_length() const noexcept;
    double get_width() const noexcept;
    double get_position_x() const noexcept;
    double get_position_y() const noexcept;
    bool has_position() const noexcept;
    void set_position(double x, double y);
    void set_numb_row(int value);
    void set_numb_crop_row(int value);
    void set_soil_ph(double value);
    void set_moisture(double value);
    void set_readiness(double value);
    void set_co2_level(double value);
    void set_temperature(double value);
    void set_target_temperature(double value);
    void set_target_co2(double value);
    void set_length(double value);
    void set_width(double value);
    void set_weather_growth_factor(double value) noexcept;
};
