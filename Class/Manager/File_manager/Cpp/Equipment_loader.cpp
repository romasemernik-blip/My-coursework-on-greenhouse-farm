#include "Class/Manager/File_manager/Header/Path_utils.h"
#include "Class/Manager/File_manager/Header/Equipment_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Air_conditioner.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_regulator.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_generator.h" 
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Humidity_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Solar_panel.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Soil_conditioner_equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Fertilizer_Equipment.h"
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <cmath>
#include <string_view>

namespace {
double parse_finite_double(std::string_view value) {
    std::size_t consumed = 0;
    const double parsed = std::stod(std::string(value), &consumed);
    if (consumed != value.size() || !std::isfinite(parsed))
        throw std::invalid_argument("Некорректное числовое значение.");
    return parsed;
}
bool parse_boolean(std::string_view value) {
    if (value == "1") return true;
    if (value == "0") return false;
    throw std::invalid_argument("Логическое значение должно быть 0 или 1.");
}
void trim(std::string& value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        value.clear();
        return;
    }
    const auto last = value.find_last_not_of(" \t\r\n");
    value = value.substr(first, last - first + 1);
}

struct Equipment_record {
    std::string type;
    std::string name;
    double energy = 0.0;
    double wear = 0.0;
    double resource = 100.0;
    double consumption = 1.0;
    double brightness = 50.0;
    double spectrum = 550.0;
    double sensor_value = 0.0;
    double generation_rate = 25.0;
    double target_value = -1.0;
    double repair_hours = 0.0;
    double required_spare_parts = -1.0;
    std::string repair_agronomist;
    std::string repair_agronomists;
    bool repairing = false;
    bool broken = false;
    bool is_on = false;

    void reset() { *this = Equipment_record{}; }
};

void apply_equipment_field(Equipment_record& record,
                           std::string_view key,
                           std::string_view value) {
    if (key == "type") record.type = std::string(value);
    else if (key == "name") record.name = std::string(value);
    else if (key == "energy") record.energy = parse_finite_double(value);
    else if (key == "broken") record.broken = parse_boolean(value);
    else if (key == "on") record.is_on = parse_boolean(value);
    else if (key == "wear") record.wear = parse_finite_double(value);
    else if (key == "repairing") record.repairing = (value == "1");
    else if (key == "repair_agronomist") record.repair_agronomist = std::string(value);
    else if (key == "repair_agronomists") record.repair_agronomists = std::string(value);
    else if (key == "repair_hours") record.repair_hours = parse_finite_double(value);
    else if (key == "required_spare_parts") record.required_spare_parts = parse_finite_double(value);
    else if (key == "resource") record.resource = parse_finite_double(value);
    else if (key == "consumption") record.consumption = parse_finite_double(value);
    else if (key == "brightness") record.brightness = parse_finite_double(value);
    else if (key == "spectrum") record.spectrum = parse_finite_double(value);
    else if (key == "sensor_value") record.sensor_value = parse_finite_double(value);
    else if (key == "generation_rate") record.generation_rate = parse_finite_double(value);
    else if (key == "target_value") record.target_value = parse_finite_double(value);
}

void restore_repair_state(Equipment& equipment, const Equipment_record& record) {
    equipment.set_is_broken(record.broken);
    equipment.set_is_on(record.is_on);
    equipment.set_wear_level(record.wear);
    if (!record.repairing || (!record.broken && record.wear < 10.0) || record.repair_hours <= 0.0) {
        return;
    }

    if (record.repair_agronomists.empty()) {
        if (!record.repair_agronomist.empty()) {
            equipment.start_repair(record.repair_agronomist, record.repair_hours);
        }
        return;
    }

    std::size_t begin = 0;
    while (begin <= record.repair_agronomists.size()) {
        const auto end = record.repair_agronomists.find(';', begin);
        const auto length = end == std::string::npos
            ? std::string::npos : end - begin;
        if (const std::string repairer = record.repair_agronomists.substr(begin, length); !repairer.empty()) {
            if (!equipment.get_repair_in_progress()) {
                equipment.start_repair(repairer, record.repair_hours);
            } else {
                equipment.add_repair_agronomist(repairer);
            }
        }
        if (end == std::string::npos) {
            break;
        }
        begin = end + 1;
    }
}

std::unique_ptr<Equipment> create_sensor_equipment(const Equipment_record& record) {
    if (record.type == "Light_sensor") {
        auto sensor = std::make_unique<Light_sensor>(record.name, record.energy);
        sensor->set_environment_value(record.sensor_value);
        sensor->read();
        return sensor;
    }
    if (record.type == "CO2_sensor") {
        auto sensor = std::make_unique<CO2_sensor>(record.name, record.energy);
        sensor->set_environment_value(record.sensor_value);
        sensor->read();
        return sensor;
    }
    if (record.type == "Humidity_sensor") {
        auto sensor = std::make_unique<Humidity_sensor>(record.name, record.energy);
        sensor->set_environment_value(record.sensor_value);
        sensor->read();
        return sensor;
    }
    return nullptr;
}

