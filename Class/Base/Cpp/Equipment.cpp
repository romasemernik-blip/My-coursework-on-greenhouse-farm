#include "Class/Base/Header/Equipment.h"
#include "Class/Exception/Header/All_exception.h"
#include <algorithm>
#include <cmath>

Equipment::Equipment(const std::string_view name, double energy_requirement)
    : name_(name)
    , energy_requirement_(energy_requirement)
{
    if (name.empty())
        throw Invalid_argument_exception("name", "must not be empty");
    if (energy_requirement < 0.0)
        throw Invalid_argument_exception("energy_requirement", "must be non-negative");
}

void Equipment::apply_wear(double amount) {
    if (amount < 0.0)
        throw Invalid_argument_exception("amount", "must be non-negative");
    wear_level_ += amount;
    if (wear_level_ >= 100.0) {
        wear_level_ = 100.0;
        is_broken_ = true;
        is_on_ = false;
    }
}

void Equipment::repair() const {
    if (is_broken_) throw Invalid_argument_exception("repair", "Ремонт должен запускаться через start_repair с назначенным агрономом");
}

void Equipment::start_repair(std::string_view agronomist_name, double duration_hours) {
    if (agronomist_name.empty()) throw Invalid_argument_exception("agronomist_name", "must not be empty");
    if (duration_hours <= 0.0) throw Invalid_argument_exception("duration_hours", "must be positive");
    if (!is_broken_ && wear_level_ < 10.0)
        throw Invalid_argument_exception("equipment", "Ремонт доступен при износе от 10% или при поломке оборудования.");
    if (repair_in_progress_) throw Invalid_argument_exception("equipment", "repair already in progress");
    repair_agronomist_ = std::string(agronomist_name);
    repair_agronomists_.clear();
    repair_agronomists_.push_back(repair_agronomist_);
    repair_hours_left_ = duration_hours;
    repair_in_progress_ = true;
    is_on_ = false;
}

void Equipment::advance_repair(double elapsed_hours) {
    if (!repair_in_progress_ || elapsed_hours <= 0.0) return;
    repair_hours_left_ = std::max(0.0, repair_hours_left_ - elapsed_hours);
    if (repair_hours_left_ <= 0.0) {
        repair_in_progress_ = false;
        repair_agronomist_.clear();
        repair_agronomists_.clear();
        is_broken_ = false;
        wear_level_ = 0.0;
    }
}

bool Equipment::get_repair_in_progress() const noexcept { return repair_in_progress_; }
const std::string& Equipment::get_repair_agronomist() const noexcept { return repair_agronomist_; }
const std::vector<std::string>& Equipment::get_repair_agronomists() const noexcept { return repair_agronomists_; }
void Equipment::add_repair_agronomist(std::string_view name) {
    if (name.empty()) throw Invalid_argument_exception("agronomist_name", "must not be empty");
    if (!repair_in_progress_) throw Invalid_argument_exception("equipment", "repair is not in progress");
    const std::string value(name);
    if (std::find(repair_agronomists_.begin(), repair_agronomists_.end(), value) == repair_agronomists_.end())
        repair_agronomists_.push_back(value);
}
double Equipment::get_repair_hours_left() const noexcept { return repair_hours_left_; }
double Equipment::get_required_spare_parts() const noexcept { return required_spare_parts_; }


const std::string& Equipment::get_name()               const noexcept { return name_; }
bool               Equipment::get_is_broken()          const noexcept { return is_broken_; }
bool               Equipment::get_is_on()              const noexcept { return is_on_; }
double             Equipment::get_energy_requirement() const noexcept { return energy_requirement_; }
double             Equipment::get_wear_level()         const noexcept { return wear_level_; }

void Equipment::set_name(const std::string_view value) {
    if (value.empty())
        throw Invalid_argument_exception("name", "must not be empty");
    name_ = value;
}

void Equipment::set_is_broken(bool value) {
    is_broken_ = value;
}

void Equipment::set_is_on(bool value) {
    if (value && repair_in_progress_) throw Invalid_argument_exception("equipment", "Нельзя включить оборудование во время ремонта");
    if (value && is_broken_) throw Invalid_argument_exception("equipment", "Нельзя включить неисправное оборудование");
    is_on_ = value;
}

void Equipment::set_energy_requirement(double value) {
    if (value < 0.0)
        throw Invalid_argument_exception("energy_requirement", "must be non-negative");
    energy_requirement_ = value;
}

void Equipment::set_required_spare_parts(double value) {
    if (!std::isfinite(value) || value < 0.0)
        throw Invalid_argument_exception("required_spare_parts", "must be finite and non-negative");
    required_spare_parts_ = value;
}

void Equipment::set_wear_level(double value) {
    if (value < 0.0 || value > 100.0)
        throw Invalid_argument_exception("wear_level", "must be in [0, 100]");
    wear_level_ = value;
}