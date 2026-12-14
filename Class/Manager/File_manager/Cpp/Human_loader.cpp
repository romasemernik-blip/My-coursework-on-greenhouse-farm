#include "Class/Manager/File_manager/Header/Path_utils.h"
#include "Class/Manager/File_manager/Header/Human_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Human/Header/Agronomist.h"
#include "Class/Inheritor/Human/Header/Operator.h"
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
int parse_integer(std::string_view value) {
    std::size_t consumed = 0;
    const int parsed = std::stoi(std::string(value), &consumed);
    if (consumed != value.size()) throw std::invalid_argument("Некорректное целое число.");
    return parsed;
}
unsigned long parse_unsigned(std::string_view value) {
    if (value.empty() || value.front() == '-') throw std::invalid_argument("Некорректный год.");
    std::size_t consumed = 0;
    const auto parsed = std::stoul(std::string(value), &consumed);
    if (consumed != value.size()) throw std::invalid_argument("Некорректный год.");
    return parsed;
}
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
    else if (key == "birth") record.birth_year = parse_unsigned(value);
    else if (key == "gender") record.gender = std::string(value);
    else if (key == "start_year" || key == "access") record.first_value = parse_integer(value);
    else if (key == "exp") record.second_value = parse_integer(value);
    else if (key == "worked_hours") record.worked_hours = parse_finite_double(value);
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
    throw Invalid_argument_exception("role", "Неизвестная роль сотрудника: " + record.role);
}
void append_human_record(const std::string& path, std::size_t line_number,
                         Collection<std::unique_ptr<Human>>& result,
                         const Human_record& record) {
    if (record.role.empty() || record.first_name.empty() ||
        record.last_name.empty() || record.birth_year == 0) {
        throw File_format_exception(path, line_number,
            "В записи сотрудника отсутствуют обязательные поля.");
    }
    if (record.role == "Agronomist" && record.first_value == 0) {
        throw File_format_exception(path, line_number,
            "Не указан год начала работы агронома.");
    }
    if (record.role == "Operator" && record.shift.empty()) {
        throw File_format_exception(path, line_number, "Не указана смена оператора.");
    }
    try {
        result.push_back(create_human(record));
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
}

void process_human_line(std::string_view line, const std::string& path,
                        std::size_t line_number,
                        Collection<std::unique_ptr<Human>>& result,
                        Human_record& record, bool& inside_human) {
    if (line == "[HUMAN]") {
        if (inside_human) throw File_format_exception(path, line_number, "Вложенная запись сотрудника.");
        inside_human = true;
        record.reset();
        return;
    }
    if (line == "[/HUMAN]") {
        if (!inside_human) {
            throw File_format_exception(path, line_number, "Закрывающая секция без открывающей.");
        }
        inside_human = false;
        append_human_record(path, line_number, result, record);
        return;
    }
    if (!inside_human) throw File_format_exception(path, line_number, "Данные вне секции сотрудника.");
    const auto separator = line.find('=');
    if (separator == std::string::npos) throw File_format_exception(path, line_number, "Некорректная строка: отсутствует знак '='.");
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
        if (!h) throw Invalid_argument_exception("human", "Обнаружена пустая запись сотрудника.");
        file << "[HUMAN]\n";
        file << "role=" << h->get_role() << "\n";
        file << "first=" << h->get_first_name() << "\n";
        file << "last=" << h->get_last_name() << "\n";
        file << "middle=" << h->get_middle_name() << "\n";
        file << "birth=" << h->get_birth_date() << "\n";
        file << "gender=" << h->get_gender() << "\n";

        if (h->get_role() == "Agronomist") {
            auto agr = dynamic_cast<const Agronomist*>(h);
            if (!agr) throw Invalid_argument_exception("human", "Несоответствие типа записи агронома.");
            file << "start_year=" << agr->get_start_year() << "\n";
            file << "exp=" << agr->get_experience_years() << "\n";
            file << "worked_hours=" << agr->get_worked_hours() << "\n";
        } else if (h->get_role() == "Operator") {
            auto op = dynamic_cast<const Operator*>(h);
            if (!op) throw Invalid_argument_exception("human", "Несоответствие типа записи оператора.");
            file << "shift=" << op->get_shift() << "\n";
            file << "access=" << op->get_access_level() << "\n";
        }
        file << "[/HUMAN]\n\n";
    }
    file.flush();
    if (!file) throw File_open_exception(path, "flushing");
    file.close();
    if (file.fail()) throw File_open_exception(path, "closing");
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
    file.flush();
    if (!file) throw File_open_exception(path, "flushing");
    file.close();
    if (file.fail()) throw File_open_exception(path, "closing");
}

Collection<std::unique_ptr<Human>> Human_loader::load(const std::string& path) {
    std::ifstream file(path_from_utf8(path));
    if (!file.is_open()) {
        throw File_open_exception(path, "reading");
    }

    Collection<std::unique_ptr<Human>> result;
    Human_record record;
    bool inside_human = false;
    std::string line;
    std::size_t line_number = 0;

    while (std::getline(file, line)) {
        ++line_number;
        if (line.empty() || line.front() == '#') continue;
        process_human_line(line, path, line_number, result, record, inside_human);
    }
    if (file.bad()) throw File_open_exception(path, "reading");
    if (inside_human) throw File_format_exception(path, line_number, "Файл заканчивается незакрытой записью сотрудника.");
    return result;
}
