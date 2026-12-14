#include "Class/Inheritor/Human/Header/Agronomist.h"
#include "Class/Exception/Header/All_exception.h"
#include <chrono>
#include <ctime>
#include <algorithm>
#include <cmath>

namespace {
int current_year_value() {
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local{};
#if defined(_WIN32)
    if (localtime_s(&local, &now) != 0) return 2100;
#else
    if (localtime_r(&now, &local) == nullptr) return 2100;
#endif
    return local.tm_year + 1900;
}
void validate_agronomist_dates(std::size_t birth, int start, int experience) {
    if (const int current = current_year_value();
        start < static_cast<int>(birth) + 18 || start > current)
        throw Invalid_argument_exception("start_year", "Год начала работы должен быть не раньше 18-летия и не позже текущего года.");
    if (experience < 0 || experience > 100)
        throw Invalid_argument_exception("experience_years", "Стаж должен быть от 0 до 100 лет.");
}
}

Agronomist::Agronomist(std::string_view first_name, std::string_view last_name, std::string_view middle_name, std::size_t birth_date, std::string_view gender, int start_year, int experience_years)
    : Human(first_name, last_name, middle_name, birth_date, gender), start_year_(start_year), experience_years_(experience_years) 
{
    validate_agronomist_dates(birth_date, start_year, experience_years);
    worked_hours_ = static_cast<double>(experience_years_) * 365.0 * 24.0;
}

std::string Agronomist::get_role() const { return "Agronomist"; }

int Agronomist::get_start_year()       const noexcept { return start_year_; }
int Agronomist::get_experience_years() const noexcept { return experience_years_; }
double Agronomist::get_worked_hours() const noexcept { return worked_hours_; }
void Agronomist::accrue_work_hours(double hours) {
    if (!std::isfinite(hours) || hours <= 0.0) return;
    constexpr double maximum_worked_hours = 100.0 * 365.0 * 24.0;
    worked_hours_ = std::min(maximum_worked_hours, worked_hours_ + hours);
    experience_years_ = static_cast<int>(worked_hours_ / (365.0 * 24.0));
}
void Agronomist::restore_worked_hours(double hours) {
    if (constexpr double maximum_worked_hours = 100.0 * 365.0 * 24.0;
        !std::isfinite(hours) || hours < 0.0 || hours > maximum_worked_hours)
        throw Invalid_argument_exception("worked_hours", "Накопленное рабочее время должно находиться в диапазоне от 0 до 100 лет.");
    worked_hours_ = std::max(hours, static_cast<double>(experience_years_) * 365.0 * 24.0);
    experience_years_ = static_cast<int>(worked_hours_ / (365.0 * 24.0));
}
std::size_t Agronomist::get_bed_count() const noexcept { return assigned_beds_.size(); }

void Agronomist::set_start_year(int value) {
    validate_agronomist_dates(get_birth_date(), value, experience_years_);
    start_year_ = value;
}

void Agronomist::set_experience_years(int value) {
    validate_agronomist_dates(get_birth_date(), start_year_, value);
    if (experience_years_ != value) worked_hours_ = static_cast<double>(value) * 365.0 * 24.0;
    experience_years_ = value;
}

void Agronomist::set_employment_data(int start_year, int experience_years) {
    validate_agronomist_dates(get_birth_date(), start_year, experience_years);
    start_year_ = start_year;
    if (experience_years_ != experience_years) worked_hours_ = static_cast<double>(experience_years) * 365.0 * 24.0;
    experience_years_ = experience_years;
}

void Agronomist::set_birth_date(std::size_t value) {
    validate_agronomist_dates(value, start_year_, experience_years_);
    Human::set_birth_date(value);
}

void Agronomist::set_agronomist_data(std::size_t birth_year, int start_year, int experience_years) {
    validate_agronomist_dates(birth_year, start_year, experience_years);
    Human::set_birth_date(birth_year);
    start_year_ = start_year;
    if (experience_years_ != experience_years) worked_hours_ = static_cast<double>(experience_years) * 365.0 * 24.0;
    experience_years_ = experience_years;
}

void Agronomist::add_bed(std::unique_ptr<Bed> bed) {
    if (!bed) 
        throw Invalid_argument_exception("bed", "must not be null");
    assigned_beds_.push_back(std::move(bed));
}

void Agronomist::clear_beds() { 
    assigned_beds_.clear(); 
}