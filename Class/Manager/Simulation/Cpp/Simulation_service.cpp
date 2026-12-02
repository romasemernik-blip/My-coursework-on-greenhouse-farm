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
        const double measured_ambient = light_sensor->read();
        result.sensor_updated = true;
        if (main_lamp && !main_lamp->get_is_broken() && !main_lamp->get_repair_in_progress()) {
            if (measured_ambient < 35.0) main_lamp->turn_on();
            else main_lamp->turn_off();
        }
        const double lamp_output = (main_lamp && main_lamp->get_is_on()) ? main_lamp->get_brightness() : 0.0;
        result.effective_light = std::min(100.0, measured_ambient + lamp_output);
        for (std::size_t i = 0; i < greenhouse.get_bed_count(); ++i) {
            Bed* bed = greenhouse.get_bed(i);
            bed->set_lighting_on(result.effective_light > 0.0);
            bed->set_light_intensity(result.effective_light);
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
