#include "Class/Manager/File_manager/Header/Equipment_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Fertilizer_Equipment.h"
#include <fstream>
#include <filesystem>

namespace { 
    void trim(std::string& s) {
        s.erase(0, s.find_first_not_of(" \t\r\n"));
        s.erase(s.find_last_not_of(" \t\r\n") + 1);
    }
}

void Equipment_loader::save(const std::string& path, const Collection<std::unique_ptr<Equipment>>& equipment) {
    std::ofstream file(std::filesystem::u8path(path));
    if (!file.is_open()) throw File_open_exception(path, "writing");

    for (const auto& eq_ptr : equipment) {
        const Equipment* eq = eq_ptr.get();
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
        
        if (eq->get_type() == "Lighting") {
            const auto* light = dynamic_cast<const Lighting*>(eq);
            if (light) {
                file << "brightness=" << light->get_brightness() << "\n";
                file << "spectrum=" << light->get_spectrum_nm() << "\n";
            }
        } else if (eq->get_type() == "Light_sensor") {
            const auto* sensor = dynamic_cast<const Light_sensor*>(eq);
            if (sensor) file << "sensor_value=" << sensor->get_last_value() << "\n";
        } else if (eq->get_type() == "CO2_sensor") {
            const auto* sensor = dynamic_cast<const CO2_sensor*>(eq);
            if (sensor) file << "sensor_value=" << sensor->get_last_value() << "\n";
        } else if (eq->get_type() == "Watering_equipment" ||
                   eq->get_type() == "Fertilizer_equipment") {
            const auto* single = dynamic_cast<const Single_use_equipment*>(eq);
            if (single) {
                file << "resource=" << single->get_resource_left() << "\n";
                file << "consumption=" << single->get_resource_consumption() << "\n";
            }
        }
        file << "[/EQUIPMENT]\n\n";
    }
}

Collection<std::unique_ptr<Equipment>> Equipment_loader::load(const std::string& path) {
    std::ifstream file(std::filesystem::u8path(path));
    if (!file.is_open()) throw File_open_exception(path, "reading");

    Collection<std::unique_ptr<Equipment>> result;
    std::string line;
    std::size_t line_num = 0;

    std::string type, name;
    double energy = 0, wear = 0, resource = 100;
    double consumption = 1.0, brightness = 50.0, spectrum = 550.0, sensor_value = 0.0, repair_hours = 0.0;
    std::string repair_agronomist;
    std::string repair_agronomists;
    bool repairing = false;
    bool broken = false, is_on = false;

    while (std::getline(file, line)) {
        line_num++;
        trim(line);
        if (line.empty() || line[0] == '#') continue;

        if (line == "[EQUIPMENT]") {
            type = ""; name = ""; energy = 0; wear = 0; resource = 100;
            consumption = 1.0; brightness = 50.0; spectrum = 550.0; sensor_value = 0.0;
            broken = false; is_on = false; repairing = false; repair_agronomist.clear(); repair_agronomists.clear(); repair_hours = 0.0;
        } else if (line == "[/EQUIPMENT]") {
            try {
                std::unique_ptr<Equipment> eq;
                if (type == "Ventilation_equipment") {
                    eq = std::make_unique<Ventilation_equipment>(name, energy);
                } else if (type == "Lighting") {
                    auto light = std::make_unique<Lighting>(name, energy, brightness, spectrum);
                    light->set_spectrum(spectrum);
                    eq = std::move(light);
                } else if (type == "Light_sensor") {
                    auto sensor = std::make_unique<Light_sensor>(name, energy);
                    sensor->set_environment_value(sensor_value); sensor->read(); eq = std::move(sensor);
                } else if (type == "CO2_sensor") {
                    auto sensor = std::make_unique<CO2_sensor>(name, energy);
                    sensor->set_environment_value(sensor_value); sensor->read(); eq = std::move(sensor);
                } else if (type == "Watering_equipment") {
                    eq = std::make_unique<Watering_equipment>(name, energy, resource, consumption);
                } else if (type == "Fertilizer_equipment") {
                    eq = std::make_unique<Fertilizer_equipment>(name, energy, resource, consumption);
                }
                
                if (eq) {
                    eq->set_is_broken(broken);
                    eq->set_is_on(is_on);
                    eq->set_wear_level(wear);
                    if (repairing && broken && repair_hours > 0.0) {
                        if (!repair_agronomists.empty()) {
                            std::size_t begin = 0;
                            while (begin <= repair_agronomists.size()) {
                                const std::size_t end = repair_agronomists.find(';', begin);
                                const std::string name = repair_agronomists.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
                                if (!name.empty()) {
                                    if (!eq->get_repair_in_progress()) eq->start_repair(name, repair_hours);
                                    else eq->add_repair_agronomist(name);
                                }
                                if (end == std::string::npos) break;
                                begin = end + 1;
                            }
                        } else if (!repair_agronomist.empty()) eq->start_repair(repair_agronomist, repair_hours);
                    }
                    result.push_back(std::move(eq));
                }
            } catch (const std::exception&) {
                throw File_format_exception(path, line_num, "invalid equipment data");
            }
        } else {
            auto pos = line.find('=');
            if (pos == std::string::npos) continue;
            auto key = line.substr(0, pos);
            auto val = line.substr(pos + 1);

            try {
                if (key == "type") type = val;
                else if (key == "name") name = val;
                else if (key == "energy") energy = std::stod(val);
                else if (key == "broken") broken = (val == "1");
                else if (key == "on") is_on = (val == "1");
                else if (key == "wear") wear = std::stod(val);
                else if (key == "repairing") repairing = (val == "1");
                else if (key == "repair_agronomist") repair_agronomist = val;
                else if (key == "repair_agronomists") repair_agronomists = val;
                else if (key == "repair_hours") repair_hours = std::stod(val);
                else if (key == "resource") resource = std::stod(val);
                else if (key == "consumption") consumption = std::stod(val);
                else if (key == "brightness") brightness = std::stod(val);
                else if (key == "spectrum") spectrum = std::stod(val);
                else if (key == "sensor_value") sensor_value = std::stod(val);
            } catch (...) { throw File_format_exception(path, line_num, "invalid numeric value"); }
        }
    }
    return result;
}