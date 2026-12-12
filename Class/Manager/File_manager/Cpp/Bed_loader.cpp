#include "Class/Manager/File_manager/Header/Path_utils.h"
#include "Class/Manager/File_manager/Header/Bed_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <string_view>

namespace {
void trim(std::string& value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        value.clear();
        return;
    }
    const auto last = value.find_last_not_of(" \t\r\n");
    value = value.substr(first, last - first + 1);
}

struct Plant_record {
    std::string id = "id";
    std::string type = "type";
    std::string visual_id;
    double optimal_light = 60.0;
    double growth_speed = 1.0;
    double height = 1.0;
    double water_requirement = 1.0;
    double temperature = 20.0;
    double humidity = 50.0;
    double ph = 6.5;
    double co2 = 800.0;
    double stage_progress = 0.0;
    double stage_duration = 100.0;
    int bed_slot = -1;
    int stage = 0;

    void reset() { *this = Plant_record{}; }

    std::unique_ptr<Plant> create() const {
        auto plant = std::make_unique<Plant>(id, type, height, water_requirement, temperature, humidity);
        plant->set_occupied_area(0.25);
        plant->set_visual_id(visual_id);
        plant->set_optimal_light_intensity(optimal_light);
        plant->set_optimal_ph(ph);
        plant->set_optimal_co2(co2);
        plant->set_bed_slot_index(bed_slot);
        plant->set_culture_growth_speed(growth_speed);
        plant->set_stage(static_cast<Growth_stage>(stage));
        double normalized_progress = stage_progress;
        if (normalized_progress > 1.0 && normalized_progress <= 100.0) {
            normalized_progress /= 100.0;
        }
        plant->set_stage_progress(normalized_progress);
        plant->set_stage_duration(stage_duration > 0.0 ? stage_duration : 100.0);
        return plant;
    }
};

void apply_bed_field(Bed& bed, std::string_view key, std::string_view value) {
    if (key == "row") bed.set_numb_row(std::stoi(std::string(value)));
    else if (key == "crop_row") bed.set_numb_crop_row(std::stoi(std::string(value)));
    else if (key == "length") bed.set_length(std::stod(std::string(value)));
    else if (key == "width") bed.set_width(std::stod(std::string(value)));
    else if (key == "pos_x") bed.set_position(std::stod(std::string(value)), bed.has_position() ? bed.get_position_y() : 0.0);
    else if (key == "pos_y") bed.set_position(bed.has_position() ? bed.get_position_x() : 0.0, std::stod(std::string(value)));
    else if (key == "light_intensity") bed.set_light_intensity(std::stod(std::string(value)));
    else if (key == "lighting_on") bed.set_lighting_on(std::stoi(std::string(value)) != 0);
    else if (key == "agronomist") bed.set_agronomist_name(value);
    else if (key == "ph") bed.set_soil_ph(std::stod(std::string(value)));
    else if (key == "moisture") bed.set_moisture(std::stod(std::string(value)));
    else if (key == "readiness") bed.set_readiness(std::stod(std::string(value)));
}

void apply_plant_field(Plant_record& plant, std::string_view key, std::string_view value) {
    if (key == "id") plant.id = std::string(value);
    else if (key == "type") plant.type = std::string(value);
    else if (key == "visual_id") plant.visual_id = std::string(value);
    else if (key == "optimal_light") plant.optimal_light = std::stod(std::string(value));
    else if (key == "height") plant.height = std::stod(std::string(value));
    else if (key == "occupied_area") static_cast<void>(std::stod(std::string(value)));
    else if (key == "water_req") plant.water_requirement = std::stod(std::string(value));
    else if (key == "opt_temp") plant.temperature = std::stod(std::string(value));
    else if (key == "opt_hum") plant.humidity = std::stod(std::string(value));
    else if (key == "opt_ph") plant.ph = std::stod(std::string(value));
    else if (key == "opt_co2") plant.co2 = std::stod(std::string(value));
    else if (key == "bed_slot") plant.bed_slot = std::stoi(std::string(value));
    else if (key == "growth_speed") plant.growth_speed = std::stod(std::string(value));
    else if (key == "stage") plant.stage = std::stoi(std::string(value));
    else if (key == "stage_prog") plant.stage_progress = std::stod(std::string(value));
    else if (key == "stage_dur") plant.stage_duration = std::stod(std::string(value));
}
void process_bed_line(const std::string& line, const std::string& path,
                      std::size_t line_number,
                      Collection<std::unique_ptr<Bed>>& result,
                      std::unique_ptr<Bed>& current_bed,
                      Plant_record& plant_record, bool& reading_plant) {
    if (line == "[BED]") {
        current_bed = std::make_unique<Bed>();
        reading_plant = false;
        return;
    }
    if (line == "[/BED]") {
        if (current_bed) result.push_back(std::move(current_bed));
        reading_plant = false;
        return;
    }
    if (line == "[PLANT]") {
        plant_record.reset();
        reading_plant = true;
        return;
    }
    if (line == "[/PLANT]") {
        if (current_bed) current_bed->add_plant(plant_record.create());
        reading_plant = false;
        return;
    }

    const auto separator = line.find('=');
    if (separator == std::string::npos) return;
    const auto key = line.substr(0, separator);
    const auto value = line.substr(separator + 1);
    try {
        if (reading_plant) apply_plant_field(plant_record, key, value);
        else if (current_bed) apply_bed_field(*current_bed, key, value);
    } catch (const Greenhouse_exception& error) {
        throw File_format_exception(path, line_number,
            "invalid value for key " + key + ": " + error.what());
    } catch (const std::invalid_argument& error) {
        throw File_format_exception(path, line_number,
            "invalid value for key " + key + ": " + error.what());
    } catch (const std::out_of_range& error) {
        throw File_format_exception(path, line_number,
            "out-of-range value for key " + key + ": " + error.what());
    }
}

}

