#include "Class/Base/Header/Greenhouse.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Solar_panel.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Humidity_sensor.h"
#include "Class/Inheritor/Equipment/Header/Permanent_Equipment.h"
#include <cmath>

Greenhouse::Greenhouse(std::string_view name, double length, double width, double height, double max_energy)
    {
    name_ = name; length_ = length; width_ = width; height_ = height; max_energy_ = max_energy; current_energy_ = max_energy;
    if (name.empty()) throw Invalid_argument_exception("name", "must not be empty");
    if (!std::isfinite(length) || length < 5.0 || length > 50.0 ||
        !std::isfinite(width) || width < 5.0 || width > 30.0 ||
        !std::isfinite(height) || height < 2.0 || height > 8.0)
        throw Invalid_argument_exception("dimensions", "Ограничения теплицы: длина 5–50 м, ширина 5–30 м, высота 2–8 м.");
    if (!std::isfinite(max_energy) || max_energy < 100.0 || max_energy > 1000000.0)
        throw Invalid_argument_exception("max_energy", "Энергетический лимит должен быть от 100 до 1 000 000 ед.");
}

double Greenhouse::get_total_area() const noexcept { return length_ * width_; }

double Greenhouse::get_used_area() const noexcept {
    double total = 0.0;
    for (const auto& bed : beds_) {
        total += bed->get_area();
    }
    return total;
}

double Greenhouse::get_free_area() const noexcept {
    const double free_area = get_total_area() - get_used_area();
    return free_area < 0.0 ? 0.0 : free_area;
}

void Greenhouse::add_bed(std::unique_ptr<Bed> bed) {
    if (const std::size_t maximum_beds = 40; beds_.size() >= maximum_beds)
        throw Invalid_argument_exception("bed_limit", "В одной теплице можно разместить не более 40 грядок.");
    if (!bed) throw Invalid_argument_exception("bed", "must not be null");
    if (bed->get_length() <= 0.0 || bed->get_width() <= 0.0 ||
        bed->get_length() > length_ || bed->get_width() > width_) {
        throw Invalid_argument_exception("bed_dimensions", "Размеры грядки должны помещаться в теплицу.");
    }
    if (!bed->has_position()) {
        bool placed = false;
        for (double y = 0.0; y + bed->get_width() <= width_ + 1e-9 && !placed; y += 0.5) {
            for (double x = 0.0; x + bed->get_length() <= length_ + 1e-9; x += 0.5) {
                bool overlap = false;
                for (const auto& existing : beds_) {
                    const bool separated = x + bed->get_length() <= existing->get_position_x() + 1e-9 ||
                        existing->get_position_x() + existing->get_length() <= x + 1e-9 ||
                        y + bed->get_width() <= existing->get_position_y() + 1e-9 ||
                        existing->get_position_y() + existing->get_width() <= y + 1e-9;
                    if (!separated) { overlap = true; break; }
                }
                if (!overlap) { bed->set_position(x, y); placed = true; break; }
            }
        }
        if (!placed) throw Greenhouse_full_exception(static_cast<std::size_t>(bed->get_area()), static_cast<std::size_t>(get_free_area()));
    }
    const double x = bed->get_position_x(), y = bed->get_position_y();
    if (x + bed->get_length() > length_ + 1e-9 || y + bed->get_width() > width_ + 1e-9)
        throw Invalid_argument_exception("bed_position", "Грядка выходит за границы теплицы.");
    for (const auto& existing : beds_) {
        const bool separated = x + bed->get_length() <= existing->get_position_x() + 1e-9 ||
            existing->get_position_x() + existing->get_length() <= x + 1e-9 ||
            y + bed->get_width() <= existing->get_position_y() + 1e-9 ||
            existing->get_position_y() + existing->get_width() <= y + 1e-9;
        if (!separated) throw Invalid_argument_exception("bed_position", "Выбранное место занято другой грядкой.");
    }
    beds_.push_back(std::move(bed));
}

