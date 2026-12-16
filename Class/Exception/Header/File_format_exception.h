#pragma once
#include "Class/Exception/Header/Greenhouse_exception.h"
#include <string>
#include <cstddef>
#include <sstream>
#include <utility>
#include <array>

class File_format_exception : public Greenhouse_exception {
private:
    std::string path_;
    std::size_t line_number_;
    std::string details_;
public:
    File_format_exception(const std::string& path,
                          std::size_t line_number,
                          const std::string& details)
        : Greenhouse_exception(make_message(path, line_number, details))
        , path_(path)
        , line_number_(line_number)
        , details_(details)
    {}

    const std::string& path()        const noexcept { return path_; }
    std::size_t        line_number() const noexcept { return line_number_; }
    const std::string& details()     const noexcept { return details_; }

private:
    static std::string make_message(const std::string& path,
                                    std::size_t line,
                                    const std::string& details) {
        std::ostringstream os;
        std::string localized_details = details;
        const std::array<std::pair<const char*, const char*>, 13> replacements = {{
            {"invalid value for key ", "недопустимое значение поля "},
            {"invalid value: ", "недопустимое значение: "},
            {"invalid numeric value: ", "недопустимое числовое значение: "},
            {"Invalid type data: ", "Некорректные данные типа культуры: "},
            {"Type data is out of range: ", "Данные типа культуры вне допустимого диапазона: "},
            {"numeric value is out of range: ", "числовое значение вне допустимого диапазона: "},
            {"value is out of range: ", "значение вне допустимого диапазона: "},
            {"invalid equipment data: ", "некорректные данные оборудования: "},
            {"equipment value is out of range: ", "значение параметра оборудования вне допустимого диапазона: "},
            {"Error creating human: ", "Не удалось создать сотрудника: "},
            {"Invalid human data: ", "Некорректные данные сотрудника: "},
            {"Human data is out of range: ", "Данные сотрудника вне допустимого диапазона: "},
            {"Error creating type: ", "Не удалось создать тип культуры: "}
        }};
        for (const auto& [source_prefix, translated_prefix] : replacements) {
            const std::string prefix = source_prefix;
            if (localized_details.rfind(prefix, 0) == 0) {
                localized_details.replace(0, prefix.size(), translated_prefix);
                break;
            }
        }
        os << "Ошибка формата файла «" << path
           << "», строка " << line << ": " << localized_details;
        return os.str();
    }
};