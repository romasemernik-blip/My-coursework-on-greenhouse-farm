#include "Class/Manager/Simulation/Header/Simulation_service.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Air_conditioner.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_regulator.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_generator.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"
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


struct Climate_devices {
    const Air_conditioner* conditioner = nullptr;
    const CO2_regulator* regulator = nullptr;
    const CO2_generator* generator = nullptr;
    const Ventilation_equipment* ventilation = nullptr;
};

Climate_devices find_climate_devices(Greenhouse& greenhouse) {
    Climate_devices devices;
    for (std::size_t index = 0; index < greenhouse.get_equipment_count(); ++index) {
        Equipment* equipment = greenhouse.get_equipment(index);
        if (!equipment || equipment->get_is_broken() || equipment->get_repair_in_progress()) continue;
        if (auto* automatic_ventilation = dynamic_cast<Ventilation_equipment*>(equipment)) {
            automatic_ventilation->turn_on();
        }
        if (const auto* item = dynamic_cast<const Air_conditioner*>(equipment); item && item->get_is_on())
            devices.conditioner = item;
        if (const auto* item = dynamic_cast<const CO2_regulator*>(equipment); item && item->get_is_on())
            devices.regulator = item;
        if (const auto* item = dynamic_cast<const CO2_generator*>(equipment); item && item->get_is_on())
            devices.generator = item;
        if (const auto* item = dynamic_cast<const Ventilation_equipment*>(equipment); item && item->get_is_on())
            devices.ventilation = item;
    }
    return devices;
}

void update_bed_climate(Bed& bed, const Climate_devices& devices,
                        double ambient_temperature, double dt) {
    double temperature = bed.get_temperature();
    const double air_exchange = devices.ventilation ? 0.18 : 0.035;
    temperature += (ambient_temperature - temperature) * std::min(1.0, air_exchange * dt);
    if (devices.conditioner) {
        const double target = devices.conditioner->get_target_temperature();
        temperature += std::clamp(target - temperature, -1.2 * dt, 1.2 * dt);
    }
    bed.set_temperature(std::clamp(temperature, -20.0, 60.0));

    double co2 = bed.get_co2_level();
    constexpr double natural_target = 420.0;
    const double exchange = devices.ventilation ? 0.22 : 0.025;
    co2 += (natural_target - co2) * std::min(1.0, exchange * dt);
    if (devices.regulator) {
        const double target = devices.regulator->get_target_co2();
        if (devices.generator && co2 < target) {
            co2 += std::min(devices.generator->get_generation_rate() * dt, target - co2);
        } else {
            co2 += std::clamp(target - co2, -18.0 * dt, 18.0 * dt);
        }
    } else if (devices.generator) {
        co2 += devices.generator->get_generation_rate() * dt;
    }
    bed.set_co2_level(std::clamp(co2, 300.0, 2000.0));
}

void update_greenhouse_climate(Greenhouse& greenhouse, double total_hours, double dt) {
    const double day_hour = std::fmod(std::max(0.0, total_hours), 24.0);
    // В течение суток температура естественно колеблется, а не остаётся постоянной.
    const double ambient_temperature = 17.0 + 5.0 * std::sin((day_hour - 6.0) * 3.14159265358979323846 / 12.0);
    const Climate_devices devices = find_climate_devices(greenhouse);
    for (std::size_t index = 0; index < greenhouse.get_bed_count(); ++index) {
        if (Bed* bed = greenhouse.get_bed(index)) {
            update_bed_climate(*bed, devices, ambient_temperature, dt);
        }
    }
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
    constexpr double maximum_step_hours = 0.1;
    while (processed + 1e-9 < elapsed_hours) {
        const double step = std::min(maximum_step_hours, elapsed_hours - processed);
        const auto sensors = find_sensors(greenhouse);
        const double simulated_time = interval_start + processed;
        update_light_sensor(sensors, calculate_ambient_light(simulated_time), result);
        update_greenhouse_climate(greenhouse, simulated_time, step);
        update_co2_sensor(sensors, greenhouse, result);
        advance_repairs(greenhouse, step, result);
        greenhouse.update(step, global_light_on);
        schedule.update(step);
        schedule.execute_all();
        processed += step;
    }
    return result;
}
