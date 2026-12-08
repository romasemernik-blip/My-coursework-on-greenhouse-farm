#pragma once

#include <string>
#include <string_view>

// Геометрические и энергетические характеристики теплицы.
class Greenhouse_properties {
private:
    friend class Greenhouse;
    std::string name_;
    double length_ = 0.0;
    double width_ = 0.0;
    double height_ = 0.0;
    double max_energy_ = 0.0;
    double current_energy_ = 0.0;

public:
    const std::string& get_name() const noexcept;
    double get_length() const noexcept;
    double get_width() const noexcept;
    double get_height() const noexcept;
    double get_max_energy() const noexcept;
    double get_current_energy() const noexcept;

    void set_name(std::string_view value);
    void set_length(double value);
    void set_width(double value);
    void set_height(double value);
    void set_max_energy(double value);
    void set_current_energy(double value);
};
