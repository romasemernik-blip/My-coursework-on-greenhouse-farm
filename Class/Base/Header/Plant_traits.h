#pragma once
#include <string>
#include <string_view>

// Физические и визуальные параметры культуры отделены от её жизненного цикла.
class Plant_traits {
protected:
    std::string visual_id_;
    double optimal_light_intensity_ = 60.0;
    double occupied_area_ = 0.25;
public:
    const std::string& get_visual_id() const noexcept;
    double get_optimal_light_intensity() const noexcept;
    double get_occupied_area() const noexcept;
    void set_visual_id(std::string_view value);
    void set_optimal_light_intensity(double value);
    void set_occupied_area(double value);
};
