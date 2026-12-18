#include "Class/Manager/File_manager/Header/Path_utils.h"
#include "Class/Manager/File_manager/Header/Bed_loader.h"
#include "Class/Manager/File_manager/Header/Text_parse_utils.h"
#include "Class/Exception/Header/All_exception.h"
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <string_view>

namespace {
struct Plant_record {
    std::string id;
    std::string type;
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
    double stage_duration = 24.0;
    double mature_age_hours = 0.0;
    double severe_deviation_hours = 0.0;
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
        // Длительность стадии — правило симуляции. Старые сохранения могли
        // содержать устаревшие 100/36/30 часов, поэтому нормализуем их.
        double normalized_duration = 24.0;
        if (stage == static_cast<int>(Growth_stage::Fruiting)) normalized_duration = 48.0;
        plant->set_stage_duration(normalized_duration);
        plant->set_mature_age_hours(mature_age_hours);
        plant->set_severe_deviation_hours(severe_deviation_hours);
        return plant;
    }
};

void apply_bed_field(Bed& bed, std::string_view key, std::string_view value) {
    if (key == "row") bed.set_numb_row(file_text::parse_integer(value));
    else if (key == "crop_row") bed.set_numb_crop_row(file_text::parse_integer(value));
    else if (key == "length") bed.set_length(file_text::parse_finite_double(value));
    else if (key == "width") bed.set_width(file_text::parse_finite_double(value));
    else if (key == "pos_x") bed.set_position(file_text::parse_finite_double(value), bed.has_position() ? bed.get_position_y() : 0.0);
    else if (key == "pos_y") bed.set_position(bed.has_position() ? bed.get_position_x() : 0.0, file_text::parse_finite_double(value));
    else if (key == "light_intensity") bed.set_light_intensity(file_text::parse_finite_double(value));
    else if (key == "lighting_on") bed.set_lighting_on(file_text::parse_integer(value) != 0);
    else if (key == "agronomist") bed.set_agronomist_name(value);
    else if (key == "product_warehouse") bed.set_product_warehouse_name(value);
    else if (key == "ph") bed.set_soil_ph(file_text::parse_finite_double(value));
    else if (key == "moisture") bed.set_moisture(file_text::parse_finite_double(value));
    else if (key == "readiness") bed.set_readiness(file_text::parse_finite_double(value));
    else if (key == "temperature") bed.set_temperature(file_text::parse_finite_double(value));
    else if (key == "target_temperature") bed.set_target_temperature(file_text::parse_finite_double(value));
    else if (key == "target_co2") bed.set_target_co2(file_text::parse_finite_double(value));
}

void apply_plant_field(Plant_record& plant, std::string_view key, std::string_view value) {
    if (key == "id") plant.id = std::string(value);
    else if (key == "type") plant.type = std::string(value);
    else if (key == "visual_id") plant.visual_id = std::string(value);
    else if (key == "optimal_light") plant.optimal_light = file_text::parse_finite_double(value);
    else if (key == "height") plant.height = file_text::parse_finite_double(value);
    else if (key == "occupied_area") static_cast<void>(file_text::parse_finite_double(value));
    else if (key == "water_req") plant.water_requirement = file_text::parse_finite_double(value);
    else if (key == "opt_temp") plant.temperature = file_text::parse_finite_double(value);
    else if (key == "opt_hum") plant.humidity = file_text::parse_finite_double(value);
    else if (key == "opt_ph") plant.ph = file_text::parse_finite_double(value);
    else if (key == "opt_co2") plant.co2 = file_text::parse_finite_double(value);
    else if (key == "bed_slot") plant.bed_slot = file_text::parse_integer(value);
    else if (key == "growth_speed") plant.growth_speed = file_text::parse_finite_double(value);
    else if (key == "stage") plant.stage = file_text::parse_integer(value);
    else if (key == "stage_prog") plant.stage_progress = file_text::parse_finite_double(value);
    else if (key == "stage_dur") plant.stage_duration = file_text::parse_finite_double(value);
    else if (key == "mature_age") plant.mature_age_hours = file_text::parse_finite_double(value);
    else if (key == "severe_deviation_hours") plant.severe_deviation_hours = file_text::parse_finite_double(value);
}
void begin_bed_record(const std::string& path, std::size_t line_number,
                      std::unique_ptr<Bed>& current_bed, bool& reading_plant) {
    if (current_bed) {
        throw File_format_exception(path, line_number, "Вложенная запись грядки.");
    }
    current_bed = std::make_unique<Bed>();
    reading_plant = false;
}

void finish_bed_record(const std::string& path, std::size_t line_number,
                       Collection<std::unique_ptr<Bed>>& result,
                       std::unique_ptr<Bed>& current_bed, bool reading_plant) {
    if (!current_bed || reading_plant) {
        throw File_format_exception(path, line_number,
            "Закрывающая секция грядки без корректной открывающей секции.");
    }
    if (current_bed->get_length() < 0.5 || current_bed->get_width() < 0.5 ||
        current_bed->get_area() > 64.0) {
        throw File_format_exception(path, line_number,
            "Площадь грядки должна быть не более 64 м², а длина и ширина — не менее 0.5 м.");
    }
    result.push_back(std::move(current_bed));
}

