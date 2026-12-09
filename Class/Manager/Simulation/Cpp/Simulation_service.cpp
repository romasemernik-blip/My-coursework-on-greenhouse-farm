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
};

Simulation_sensors find_sensors(Greenhouse& greenhouse) {
    Simulation_sensors sensors;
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
    if (!sensors.light) return;
    sensors.light->set_environment_value(ambient_light);
    sensors.light->read();
    result.sensor_updated = true;
    // Освещение меняется только вручную; датчик не переключает лампы.
    const double measured_light = sensors.light->get_last_value();
    result.effective_light = sensors.lamp && sensors.lamp->get_is_on()
        ? std::min(100.0, measured_light + sensors.lamp->get_brightness())
        : measured_light;
}

void update_co2_sensor(const Simulation_sensors& sensors,
                       const Greenhouse& greenhouse,
                       Simulation_tick_result& result) {
    if (!sensors.co2 || greenhouse.get_bed_count() == 0) return;
    double total_co2 = 0.0;
    std::size_t measured_beds = 0;
    for (std::size_t index = 0; index < greenhouse.get_bed_count(); ++index) {
        const Bed* bed = greenhouse.get_bed(index);
        if (!bed) continue;
        total_co2 += bed->get_co2_level();
        ++measured_beds;
    }
    if (measured_beds == 0) return;
    sensors.co2->set_environment_value(total_co2 / static_cast<double>(measured_beds));
    sensors.co2->read();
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
    if (!std::isfinite(elapsed_hours) || elapsed_hours <= 0.0) {
        return result;
    }

    const auto sensors = find_sensors(greenhouse);
    const double ambient_light = calculate_ambient_light(total_hours);
    update_light_sensor(sensors, ambient_light, result);
    update_co2_sensor(sensors, greenhouse, result);
    advance_repairs(greenhouse, elapsed_hours, result);

    greenhouse.update(elapsed_hours, global_light_on);
    schedule.update(elapsed_hours);
    schedule.execute_all();
    return result;
}
