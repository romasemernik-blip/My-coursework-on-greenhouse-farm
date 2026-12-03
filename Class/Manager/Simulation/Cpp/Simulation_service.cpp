#include "Class/Manager/Simulation/Header/Simulation_service.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include <algorithm>
#include <cmath>

Simulation_tick_result Simulation_service::advance(Greenhouse& greenhouse, Schedule& schedule,
        double elapsed_hours, double total_hours, bool global_light_on) const {
    Simulation_tick_result result;
    if (!std::isfinite(elapsed_hours) || elapsed_hours <= 0.0) return result;

    const double hour_of_day = std::fmod(std::max(0.0, total_hours), 24.0);
    const double ambient_light = (hour_of_day >= 6.0 && hour_of_day < 18.0) ? 55.0 : 5.0;
    Light_sensor* light_sensor = nullptr;
    CO2_sensor* co2_sensor = nullptr;
    Lighting* main_lamp = nullptr;
    for (std::size_t i = 0; i < greenhouse.get_equipment_count(); ++i) {
        Equipment* equipment = greenhouse.get_equipment(i);
        if (!light_sensor) light_sensor = dynamic_cast<Light_sensor*>(equipment);
        if (!co2_sensor) co2_sensor = dynamic_cast<CO2_sensor*>(equipment);
        if (!main_lamp) main_lamp = dynamic_cast<Lighting*>(equipment);
    }

    if (light_sensor) {
        light_sensor->set_environment_value(ambient_light);
        light_sensor->read();
        result.sensor_updated = true;
        // Датчик только измеряет освещённость. Переключение ламп выполняется
        // исключительно вручную пользователем, поэтому симуляция не меняет
        // состояние света и освещённость грядок автоматически.
        if (main_lamp) {
            result.effective_light = main_lamp->get_is_on()
                ? std::min(100.0, light_sensor->get_last_value() + main_lamp->get_brightness())
                : light_sensor->get_last_value();
        } else {
            result.effective_light = light_sensor->get_last_value();
        }
    }

    if (co2_sensor && greenhouse.get_bed_count() > 0) {
        double total_co2 = 0.0;
        std::size_t measured_beds = 0;
        for (std::size_t i = 0; i < greenhouse.get_bed_count(); ++i) {
            if (Bed* bed = greenhouse.get_bed(i)) { total_co2 += bed->get_co2_level(); ++measured_beds; }
        }
        if (measured_beds > 0) {
            co2_sensor->set_environment_value(total_co2 / static_cast<double>(measured_beds));
            co2_sensor->read();
            result.sensor_updated = true;
        }
    }

    for (std::size_t i = 0; i < greenhouse.get_equipment_count(); ++i) {
        Equipment* equipment = greenhouse.get_equipment(i);
        const bool was_repairing = equipment->get_repair_in_progress();
        equipment->advance_repair(elapsed_hours);
        if (was_repairing) {
            result.repair_state_changed = true;
            if (!equipment->get_repair_in_progress()) result.completed_repairs.push_back(equipment->get_name());
        }
    }

    greenhouse.update(elapsed_hours, global_light_on);
    schedule.update(elapsed_hours);
    schedule.execute_all();
    return result;
}
