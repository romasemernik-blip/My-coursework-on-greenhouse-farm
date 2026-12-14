#include "Class/Manager/File_manager/Header/Path_utils.h"
#include "Class/Manager/File_manager/Header/Progress_saver.h"
#include "Class/Exception/Header/All_exception.h"
#include <fstream>
#include <filesystem>
#include <sstream>
#include <string_view>
#include <stdexcept>
#include <cmath>

namespace {
double parse_finite_double(const std::string& value) {
    std::size_t consumed = 0;
    const double parsed = std::stod(value, &consumed);
    if (consumed != value.size() || !std::isfinite(parsed))
        throw std::invalid_argument("Некорректное числовое значение.");
    return parsed;
}
}

void Progress_saver::save(const std::string& path, const Greenhouse& greenhouse, const Storage& storage, const Time_manager& time_manager) {
    std::ofstream file(path_from_utf8(path));
    if (!file.is_open()) throw File_open_exception(path, "writing");

    file << "[TIME]\n";
    file << "total_hours=" << time_manager.get_total_hours() << "\n";
    file << "speed=" << time_manager.get_speed_multiplier() << "\n\n";

    file << "[GREENHOUSE]\n";
    file << "name=" << greenhouse.get_name() << "\n";
    file << "length=" << greenhouse.get_length() << "\n";
    file << "width=" << greenhouse.get_width() << "\n";
    file << "height=" << greenhouse.get_height() << "\n";
    file << "max_energy=" << greenhouse.get_max_energy() << "\n";
    file << "current_energy=" << greenhouse.get_current_energy() << "\n\n";

    file << "[STORAGE]\n";
    file << "capacity=" << storage.get_capacity() << "\n";
    for (const auto& [crop, amount] : storage.get_contents()) { 
        file << "item_" << crop << "=" << amount << "\n";
    }
    file.flush();
    if (!file) throw File_open_exception(path, "flushing");
    file.close();
    if (file.fail()) throw File_open_exception(path, "closing");
}

void Progress_saver::load(const std::string& path, Greenhouse& greenhouse, Storage& storage, Time_manager& time_manager) {
    std::ifstream file(path_from_utf8(path));
    if (!file.is_open()) throw File_open_exception(path, "reading");

    std::string line;
    std::size_t line_num = 0;

    while (std::getline(file, line)) {
        line_num++;
        if (line.empty() || line[0] == '[' || line[0] == '#') continue;

        auto pos = line.find('=');
        if (pos == std::string::npos) continue;

        auto key = line.substr(0, pos);
        auto val = line.substr(pos + 1);

        try {
            if (key == "total_hours") time_manager.set_total_hours(parse_finite_double(val));
            else if (key == "speed") time_manager.set_speed_multiplier(parse_finite_double(val));
            else if (key == "name") greenhouse.set_name(val);
            else if (key == "length") greenhouse.set_length(parse_finite_double(val));
            else if (key == "width") greenhouse.set_width(parse_finite_double(val));
            else if (key == "height") greenhouse.set_height(parse_finite_double(val));
            else if (key == "max_energy") greenhouse.set_max_energy(parse_finite_double(val));
            else if (key == "current_energy") greenhouse.set_current_energy(parse_finite_double(val));
            else if (key == "capacity") storage.set_capacity(parse_finite_double(val));
            else if (key.rfind("item_", 0) == 0) {
                storage.add(std::string_view(key).substr(5), parse_finite_double(val));
            }
        } catch (const Greenhouse_exception& error) {
            throw File_format_exception(path, line_num, "invalid value for key " + key + ": " + error.what());
        } catch (const std::invalid_argument& error) {
            throw File_format_exception(path, line_num, "invalid value for key " + key + ": " + error.what());
        } catch (const std::out_of_range& error) {
            throw File_format_exception(path, line_num, "value out of range for key " + key + ": " + error.what());
        }
    }
    if (file.bad()) throw File_open_exception(path, "reading");
}