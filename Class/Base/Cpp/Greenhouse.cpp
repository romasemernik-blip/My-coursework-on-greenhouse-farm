#include "Class/Base/Header/Greenhouse.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Solar_panel.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Humidity_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Air_conditioner.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_regulator.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_generator.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"  
#include "Class/Inheritor/Equipment/Header/Permanent_Equipment.h"
#include <cmath>
#include <algorithm>
#include <cstddef>

namespace {
constexpr double bed_placement_step = 0.5;
constexpr double geometry_epsilon = 1e-9;

bool beds_overlap(double x, double y, double length, double width, const Bed& existing) {
    const bool separated = x + length <= existing.get_position_x() + geometry_epsilon ||
        existing.get_position_x() + existing.get_length() <= x + geometry_epsilon ||
        y + width <= existing.get_position_y() + geometry_epsilon ||
        existing.get_position_y() + existing.get_width() <= y + geometry_epsilon;
    return !separated;
}

bool is_bed_position_free(const Collection<std::unique_ptr<Bed>>& beds,
                          double x, double y, double bed_length, double bed_width) {
    return std::none_of(beds.begin(), beds.end(),
        [x, y, bed_length, bed_width](const std::unique_ptr<Bed>& existing) {
            return existing && beds_overlap(x, y, bed_length, bed_width, *existing);
        });
}

bool find_free_bed_position(const Collection<std::unique_ptr<Bed>>& beds,
                            double greenhouse_length, double greenhouse_width,
                            double bed_length, double bed_width,
                            double& result_x, double& result_y) {
    const auto x_steps = static_cast<std::size_t>(std::floor(greenhouse_length / bed_placement_step));
    const auto y_steps = static_cast<std::size_t>(std::floor(greenhouse_width / bed_placement_step));
    for (std::size_t y_step = 0; y_step <= y_steps; ++y_step) {
        const double y = static_cast<double>(y_step) * bed_placement_step;
        if (y + bed_width > greenhouse_width + geometry_epsilon) break;
        for (std::size_t x_step = 0; x_step <= x_steps; ++x_step) {
            const double x = static_cast<double>(x_step) * bed_placement_step;
            if (x + bed_length > greenhouse_length + geometry_epsilon) break;
            if (is_bed_position_free(beds, x, y, bed_length, bed_width)) {
                result_x = x;
                result_y = y;
                return true;
            }
        }
    }
    return false;
}
bool is_operational_equipment(const Equipment* equipment) {
    return equipment != nullptr && equipment->get_is_on() && !equipment->get_is_broken() &&
           !equipment->get_repair_in_progress();
}

bool has_active_co2_regulator(const Collection<std::unique_ptr<Equipment>>& equipment_items) {
    return std::any_of(equipment_items.begin(), equipment_items.end(),
        [](const std::unique_ptr<Equipment>& candidate) {
            const auto* regulator = candidate
                ? dynamic_cast<const CO2_regulator*>(candidate.get()) : nullptr;
            return regulator && regulator->get_is_on() && !regulator->get_is_broken() &&
                   !regulator->get_repair_in_progress();
        });
}

void update_permanent_equipment(Greenhouse& greenhouse,
        const Collection<std::unique_ptr<Equipment>>& equipment_items, double elapsed_hours) {
    if (elapsed_hours <= 0.0) return;
    for (const auto& equipment : equipment_items) {
        if (!equipment || equipment->get_is_broken() || equipment->get_repair_in_progress()) continue;
        const auto* permanent = dynamic_cast<const Permanent_equipment*>(equipment.get());
        if (!permanent) continue;
        if (!permanent->get_is_on()) {
            equipment->apply_wear(elapsed_hours * 0.005);
            continue;
        }
        if (const auto* panel = dynamic_cast<const Solar_panel*>(equipment.get())) {
            greenhouse.restore_energy(panel->get_generation_rate() * elapsed_hours);
        } else {
            const double energy_cost = equipment->get_energy_requirement() * elapsed_hours;
            if (energy_cost > greenhouse.get_current_energy() + 1e-9) {
                equipment->turn_off();
                continue;
            }
            greenhouse.consume_energy(energy_cost);
        }
        equipment->apply_wear(elapsed_hours * 0.002);
    }
}

double average_bed_moisture(const Collection<std::unique_ptr<Bed>>& beds) {
    if (beds.empty()) return 0.0;
    double total = 0.0;
    for (const auto& bed : beds) {
        if (bed) total += bed->get_moisture();
    }
    return total / static_cast<double>(beds.size());
}

void update_humidity_sensors(const Collection<std::unique_ptr<Equipment>>& equipment_items,
                             double moisture) {
    for (const auto& equipment : equipment_items) {
        auto* sensor = equipment ? dynamic_cast<Humidity_sensor*>(equipment.get()) : nullptr;
        if (!sensor) continue;
        sensor->set_environment_value(moisture);
        sensor->read();
    }
}

void update_bed_with_equipment(Bed& bed, const Equipment& equipment, double elapsed_hours,
                               bool regulator_active) {
    if (dynamic_cast<const Air_conditioner*>(&equipment)) {
        const double difference = bed.get_target_temperature() - bed.get_temperature();
        const double step = std::clamp(difference, -0.5 * elapsed_hours, 0.5 * elapsed_hours);
        bed.set_temperature(bed.get_temperature() + step);
        return;
    }
    if (dynamic_cast<const CO2_regulator*>(&equipment)) {
        if (const double excess = bed.get_co2_level() - bed.get_target_co2(); excess > 0.0) {
            bed.set_co2_level(std::max(bed.get_target_co2(),
                                       bed.get_co2_level() - 80.0 * elapsed_hours));
        }
        return;
    }
    if (const auto* generator = dynamic_cast<const CO2_generator*>(&equipment)) {
        if (!regulator_active) return;
        if (const double ceiling = bed.get_target_co2(); bed.get_co2_level() < ceiling) {
            const double increase = std::min(generator->get_generation_rate() * elapsed_hours,
                                             ceiling - bed.get_co2_level());
            bed.set_co2_level(bed.get_co2_level() + increase);
        }
        return;
    }
    if (dynamic_cast<const Ventilation_equipment*>(&equipment)) {
        // Вентиляция обеспечивает воздухообмен: постепенно приближает CO₂
        // к наружному уровню, снижает избыточную влажность и выравнивает температуру.
        constexpr double outdoor_co2_ppm = 420.0;
        constexpr double co2_exchange_rate = 18.0;
        constexpr double temperature_exchange_rate = 0.08;
        const double co2_delta = outdoor_co2_ppm - bed.get_co2_level();
        bed.set_co2_level(std::max(0.0, bed.get_co2_level() +
            std::clamp(co2_delta, -co2_exchange_rate * elapsed_hours,
                       co2_exchange_rate * elapsed_hours)));
        // Вентиляция не изменяет влажность почвы: её регулирует полив.
        const double temperature = bed.get_temperature();
        const double outdoor_temperature = 18.0;
        const double temperature_delta = outdoor_temperature - temperature;
        bed.set_temperature(temperature + std::clamp(temperature_delta,
            -temperature_exchange_rate * elapsed_hours,
            temperature_exchange_rate * elapsed_hours));
    }
}

}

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
    if (constexpr std::size_t maximum_beds = 40; beds_.size() >= maximum_beds)
        throw Invalid_argument_exception("bed_limit", "В одной теплице можно разместить не более 40 грядок.");
    if (!bed) throw Invalid_argument_exception("bed", "must not be null");

    const double bed_length = bed->get_length();
    const double bed_width = bed->get_width();
    if (const double bed_area = bed_length * bed_width;
        !std::isfinite(bed_area) || bed_area > 64.0) {
        throw Invalid_argument_exception("bed_area",
            "Общая площадь грядки должна быть не более 64 м².");
    }
    if (bed_length <= 0.0 || bed_width <= 0.0 ||
        bed_length > length_ || bed_width > width_) {
        throw Invalid_argument_exception("bed_dimensions", "Размеры грядки должны помещаться в теплицу.");
    }

    if (!bed->has_position()) {
        double free_x = 0.0;
        double free_y = 0.0;
        if (!find_free_bed_position(beds_, length_, width_, bed_length, bed_width, free_x, free_y)) {
            throw Greenhouse_full_exception(static_cast<std::size_t>(bed->get_area()),
                                            static_cast<std::size_t>(get_free_area()));
        }
        bed->set_position(free_x, free_y);
    }

    const double x = bed->get_position_x();
    const double y = bed->get_position_y();
    if (x < 0.0 || y < 0.0 || x + bed_length > length_ + geometry_epsilon ||
        y + bed_width > width_ + geometry_epsilon) {
        throw Invalid_argument_exception("bed_position", "Грядка выходит за границы теплицы.");
    }
    for (const auto& existing : beds_) {
        if (existing && beds_overlap(x, y, bed_length, bed_width, *existing)) {
            throw Invalid_argument_exception("bed_position", "Выбранное место занято другой грядкой.");
        }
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
    update_permanent_equipment(*this, equipment_, dt);
    update_humidity_sensors(equipment_, average_bed_moisture(beds_));

    const bool regulator_active = has_active_co2_regulator(equipment_);
    for (const auto& bed : beds_) {
        if (!bed) continue;
        for (const auto& equipment : equipment_) {
            if (!is_operational_equipment(equipment.get())) continue;
            update_bed_with_equipment(*bed, *equipment, dt, regulator_active);
        }
        bed->update(dt);
    }
}