std::unique_ptr<Equipment> create_permanent_equipment(const Equipment_record& record) {
    if (record.type == "Air_conditioner") {
        const double target = record.target_value > 0.0 ? record.target_value : 22.0;
        return std::make_unique<Air_conditioner>(record.name, record.energy, target);
    }
    if (record.type == "CO2_regulator") {
        const double target = record.target_value > 0.0 ? record.target_value : 800.0;
        return std::make_unique<CO2_regulator>(record.name, record.energy, target);
    }
    if (record.type == "CO2_generator")
        return std::make_unique<CO2_generator>(record.name, record.energy, record.consumption);
    if (record.type == "Ventilation_equipment")
        return std::make_unique<Ventilation_equipment>(record.name, record.energy);
    if (record.type == "Lighting") {
        auto light = std::make_unique<Lighting>(record.name, record.energy,
                                                record.brightness, record.spectrum);
        light->set_spectrum(record.spectrum);
        return light;
    }
    if (record.type == "Solar_panel")
        return std::make_unique<Solar_panel>(record.name, record.generation_rate);
    return create_sensor_equipment(record);
}

std::unique_ptr<Equipment> create_resource_equipment(const Equipment_record& record) {
    if (record.type == "Soil_conditioner_equipment")
        return std::make_unique<Soil_conditioner_equipment>(record.name, record.energy,
            record.resource, record.consumption);
    if (record.type == "Watering_equipment")
        return std::make_unique<Watering_equipment>(record.name, record.energy,
            record.resource, record.consumption);
    if (record.type == "Fertilizer_equipment")
        return std::make_unique<Fertilizer_equipment>(record.name, record.energy,
            record.resource, record.consumption);
    return nullptr;
}

double default_spare_parts_for_type(const std::string& type) {
    if (type == "Lighting" || type == "Soil_conditioner_equipment" || type == "CO2_regulator") return 2.0;
    if (type == "Air_conditioner") return 2.5;
    if (type == "CO2_generator") return 2.0;
    if (type == "Ventilation_equipment") return 1.5;
    if (type == "Light_sensor" || type == "CO2_sensor" || type == "Humidity_sensor") return 0.5;
    if (type == "Solar_panel") return 3.0;
    if (type == "Fertilizer_equipment") return 1.5;
    return 1.0;
}

std::unique_ptr<Equipment> create_equipment(const Equipment_record& record) {
    if (record.type.empty() || record.name.empty()) {
        throw Invalid_argument_exception("equipment", "Не указаны тип или название оборудования.");
    }

    auto equipment = create_permanent_equipment(record);
    if (!equipment) equipment = create_resource_equipment(record);
    if (!equipment) {
        throw Invalid_argument_exception("equipment_type", "Неизвестный тип оборудования: " + record.type);
    }

    const double spare_parts = record.required_spare_parts >= 0.0
        ? record.required_spare_parts : default_spare_parts_for_type(record.type);
    equipment->set_required_spare_parts(spare_parts);
    restore_repair_state(*equipment, record);
    return equipment;
}

void process_equipment_line(std::string_view line, const std::string& path,
                            std::size_t line_number,
                            Collection<std::unique_ptr<Equipment>>& result,
                            Equipment_record& record) {
    if (line == "[EQUIPMENT]") {
        record.reset();
        return;
    }
    if (line == "[/EQUIPMENT]") {
        try {
            auto equipment = create_equipment(record);
            if (equipment) result.push_back(std::move(equipment));
        } catch (const Greenhouse_exception& error) {
            throw File_format_exception(path, line_number,
                std::string("invalid equipment data: ") + error.what());
        } catch (const std::invalid_argument& error) {
            throw File_format_exception(path, line_number,
                std::string("invalid equipment data: ") + error.what());
        } catch (const std::out_of_range& error) {
            throw File_format_exception(path, line_number,
                std::string("equipment value is out of range: ") + error.what());
        }
        return;
    }
    const auto separator = line.find('=');
    if (separator == std::string::npos) return;
    const auto key = line.substr(0, separator);
    const auto value = line.substr(separator + 1);
    try {
        apply_equipment_field(record, key, value);
    } catch (const std::invalid_argument& error) {
        throw File_format_exception(path, line_number,
            std::string("invalid numeric value: ") + error.what());
    } catch (const std::out_of_range& error) {
        throw File_format_exception(path, line_number,
            std::string("numeric value is out of range: ") + error.what());
    }
}


