#include "Class/Manager/File_manager/Header/Bed_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include <fstream>
#include <filesystem>

namespace {
    void trim(std::string& s) {
        s.erase(0, s.find_first_not_of(" \t\r\n"));
        s.erase(s.find_last_not_of(" \t\r\n") + 1);
    }
}

void Bed_loader::save(const std::string& path, const Collection<std::unique_ptr<Bed>>& beds) {
    std::ofstream file(std::filesystem::u8path(path));
    if (!file.is_open()) throw File_open_exception(path, "writing");

    for (const auto& b_ptr : beds) {
        const Bed* b = b_ptr.get();
        file << "[BED]\n";
        file << "row=" << b->get_numb_row() << "\n";
        file << "crop_row=" << b->get_numb_crop_row() << "\n";
        file << "length=" << b->get_length() << "\n";
        file << "width=" << b->get_width() << "\n";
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
    std::ifstream file(std::filesystem::u8path(path));
    if (!file.is_open()) throw File_open_exception(path, "reading");

    Collection<std::unique_ptr<Bed>> result;
    std::string line;
    std::size_t line_num = 0;

    std::unique_ptr<Bed> current_bed;
    
    std::string p_id, p_type, p_visual_id;
    double p_optimal_light = 60.0, p_growth_speed = 1.0;
    double p_h = 1, p_w = 1, p_t = 20, p_hu = 50, p_ph = 6.5, p_co2 = 800, p_sp = 0, p_sd = 100;
    int p_bed_slot = -1;
    int p_st = 0;

    while (std::getline(file, line)) {
        line_num++;
        trim(line);
        if (line.empty() || line[0] == '#') continue;

        if (line == "[BED]") {
            current_bed = std::make_unique<Bed>();
        } else if (line == "[/BED]") {
            if (current_bed) {
                result.push_back(std::move(current_bed));
            }
        } else if (line == "[PLANT]") { 
            p_id = "id"; p_type = "type"; p_visual_id.clear(); p_optimal_light = 60.0; p_growth_speed = 1.0; p_h = 1; p_w = 1; p_t = 20; p_hu = 50; p_ph = 6.5; p_co2 = 800; p_bed_slot = -1; p_sp = 0; p_sd = 100; p_st = 0; 
        } else if (line == "[/PLANT]") {
            if (current_bed) {
                auto plant = std::make_unique<Plant>(p_id, p_type, p_h, p_w, p_t, p_hu);
                plant->set_occupied_area(0.25); // Единый размер растений для всех культур.
                plant->set_visual_id(p_visual_id);
                plant->set_optimal_light_intensity(p_optimal_light);
                plant->set_optimal_ph(p_ph);
                plant->set_optimal_co2(p_co2);
                plant->set_bed_slot_index(p_bed_slot);
                plant->set_culture_growth_speed(p_growth_speed);
                plant->set_stage(static_cast<Growth_stage>(p_st));
                // Совместимость со старыми файлами: ранее прогресс мог храниться
                // в процентах (например, 25), а Plant ожидает долю от 0 до 1.
                if (p_sp > 1.0 && p_sp <= 100.0) p_sp /= 100.0;
                plant->set_stage_progress(p_sp);
                if (p_sd <= 0) p_sd = 100.0;
                plant->set_stage_duration(p_sd);
                current_bed->add_plant(std::move(plant));
            }
        } else {
            auto pos = line.find('=');
            if (pos == std::string::npos) continue;
            auto key = line.substr(0, pos);
            auto val = line.substr(pos + 1);

            try {
                if (current_bed) {
                    if (key == "row") current_bed->set_numb_row(std::stoi(val));
                    else if (key == "crop_row") current_bed->set_numb_crop_row(std::stoi(val));
                    else if (key == "length") current_bed->set_length(std::stod(val));
                    else if (key == "width") current_bed->set_width(std::stod(val));
                    else if (key == "light_intensity") current_bed->set_light_intensity(std::stod(val));
                    else if (key == "lighting_on") current_bed->set_lighting_on(std::stoi(val) != 0);
                    else if (key == "agronomist") current_bed->set_agronomist_name(val);
                    else if (key == "ph") current_bed->set_soil_ph(std::stod(val));
                    else if (key == "moisture") current_bed->set_moisture(std::stod(val));
                    else if (key == "readiness") current_bed->set_readiness(std::stod(val));
                    else if (key == "id") p_id = val;
                    else if (key == "type") p_type = val;
                    else if (key == "visual_id") p_visual_id = val;
                    else if (key == "optimal_light") p_optimal_light = std::stod(val);
                    else if (key == "height") p_h = std::stod(val);
                    else if (key == "occupied_area") { (void)std::stod(val); }
                    else if (key == "water_req") p_w = std::stod(val);
                    else if (key == "opt_temp") p_t = std::stod(val);
                    else if (key == "opt_hum") p_hu = std::stod(val);
                    else if (key == "opt_ph") p_ph = std::stod(val);
                    else if (key == "opt_co2") p_co2 = std::stod(val);
                    else if (key == "bed_slot") p_bed_slot = std::stoi(val);
                    else if (key == "growth_speed") p_growth_speed = std::stod(val);
                    else if (key == "stage") p_st = std::stoi(val);
                    else if (key == "stage_prog") p_sp = std::stod(val);
                    else if (key == "stage_dur") p_sd = std::stod(val);
                }
            } catch (const std::exception& error) {
                throw File_format_exception(path, line_num,
                    "invalid value for key " + key + ": " + error.what());
            }
        }
    }
    return result;
}