#include "Class/Manager/File_manager/Header/Path_utils.h"
#include "Class/Manager/File_manager/Header/Human_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Human/Header/Agronomist.h"
#include "Class/Inheritor/Human/Header/Operator.h"
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <string_view>

namespace {
struct Human_record {
    std::string role;
    std::string first_name;
    std::string last_name;
    std::string middle_name;
    std::string gender;
    std::string shift;
    std::size_t birth_year = 0;
    int first_value = 0;
    int second_value = 0;
    double worked_hours = -1.0;

    void reset() { *this = Human_record{}; }
};

void apply_human_field(Human_record& record,
                       std::string_view key,
                       std::string_view value) {
    if (key == "role") record.role = std::string(value);
    else if (key == "first") record.first_name = std::string(value);
    else if (key == "last") record.last_name = std::string(value);
    else if (key == "middle") record.middle_name = std::string(value);
    else if (key == "birth") record.birth_year = std::stoul(std::string(value));
    else if (key == "gender") record.gender = std::string(value);
    else if (key == "start_year" || key == "access") record.first_value = std::stoi(std::string(value));
    else if (key == "exp") record.second_value = std::stoi(std::string(value));
    else if (key == "worked_hours") record.worked_hours = std::stod(std::string(value));
    else if (key == "shift") record.shift = std::string(value);
}

std::unique_ptr<Human> create_human(const Human_record& record) {
    if (record.role == "Agronomist") {
        auto result = std::make_unique<Agronomist>(record.first_name, record.last_name,
            record.middle_name, record.birth_year, record.gender,
            record.first_value, record.second_value);
        if (record.worked_hours >= 0.0) result->restore_worked_hours(record.worked_hours);
        return result;
    }
    if (record.role == "Operator") {
        return std::make_unique<Operator>(record.first_name, record.last_name,
            record.middle_name, record.birth_year, record.gender,
            record.shift, record.first_value);
    }
    return nullptr;
}
void process_human_line(const std::string& line, const std::string& path,
                        std::size_t line_number,
                        Collection<std::unique_ptr<Human>>& result,
                        Human_record& record) {
    if (line == "[HUMAN]") {
        record.reset();
        return;
    }
    if (line == "[/HUMAN]") {
        try {
            auto human = create_human(record);
            if (human) result.push_back(std::move(human));
        } catch (const Greenhouse_exception& error) {
            throw File_format_exception(path, line_number,
                std::string("Error creating human: ") + error.what());
        } catch (const std::invalid_argument& error) {
            throw File_format_exception(path, line_number,
                std::string("Invalid human data: ") + error.what());
        } catch (const std::out_of_range& error) {
            throw File_format_exception(path, line_number,
                std::string("Human data is out of range: ") + error.what());
        }
        return;
    }
    const auto separator = line.find('=');
    if (separator == std::string::npos) return;
    const auto key = line.substr(0, separator);
    const auto value = line.substr(separator + 1);
    try {
        apply_human_field(record, key, value);
    } catch (const std::invalid_argument& error) {
        throw File_format_exception(path, line_number,
            std::string("invalid value: ") + error.what());
    } catch (const std::out_of_range& error) {
        throw File_format_exception(path, line_number,
            std::string("value is out of range: ") + error.what());
    }
}

}

void Human_loader::save(const std::string& path, const Collection<std::unique_ptr<Human>>& humans) {
    std::ofstream file(path_from_utf8(path));
    if (!file.is_open()) throw File_open_exception(path, "writing");

    for (const auto& h_ptr : humans) {
        const Human* h = h_ptr.get();
        file << "[HUMAN]\n";
        file << "role=" << h->get_role() << "\n";
        file << "first=" << h->get_first_name() << "\n";
        file << "last=" << h->get_last_name() << "\n";
        file << "middle=" << h->get_middle_name() << "\n";
        file << "birth=" << h->get_birth_date() << "\n";
        file << "gender=" << h->get_gender() << "\n";

        if (h->get_role() == "Agronomist") {
            auto agr = dynamic_cast<const Agronomist*>(h);
            file << "start_year=" << agr->get_start_year() << "\n";
            file << "exp=" << agr->get_experience_years() << "\n";
            file << "worked_hours=" << agr->get_worked_hours() << "\n";
        } else if (h->get_role() == "Operator") {
            auto op = dynamic_cast<const Operator*>(h);
            file << "shift=" << op->get_shift() << "\n";
            file << "access=" << op->get_access_level() << "\n";
        }
        file << "[/HUMAN]\n\n";
    }
}


void Human_loader::save(const std::string& path, const std::vector<std::unique_ptr<Human>>& humans) {
    std::ofstream file(path_from_utf8(path));
    if (!file.is_open()) throw File_open_exception(path, "writing");

    for (const auto& h_ptr : humans) {
        const Human* h = h_ptr.get();
        if (!h) continue;
        file << "[HUMAN]\n";
        file << "role=" << h->get_role() << "\n";
        file << "first=" << h->get_first_name() << "\n";
        file << "last=" << h->get_last_name() << "\n";
        file << "middle=" << h->get_middle_name() << "\n";
        file << "birth=" << h->get_birth_date() << "\n";
        file << "gender=" << h->get_gender() << "\n";
        if (h->get_role() == "Agronomist") {
            auto agr = dynamic_cast<const Agronomist*>(h);
            if (agr) {
                file << "start_year=" << agr->get_start_year() << "\n";
                file << "exp=" << agr->get_experience_years() << "\n";
            file << "worked_hours=" << agr->get_worked_hours() << "\n";
            }
        } else if (h->get_role() == "Operator") {
            auto op = dynamic_cast<const Operator*>(h);
            if (op) {
                file << "shift=" << op->get_shift() << "\n";
                file << "access=" << op->get_access_level() << "\n";
            }
        }
        file << "[/HUMAN]\n\n";
    }
}

Collection<std::unique_ptr<Human>> Human_loader::load(const std::string& path) {
    std::ifstream file(path_from_utf8(path));
    if (!file.is_open()) {
        throw File_open_exception(path, "reading");
    }

    Collection<std::unique_ptr<Human>> result;
    Human_record record;
    std::string line;
    std::size_t line_number = 0;

    while (std::getline(file, line)) {
        ++line_number;
        if (line.empty() || line.front() == '#') continue;
        process_human_line(line, path, line_number, result, record);
    }
    return result;
}