void Bed_loader::save(const std::string& path, const Collection<std::unique_ptr<Bed>>& beds) {
    std::ofstream file(path_from_utf8(path));
    if (!file.is_open()) throw File_open_exception(path, "writing");

    for (const auto& b_ptr : beds) {
        const Bed* b = b_ptr.get();
        file << "[BED]\n";
        file << "row=" << b->get_numb_row() << "\n";
        file << "crop_row=" << b->get_numb_crop_row() << "\n";
        file << "length=" << b->get_length() << "\n";
        file << "width=" << b->get_width() << "\n";
        file << "pos_x=" << b->get_position_x() << "\n";
        file << "pos_y=" << b->get_position_y() << "\n";
        file << "light_intensity=" << b->get_light_intensity() << "\n";
        file << "lighting_on=" << (b->get_lighting_on() ? 1 : 0) << "\n";
        file << "agronomist=" << b->get_agronomist_name() << "\n";
        file << "ph=" << b->get_soil_ph() << "\n";
        file << "moisture=" << b->get_moisture() << "\n";
        file << "readiness=" << b->get_readiness() << "\n";

        for (std::size_t j = 0; j < b->get_plant_count(); ++j) {
            const Plant* p = b->get_plant(j);
            file << "  [PLANT]\n";
            file << "  id=" << p->get_id() << "\n";
            file << "  type=" << p->get_type() << "\n";
            file << "  visual_id=" << p->get_visual_id() << "\n";
            file << "  optimal_light=" << p->get_optimal_light_intensity() << "\n";
            file << "  height=" << p->get_height() << "\n";
            file << "  occupied_area=" << p->get_occupied_area() << "\n";
            file << "  water_req=" << p->get_water_requirement() << "\n";
            file << "  opt_temp=" << p->get_optimal_temperature() << "\n";
            file << "  opt_hum=" << p->get_optimal_humidity() << "\n";
            file << "  opt_ph=" << p->get_optimal_ph() << "\n";
            file << "  opt_co2=" << p->get_optimal_co2() << "\n";
            file << "  bed_slot=" << p->get_bed_slot_index() << "\n";
            file << "  growth_speed=" << p->get_culture_growth_speed() << "\n";
            file << "  stage=" << static_cast<int>(p->get_stage()) << "\n";
            file << "  stage_prog=" << p->get_stage_progress() << "\n";
            double dur = p->get_stage_duration();
            if (dur <= 0.0) dur = 100.0;
            file << "  stage_dur=" << dur << "\n";
            file << "  [/PLANT]\n";
        }
        file << "[/BED]\n\n";
    }
}

Collection<std::unique_ptr<Bed>> Bed_loader::load(const std::string& path) {
    std::ifstream file(path_from_utf8(path));
    if (!file.is_open()) {
        throw File_open_exception(path, "reading");
    }

    Collection<std::unique_ptr<Bed>> result;
    std::unique_ptr<Bed> current_bed;
    Plant_record plant_record;
    bool reading_plant = false;
    std::string line;
    std::size_t line_number = 0;

    while (std::getline(file, line)) {
        ++line_number;
        trim(line);
        if (line.empty() || line.front() == '#') continue;
        process_bed_line(line, path, line_number, result, current_bed,
                         plant_record, reading_plant);
    }
    return result;
}
