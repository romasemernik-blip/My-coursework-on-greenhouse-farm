#include "Class/Base/Header/Human.h"
#include "Class/Exception/Header/All_exception.h"
#include <chrono>
#include <ctime>

namespace {
std::size_t current_local_year() {
    const std::time_t now = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());
    std::tm local_time{};
#if defined(_WIN32)
    if (localtime_s(&local_time, &now) != 0) {
        return 2100;
    }
#else
    if (localtime_r(&now, &local_time) == nullptr) {
        return 2100;
    }
#endif
    return static_cast<std::size_t>(local_time.tm_year + 1900);
}
}

Human::Human(std::string_view first_name, std::string_view last_name, std::string_view middle_name, std::size_t birth_date, std::string_view gender)
    : first_name_(first_name), last_name_(last_name), middle_name_(middle_name), birth_date_(birth_date), gender_(gender) 
{
    if (first_name.empty()) throw Invalid_argument_exception("first_name", "must not be empty");
    if (last_name.empty()) throw Invalid_argument_exception("last_name", "must not be empty");
    if (const std::size_t current_year = current_local_year();
        birth_date < 1950 || birth_date > current_year - 18) {
        throw Invalid_birth_year_exception(birth_date);
    }
}

std::string Human::get_full_name() const {
    std::string result = last_name_ + " " + first_name_;
    if (!middle_name_.empty()) result += " " + middle_name_;
    return result;
}

const std::string& Human::get_first_name()  const noexcept { return first_name_; }
const std::string& Human::get_last_name()   const noexcept { return last_name_; }
const std::string& Human::get_middle_name() const noexcept { return middle_name_; }
std::size_t        Human::get_birth_date()  const noexcept { return birth_date_; }
const std::string& Human::get_gender()      const noexcept { return gender_; }

void Human::set_first_name(std::string_view value) {
    if (value.empty()) throw Invalid_argument_exception("first_name", "must not be empty");
    first_name_ = value;
}

void Human::set_last_name(std::string_view value) {
    if (value.empty()) throw Invalid_argument_exception("last_name", "must not be empty");
    last_name_ = value;
}

void Human::set_middle_name(std::string_view value) { middle_name_ = value; }
void Human::set_birth_date(std::size_t value) {
    if (const std::size_t current_year = current_local_year();
        value < 1950 || value > current_year - 18) {
        throw Invalid_birth_year_exception(value);
    }
    birth_date_ = value;
}
void Human::set_gender(std::string_view value) { gender_ = value; }