void begin_plant_record(const std::string& path, std::size_t line_number,
                        const Bed* current_bed,
                        Plant_record& plant_record, bool& reading_plant) {
    if (!current_bed || reading_plant) {
        throw File_format_exception(path, line_number, "Некорректное начало записи растения.");
    }
    plant_record.reset();
    reading_plant = true;
}

void finish_plant_record(const std::string& path, std::size_t line_number,
                         Bed* current_bed,
                         const Plant_record& plant_record, bool& reading_plant) {
    if (!current_bed || !reading_plant) {
        throw File_format_exception(path, line_number,
            "Закрывающая секция растения без открывающей.");
    }
    if (plant_record.id.empty() || plant_record.type.empty()) {
        throw File_format_exception(path, line_number,
            "У растения отсутствует идентификатор или тип.");
    }
    current_bed->add_plant(plant_record.create());
    reading_plant = false;
}

bool process_bed_marker(std::string_view line, const std::string& path,
                        std::size_t line_number,
                        Collection<std::unique_ptr<Bed>>& result,
                        std::unique_ptr<Bed>& current_bed,
                        Plant_record& plant_record, bool& reading_plant) {
    if (line == "[BED]") {
        begin_bed_record(path, line_number, current_bed, reading_plant);
        return true;
    }
    if (line == "[/BED]") {
        finish_bed_record(path, line_number, result, current_bed, reading_plant);
        return true;
    }
    if (line == "[PLANT]") {
        begin_plant_record(path, line_number, current_bed.get(), plant_record, reading_plant);
        return true;
    }
    if (line == "[/PLANT]") {
        finish_plant_record(path, line_number, current_bed.get(), plant_record, reading_plant);
        return true;
    }
    return false;
}

void process_bed_line(std::string_view line, const std::string& path,
                      std::size_t line_number,
                      Collection<std::unique_ptr<Bed>>& result,
                      std::unique_ptr<Bed>& current_bed,
                      Plant_record& plant_record, bool& reading_plant) {
    if (process_bed_marker(line, path, line_number, result, current_bed,
                          plant_record, reading_plant)) {
        return;
    }
    if (!current_bed) {
        throw File_format_exception(path, line_number, "Данные вне секции грядки.");
    }

    const auto separator = line.find('=');
    if (separator == std::string::npos) {
        throw File_format_exception(path, line_number,
            "Некорректная строка: отсутствует знак '='.");
    }
    const auto key = line.substr(0, separator);
    const auto value = line.substr(separator + 1);
    try {
        if (reading_plant) {
            apply_plant_field(plant_record, key, value);
        } else {
            apply_bed_field(*current_bed, key, value);
        }
    } catch (const Greenhouse_exception& error) {
        throw File_format_exception(path, line_number,
            "invalid value for key " + std::string(key) + ": " + error.what());
    } catch (const std::invalid_argument& error) {
        throw File_format_exception(path, line_number,
            "invalid value for key " + std::string(key) + ": " + error.what());
    } catch (const std::out_of_range& error) {
        throw File_format_exception(path, line_number,
            "out-of-range value for key " + std::string(key) + ": " + error.what());
    }
}

}

void Bed_loader::save(const std::string& path, const Collection<std::unique_ptr<Bed>>& beds) {
    std::ofstream file(path_from_utf8(path));
    if (!file.is_open()) throw File_open_exception(path, "writing");

    for (const auto& b_ptr : beds) {
        const Bed* b = b_ptr.get();
        if (!b) throw Invalid_argument_exception("bed", "Обнаружена пустая запись грядки.");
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
        file << "product_warehouse=" << b->get_product_warehouse_name() << "\n";
        file << "ph=" << b->get_soil_ph() << "\n";
        file << "moisture=" << b->get_moisture() << "\n";
        file << "readiness=" << b->get_readiness() << "\n";
        file << "temperature=" << b->get_temperature() << "\n";
        file << "target_temperature=" << b->get_target_temperature() << "\n";
        file << "target_co2=" << b->get_target_co2() << "\n";

        for (std::size_t j = 0; j < b->get_plant_count(); ++j) {
            const Plant* p = b->get_plant(j);
            if (!p) throw Invalid_argument_exception("plant", "Обнаружена пустая запись растения.");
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
            file << "  mature_age=" << p->get_mature_age_hours() << "\n";
            file << "  severe_deviation_hours=" << p->get_severe_deviation_hours() << "\n";
            file << "  [/PLANT]\n";
        }
        file << "[/BED]\n\n";
    }
    file.flush();
    if (!file) throw File_open_exception(path, "flushing");
    file.close();
    if (file.fail()) throw File_open_exception(path, "closing");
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
        file_text::trim(line);
        if (line.empty() || line.front() == '#') continue;
        process_bed_line(line, path, line_number, result, current_bed,
                         plant_record, reading_plant);
    }
    if (file.bad()) throw File_open_exception(path, "reading");
    if (reading_plant) throw File_format_exception(path, line_number, "Файл заканчивается незакрытой записью растения.");
    if (current_bed) throw File_format_exception(path, line_number, "Файл заканчивается незакрытой записью грядки.");
    return result;
}