void Greenhouse::add_equipment(std::unique_ptr<Equipment> equipment) {
    if (const std::size_t maximum_equipment = 30; equipment_.size() >= maximum_equipment)
        throw Invalid_argument_exception("equipment_limit", "В одной теплице можно установить не более 30 единиц оборудования.");
    if (!equipment) throw Invalid_argument_exception("equipment", "must not be null");
    equipment_.push_back(std::move(equipment));
}

std::unique_ptr<Bed> Greenhouse::remove_bed(std::size_t index) {
    if (index >= beds_.size()) throw Bed_not_found_exception(index);
    auto result = std::move(beds_[index]);
    beds_.remove_at(index);
    return result;
}

std::unique_ptr<Equipment> Greenhouse::remove_equipment(std::size_t index) {
    if (index >= equipment_.size()) throw Invalid_argument_exception("index", "equipment index out of range");
    auto result = std::move(equipment_[index]);
    equipment_.remove_at(index);
    return result;
}

void Greenhouse::clear_beds()     { beds_.clear(); }
void Greenhouse::clear_equipment() { equipment_.clear(); }

void Greenhouse::consume_energy(double amount) {
    if (amount < 0.0) throw Invalid_argument_exception("amount", "must be non-negative");
    if (amount > current_energy_) throw Insufficient_energy_exception(amount, current_energy_);
    current_energy_ -= amount;
}

void Greenhouse::restore_energy(double amount) {
    if (amount < 0.0) throw Invalid_argument_exception("amount", "must be non-negative");
    current_energy_ += amount;
    if (current_energy_ > max_energy_) current_energy_ = max_energy_;
}






std::size_t        Greenhouse::get_bed_count()      const noexcept { return beds_.size(); }
std::size_t        Greenhouse::get_equipment_count() const noexcept { return equipment_.size(); }

Bed* Greenhouse::get_bed(std::size_t index) {
    if (index >= beds_.size()) throw Bed_not_found_exception(index);
    return beds_[index].get();
}

const Bed* Greenhouse::get_bed(std::size_t index) const {
    if (index >= beds_.size()) throw Bed_not_found_exception(index);
    return beds_[index].get();
}

Equipment* Greenhouse::get_equipment(std::size_t index) {
    if (index >= equipment_.size()) throw Invalid_argument_exception("index", "equipment index out of range");
    return equipment_[index].get();
}

const Equipment* Greenhouse::get_equipment(std::size_t index) const {
    if (index >= equipment_.size()) throw Invalid_argument_exception("index", "equipment index out of range");
    return equipment_[index].get();
}

const Collection<std::unique_ptr<Bed>>& Greenhouse::get_beds() const noexcept { return beds_; }
const Collection<std::unique_ptr<Equipment>>& Greenhouse::get_equipment_collection() const noexcept { return equipment_; }







void Greenhouse::update(double dt, bool global_light_on) {
    (void)global_light_on;
    if (dt > 0.0) {
        for (const auto& equipment : equipment_) {
            if (!equipment || equipment->get_is_broken() || equipment->get_repair_in_progress()) continue;
            if (const auto* permanent = dynamic_cast<const Permanent_equipment*>(equipment.get());
                permanent && !permanent->get_is_on()) {
                // Пассивное старение: около 1% износа за 200 игровых часов.
                equipment->apply_wear(dt * 0.005);
            }
            const auto* panel = dynamic_cast<const Solar_panel*>(equipment.get());
            if (panel && panel->get_is_on() && !panel->get_is_broken() &&
                !panel->get_repair_in_progress()) {
                restore_energy(panel->get_generation_rate() * dt);
                equipment->apply_wear(dt * 0.002);
            }
        }
    }
    double average_moisture = 0.0;
    if (!beds_.empty()) {
        for (const auto& bed : beds_) average_moisture += bed->get_moisture();
        average_moisture /= static_cast<double>(beds_.size());
    }
    for (const auto& equipment : equipment_) {
        if (auto* sensor = dynamic_cast<Humidity_sensor*>(equipment.get())) {
            // Пассивное измерение: датчик только считывает влажность, не включает полив.
            sensor->set_environment_value(average_moisture);
            sensor->read();
        }
    }
    for (const auto& bed : beds_) bed->update(dt);
}