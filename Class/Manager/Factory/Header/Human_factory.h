#pragma once
#include <memory>
#include <string>
#include "Class/Base/Header/Human.h"

class Human_factory {
public:
    std::unique_ptr<Human> create_operator(const std::string& first_name, const std::string& last_name,
        const std::string& middle_name, std::size_t birth_date, const std::string& gender,
        const std::string& shift, int access_level) const;
    std::unique_ptr<Human> create_agronomist(const std::string& first_name, const std::string& last_name,
        const std::string& middle_name, std::size_t birth_date, const std::string& gender,
        int start_year, int experience_years) const;
};
