#include "Class/Base/Header/Plant_traits.h"
#include "Class/Config/Header/Config.h"
#include "Class/Exception/Header/All_exception.h"
#include <cctype>
#include <cmath>

const std::string& Plant_traits::get_visual_id() const noexcept { return visual_id_; }
double Plant_traits::get_optimal_light_intensity() const noexcept { return optimal_light_intensity_; }
double Plant_traits::get_occupied_area() const noexcept { return occupied_area_; }
void Plant_traits::set_visual_id(std::string_view value) {
    if (value.empty()) throw Invalid_argument_exception("visual_id", "must not be empty");
    for (unsigned char c : value)
        if (!(std::isalnum(c) || c == '_' || c == '-'))
            throw Invalid_argument_exception("visual_id", "only ASCII letters, digits, underscore and hyphen are allowed");
    visual_id_ = value;
}
void Plant_traits::set_optimal_light_intensity(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 100.0)
        throw Invalid_argument_exception("optimal_light_intensity", "must be in [0, 100]");
    optimal_light_intensity_ = value;
}
void Plant_traits::set_occupied_area(double value) {
    if (!std::isfinite(value) || value <= 0.0)
        throw Invalid_argument_exception("occupied_area", "must be positive and finite");
    occupied_area_ = Config::PLANT_FOOTPRINT_AREA;
}
