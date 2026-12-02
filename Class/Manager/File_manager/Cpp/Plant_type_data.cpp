#include "Class/Manager/File_manager/Header/Plant_type_data.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Config/Header/Config.h"
#include <cctype>
#include <cmath>
#include <string_view>


namespace {
bool is_russian_label(const std::string& value) {
    if (value.empty()) return false;
    for (std::size_t i = 0; i < value.size();) {
        const unsigned char c = static_cast<unsigned char>(value[i]);
        if (c < 0x80) {
            if (!((c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_')) return false;
            ++i;
            continue;
        }
        if (i + 1 >= value.size()) return false;
        const unsigned char next = static_cast<unsigned char>(value[i + 1]);
        const bool cyrillic = (c == 0xD0 && next >= 0x80 && next <= 0xBF) ||
                              (c == 0xD1 && next >= 0x80 && next <= 0xBF);
        if (!cyrillic) return false;
        i += 2;
    }
    return true;
}
}

Plant_type_data::Plant_type_data()
    : optimal_temperature_(Config::DEFAULT_OPTIMAL_TEMPERATURE)
    , optimal_humidity_(Config::DEFAULT_OPTIMAL_HUMIDITY)
    , water_requirement_(Config::DEFAULT_WATER_REQUIREMENT)
    , growth_speed_(Config::DEFAULT_GROWTH_SPEED)
    , visual_id_("plant")
{}

Plant_type_data::Plant_type_data(const std::string& type_name,
                                 double optimal_temperature,
                                 double optimal_humidity,
                                 double water_requirement,
                                 double growth_speed,
                                 const std::string& visual_id,
                                 double occupied_area,
                                 double optimal_light_intensity)
    : type_name_(type_name)
    , optimal_temperature_(optimal_temperature)
    , optimal_humidity_(optimal_humidity)
    , water_requirement_(water_requirement)
    , growth_speed_(growth_speed)
    , visual_id_(visual_id.empty() ? type_name : visual_id)
    , occupied_area_(Config::PLANT_FOOTPRINT_AREA)
    , optimal_light_intensity_(optimal_light_intensity)
{
    if (!is_russian_label(type_name))
        throw Invalid_argument_exception("type_name", "Название культуры должно содержать только русские буквы, цифры, пробелы и дефисы");
    if (!std::isfinite(optimal_temperature) || optimal_temperature < -20.0 || optimal_temperature > 80.0)
        throw Invalid_argument_exception("optimal_temperature", "must be finite and in [-20, 80]");
    if (optimal_humidity < Config::MIN_HUMIDITY || optimal_humidity > Config::MAX_HUMIDITY)
        throw Invalid_argument_exception("optimal_humidity", "must be in [0, 100]");
    if (!std::isfinite(water_requirement) || water_requirement < 0.0)
        throw Invalid_argument_exception("water_requirement", "must be non-negative");
    if (!std::isfinite(growth_speed) || growth_speed <= 0.0 || growth_speed > 10.0)
        throw Invalid_argument_exception("growth_speed", "must be positive");
    (void)occupied_area; // Legacy field is ignored: all cultures use one standard footprint.
    if (!std::isfinite(optimal_light_intensity) || optimal_light_intensity < 0.0 || optimal_light_intensity > 100.0) throw Invalid_argument_exception("optimal_light_intensity", "must be in [0, 100]");
    bool visual_id_valid = !visual_id_.empty();
    for (unsigned char c : visual_id_) {
        if (!(std::isalnum(c) || c == '_' || c == '-')) { visual_id_valid = false; break; }
    }
    if (!visual_id_valid) {
        if (visual_id.empty()) visual_id_ = "plant"; // legacy file without visual_id
        else throw Invalid_argument_exception("visual_id", "only ASCII letters, digits, underscore and hyphen are allowed");
    }
}

const std::string& Plant_type_data::get_type_name() const noexcept { return type_name_; }
double Plant_type_data::get_optimal_temperature() const noexcept { return optimal_temperature_; }
double Plant_type_data::get_optimal_humidity() const noexcept { return optimal_humidity_; }
double Plant_type_data::get_water_requirement() const noexcept { return water_requirement_; }
double Plant_type_data::get_growth_speed() const noexcept { return growth_speed_; }
const std::string& Plant_type_data::get_visual_id() const noexcept { return visual_id_; }
double Plant_type_data::get_occupied_area() const noexcept { return Config::PLANT_FOOTPRINT_AREA; }
double Plant_type_data::get_optimal_light_intensity() const noexcept { return optimal_light_intensity_; }

void Plant_type_data::set_type_name(const std::string& value) {
    if (!is_russian_label(value))
        throw Invalid_argument_exception("type_name", "Название культуры должно содержать только русские буквы, цифры, пробелы и дефисы");
    type_name_ = value;
}

void Plant_type_data::set_optimal_temperature(double value) {
    if (!std::isfinite(value) || value < -20.0 || value > 80.0) throw Invalid_argument_exception("optimal_temperature", "must be finite and in [-20, 80]");
    optimal_temperature_ = value;
}

void Plant_type_data::set_optimal_humidity(double value) {
    if (value < Config::MIN_HUMIDITY || value > Config::MAX_HUMIDITY)
        throw Invalid_argument_exception("optimal_humidity", "must be in [0, 100]");
    optimal_humidity_ = value;
}

void Plant_type_data::set_water_requirement(double value) {
    if (value < 0.0)
        throw Invalid_argument_exception("water_requirement", "must be non-negative");
    water_requirement_ = value;
}

void Plant_type_data::set_growth_speed(double value) {
    if (value <= 0.0)
        throw Invalid_argument_exception("growth_speed", "must be positive");
    growth_speed_ = value;
}