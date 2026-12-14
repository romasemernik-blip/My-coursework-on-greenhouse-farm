#include "Class/Manager/File_manager/Header/Path_utils.h"
#include "Class/Manager/File_manager/Header/Plant_type_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <string_view>

namespace {
Plant_type_configuration empty_plant_type_record() {
    Plant_type_configuration configuration;
    configuration.optimal_temperature = 0.0;
    configuration.optimal_humidity = 0.0;
    configuration.water_requirement = 0.0;
    configuration.growth_speed = 0.0;
    return configuration;
}

void apply_plant_type_field(Plant_type_configuration& configuration,
                            std::string_view key,
                            std::string_view value) {
    if (key == "name" || key == "name_ru") configuration.type_name = std::string(value);
    else if (key == "temp") configuration.optimal_temperature = std::stod(std::string(value));
    else if (key == "hum") configuration.optimal_humidity = std::stod(std::string(value));
    else if (key == "water") configuration.water_requirement = std::stod(std::string(value));
    else if (key == "speed") configuration.growth_speed = std::stod(std::string(value));
    else if (key == "visual_id") configuration.visual_id = std::string(value);
    else if (key == "occupied_area") {
        static_cast<void>(std::stod(std::string(value)));
        configuration.occupied_area = 0.25;
    } else if (key == "optimal_light") {
        configuration.optimal_light_intensity = std::stod(std::string(value));
    }
}
}

std::vector<Plant_type_data> Plant_type_loader::load(const std::string& path) {
    std::ifstream file(path_from_utf8(path));
    if (!file.is_open()) {
        throw File_open_exception(path, "reading");
    }

    std::vector<Plant_type_data> result;
    Plant_type_configuration configuration = empty_plant_type_record();
    std::string line;
    std::size_t line_number = 0;

    while (std::getline(file, line)) {
        ++line_number;
        if (line.empty() || line.front() == '#') {
            continue;
        }
        if (line == "[TYPE]") {
            configuration = empty_plant_type_record();
            continue;
        }
        if (line == "[/TYPE]") {
            try {
                result.emplace_back(configuration);
            } catch (const Greenhouse_exception& error) {
                throw File_format_exception(path, line_number,
                    std::string("Error creating type: ") + error.what());
            } catch (const std::invalid_argument& error) {
                throw File_format_exception(path, line_number,
                    std::string("Invalid type data: ") + error.what());
            } catch (const std::out_of_range& error) {
                throw File_format_exception(path, line_number,
                    std::string("Type data is out of range: ") + error.what());
            }
            continue;
        }

        const auto separator = line.find('=');
        if (separator == std::string::npos) {
            continue;
        }
        const auto key = line.substr(0, separator);
        const auto value = line.substr(separator + 1);
        try {
            apply_plant_type_field(configuration, key, value);
        } catch (const std::invalid_argument& error) {
            throw File_format_exception(path, line_number,
                std::string("invalid numeric value: ") + error.what());
        } catch (const std::out_of_range& error) {
            throw File_format_exception(path, line_number,
                std::string("numeric value is out of range: ") + error.what());
        }
    }
    if (file.bad()) throw File_open_exception(path, "reading");
    return result;
}

void Plant_type_loader::save(const std::string& path, const std::vector<Plant_type_data>& types) {
    std::ofstream file(path_from_utf8(path));
    if (!file.is_open()) throw File_open_exception(path, "writing");

    for (const auto& t : types) {
        file << "[TYPE]\n";
        file << "name_ru=" << t.get_type_name() << "\n";
        file << "temp=" << t.get_optimal_temperature() << "\n";
        file << "hum=" << t.get_optimal_humidity() << "\n";
        file << "water=" << t.get_water_requirement() << "\n";
        file << "speed=" << t.get_growth_speed() << "\n";
        file << "visual_id=" << t.get_visual_id() << "\n";
        file << "occupied_area=" << t.get_occupied_area() << "\n";
        file << "optimal_light=" << t.get_optimal_light_intensity() << "\n";
        file << "[/TYPE]\n\n";
    }
}