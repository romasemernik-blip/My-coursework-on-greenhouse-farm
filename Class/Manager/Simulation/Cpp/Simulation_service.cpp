#include "Class/Manager/Simulation/Header/Simulation_service.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include <algorithm>
#include <cmath>

namespace {
struct Simulation_sensors {
    Light_sensor* light = nullptr;
    CO2_sensor* co2 = nullptr;
    const Lighting* lamp = nullptr;
    Greenhouse* greenhouse = nullptr;
};

Simulation_sensors find_sensors(Greenhouse& greenhouse) {
    Simulation_sensors sensors;
    sensors.greenhouse = &greenhouse;
    for (std::size_t index = 0; index < greenhouse.get_equipment_count(); ++index) {
        Equipment* equipment = greenhouse.get_equipment(index);
        if (!sensors.light) sensors.light = dynamic_cast<Light_sensor*>(equipment);
        if (!sensors.co2) sensors.co2 = dynamic_cast<CO2_sensor*>(equipment);
        if (!sensors.lamp) sensors.lamp = dynamic_cast<const Lighting*>(equipment);
    }
    return sensors;
}

double calculate_ambient_light(double total_hours) {
    const double hour_of_day = std::fmod(std::max(0.0, total_hours), 24.0);
    return (hour_of_day >= 6.0 && hour_of_day < 18.0) ? 55.0 : 5.0;
}

void update_light_sensor(const Simulation_sensors& sensors,
                         double ambient_light,
                         Simulation_tick_result& result) {
    double measured_light = ambient_light;
    if (sensors.light) {
        sensors.light->set_environment_value(ambient_light);
        sensors.light->read();
        measured_light = sensors.light->get_last_value();
    }
    result.sensor_updated = true;
    // Встроенный датчик измеряет среду даже без отдельного объекта оборудования.
    const double greenhouse_illumination = sensors.lamp && sensors.lamp->get_is_on()
        ? std::max(measured_light, sensors.lamp->get_brightness()) : measured_light;
    result.effective_light = greenhouse_illumination;
    if (sensors.lamp) {
        for (std::size_t index = 0; index < sensors.greenhouse->get_bed_count(); ++index) {
            Bed* bed = sensors.greenhouse->get_bed(index);
            if (!bed) continue;
            if (sensors.lamp->get_is_on()) {
                // Например: локальные 60% и тепличные 80% дают 70%.
                bed->set_light_intensity((bed->get_light_intensity() + greenhouse_illumination) / 2.0);
                bed->set_lighting_on(true);
            } else {
                bed->set_lighting_on(false);
            }
        }
    }
}

void update_co2_sensor(const Simulation_sensors& sensors,
                       const Greenhouse& greenhouse,
                       Simulation_tick_result& result) {
    if (greenhouse.get_bed_count() == 0) return;
    double total_co2 = 0.0;
    std::size_t measured_beds = 0;
    for (std::size_t index = 0; index < greenhouse.get_bed_count(); ++index) {
        const Bed* bed = greenhouse.get_bed(index);
        if (!bed) continue;
        total_co2 += bed->get_co2_level();
        ++measured_beds;
    }
    if (measured_beds == 0) return;
    const double average_co2 = total_co2 / static_cast<double>(measured_beds);
    if (sensors.co2) {
        sensors.co2->set_environment_value(average_co2);
        sensors.co2->read();
    }
    result.sensor_updated = true;
}

void advance_repairs(Greenhouse& greenhouse, double elapsed_hours,
                     Simulation_tick_result& result) {
    for (std::size_t index = 0; index < greenhouse.get_equipment_count(); ++index) {
        Equipment* equipment = greenhouse.get_equipment(index);
        if (!equipment) continue;
        const bool was_repairing = equipment->get_repair_in_progress();
        equipment->advance_repair(elapsed_hours);
        if (!was_repairing) continue;
        result.repair_state_changed = true;
        if (!equipment->get_repair_in_progress()) {
            result.completed_repairs.push_back(equipment->get_name());
        }
    }
}
}

Simulation_tick_result Simulation_service::advance(Greenhouse& greenhouse, const Schedule& schedule,
        double elapsed_hours, double total_hours, bool global_light_on) const {
    Simulation_tick_result result;
    if (!std::isfinite(elapsed_hours) || elapsed_hours <= 0.0) return result;

    // total_hours передаётся как время после обновления часов; восстанавливаем начало интервала.
    const double interval_start = std::max(0.0, total_hours - elapsed_hours);
    double processed = 0.0;
    constexpr double maximum_step_hours = 1.0;
    while (processed + 1e-9 < elapsed_hours) {
        const double step = std::min(maximum_step_hours, elapsed_hours - processed);
        const auto sensors = find_sensors(greenhouse);
        const double simulated_time = interval_start + processed;
        update_light_sensor(sensors, calculate_ambient_light(simulated_time), result);
        update_co2_sensor(sensors, greenhouse, result);
        advance_repairs(greenhouse, step, result);
        greenhouse.update(step, global_light_on);
        schedule.update(step);
        schedule.execute_all();
        processed += step;
    }
    return result;
}
