#include "Class/Manager/Factory/Header/Human_factory.h"
#include "Class/Inheritor/Human/Header/Operator.h"
#include "Class/Inheritor/Human/Header/Agronomist.h"

std::unique_ptr<Human> Human_factory::create_operator(const std::string& first_name, const std::string& last_name,
        const std::string& middle_name, std::size_t birth_date, const std::string& gender,
        const std::string& shift, int access_level) const {
    return std::make_unique<Operator>(first_name, last_name, middle_name, birth_date, gender, shift, access_level);
}
std::unique_ptr<Human> Human_factory::create_agronomist(const std::string& first_name, const std::string& last_name,
        const std::string& middle_name, std::size_t birth_date, const std::string& gender,
        int start_year, int experience_years) const {
    return std::make_unique<Agronomist>(first_name, last_name, middle_name, birth_date, gender, start_year, experience_years);
}