void write_equipment_specific_fields(std::ostream& file, const Equipment& equipment) {
    const std::string& type = equipment.get_type();
    if (type == "Lighting") {
        if (const auto* light = dynamic_cast<const Lighting*>(&equipment)) {
            file << "brightness=" << light->get_brightness() << "\n";
            file << "spectrum=" << light->get_spectrum_nm() << "\n";
        }
    } else if (type == "Air_conditioner") {
        if (const auto* conditioner = dynamic_cast<const Air_conditioner*>(&equipment))
            file << "target_value=" << conditioner->get_target_temperature() << "\n";
    } else if (type == "CO2_generator") {
        if (const auto* generator = dynamic_cast<const CO2_generator*>(&equipment))
            file << "consumption=" << generator->get_generation_rate() << "\n";
    } else if (type == "CO2_regulator") {
        if (const auto* regulator = dynamic_cast<const CO2_regulator*>(&equipment))
            file << "target_value=" << regulator->get_target_co2() << "\n";
    } else if (type == "Solar_panel") {
        if (const auto* panel = dynamic_cast<const Solar_panel*>(&equipment)) {
            file << "generation_rate=" << panel->get_generation_rate() << "\n";
        }
    } else if (type == "Light_sensor" || type == "CO2_sensor" || type == "Humidity_sensor") {
        if (const auto* sensor = dynamic_cast<const Sensor*>(&equipment)) {
            file << "sensor_value=" << sensor->get_last_value() << "\n";
        }
    } else if (type == "Watering_equipment" || type == "Fertilizer_equipment" ||
               type == "Soil_conditioner_equipment") {
        if (const auto* single = dynamic_cast<const Single_use_equipment*>(&equipment)) {
            file << "resource=" << single->get_resource_left() << "\n";
            file << "consumption=" << single->get_resource_consumption() << "\n";
        }
    }
}

}

void Equipment_loader::save(const std::string& path, const Collection<std::unique_ptr<Equipment>>& equipment) {
    std::ofstream file(path_from_utf8(path));
    if (!file.is_open()) throw File_open_exception(path, "writing");

    for (const auto& eq_ptr : equipment) {
        const Equipment* eq = eq_ptr.get();
        if (!eq) throw Invalid_argument_exception("equipment", "Обнаружена пустая запись оборудования.");
        file << "[EQUIPMENT]\n";
        file << "type=" << eq->get_type() << "\n";
        file << "name=" << eq->get_name() << "\n";
        file << "energy=" << eq->get_energy_requirement() << "\n";
        file << "broken=" << eq->get_is_broken() << "\n";
        file << "on=" << eq->get_is_on() << "\n";
        file << "wear=" << eq->get_wear_level() << "\n";
        file << "repairing=" << (eq->get_repair_in_progress() ? 1 : 0) << "\n";
        file << "repair_agronomist=" << eq->get_repair_agronomist() << "\n";
        file << "repair_agronomists=";
        for (std::size_t repairer_index = 0; repairer_index < eq->get_repair_agronomists().size(); ++repairer_index) {
            if (repairer_index) file << ';';
            file << eq->get_repair_agronomists()[repairer_index];
        }
        file << "\n";
        file << "repair_hours=" << eq->get_repair_hours_left() << "\n";
        file << "required_spare_parts=" << eq->get_required_spare_parts() << "\n";
        
        write_equipment_specific_fields(file, *eq);
        file << "[/EQUIPMENT]\n\n";
    }
    file.flush();
    if (!file) throw File_open_exception(path, "flushing");
    file.close();
    if (file.fail()) throw File_open_exception(path, "closing");
}

Collection<std::unique_ptr<Equipment>> Equipment_loader::load(const std::string& path) {
    std::ifstream file(path_from_utf8(path));
    if (!file.is_open()) {
        throw File_open_exception(path, "reading");
    }

    Collection<std::unique_ptr<Equipment>> result;
    Equipment_record record;
    bool inside_equipment = false;
    std::string line;
    std::size_t line_number = 0;

    while (std::getline(file, line)) {
        ++line_number;
        trim(line);
        if (line.empty() || line.front() == '#') continue;
        if (line == "[EQUIPMENT]") {
            if (inside_equipment) throw File_format_exception(path, line_number, "Вложенная запись оборудования.");
            inside_equipment = true;
        } else if (line == "[/EQUIPMENT]") {
            if (!inside_equipment) throw File_format_exception(path, line_number, "Закрывающая секция без открывающей.");
            inside_equipment = false;
        } else if (!inside_equipment) {
            throw File_format_exception(path, line_number, "Данные вне секции оборудования.");
        }
        process_equipment_line(line, path, line_number, result, record);
    }
    if (file.bad()) throw File_open_exception(path, "reading");
    if (inside_equipment) throw File_format_exception(path, line_number, "Файл заканчивается незакрытой записью оборудования.");
    return result;
}
