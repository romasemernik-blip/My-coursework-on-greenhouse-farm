#include "Class/Greenhouse/Header/Greenhouse_manager.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Solar_panel.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Soil_conditioner_equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Humidity_sensor.h"
#include "Class/Manager/Planting/Header/Planting_service.h"
#include "Class/Manager/Equipment_service/Header/Equipment_repair_service.h"
#include "Class/Manager/Bed_care/Header/Bed_care_service.h"
#include "Class/Manager/Bed_management/Header/Bed_management_service.h"
#include "Class/Base/Header/Equipment.h"
#include "Class/Inheritor/Equipment/Header/Permanent_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Manager/File_manager/Header/Plant_type_data.h"
#include "Class/Inheritor/Human/Header/Agronomist.h"
#include <cassert>
#include <memory>
#include <vector>
#include <chrono>
#include <ctime>
#include <cstdio>
class Test_permanent_equipment : public Permanent_equipment {
public:
    Test_permanent_equipment() : Permanent_equipment("Пассивный датчик", 0.0) {}
    void turn_on() override { set_is_on(true); }
    void turn_off() override { set_is_on(false); }
    std::string get_type() const override { return "test_permanent"; }
};

class Test_equipment : public Equipment {
public:
    Test_equipment() : Equipment("Лампа", 1) {}

    void turn_on() override {
        if (get_repair_in_progress()) {
            throw Invalid_argument_exception("equipment", "repair is in progress");
        }
        set_is_on(true);
    }

    void turn_off() override { set_is_on(false); }
    std::string get_type() const override { return "test"; }
};

int main() {
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local_time{};
#if defined(_WIN32)
    localtime_s(&local_time, &now);
#else
    localtime_r(&now, &local_time);
#endif
    const int current_year = local_time.tm_year + 1900;
    Agronomist valid_agronomist("Иван", "Иванов", "Иванович", 1980, "M", 2000, current_year - 2000);
    bool invalid_age_at_start_rejected = false;
    try { Agronomist invalid_agronomist("Пётр", "Петров", "", 2000, "M", 2017, 9); }
    catch (const Invalid_argument_exception&) { invalid_age_at_start_rejected = true; }
    assert(invalid_age_at_start_rejected);
    bool under_eighteen_human_rejected = false;
    try { Agronomist underage("Анна", "Иванова", "", static_cast<std::size_t>(current_year - 17), "F", current_year, 0); }
    catch (const Invalid_birth_year_exception&) { under_eighteen_human_rejected = true; }
    assert(under_eighteen_human_rejected);
    bool invalid_experience_rejected = false;
    try { valid_agronomist.set_experience_years(101); }
    catch (const Invalid_argument_exception&) { invalid_experience_rejected = true; }
    assert(invalid_experience_rejected);

    Greenhouse_manager manager;
    assert(manager.add_greenhouse("A", "/tmp/a"));
    assert(manager.add_greenhouse("B", "/tmp/b"));
    assert(manager.assign_owner(0, "Оператор А"));
    assert(!manager.assign_owner(0, "Оператор Б"));
    assert(manager.owner_at(0) == "Оператор А");
    const std::string owner_manifest = "/tmp/greenhouse_owner_registry_test.txt";
    assert(manager.save_manifest(owner_manifest));
    Greenhouse_manager restored_manager;
    assert(restored_manager.load_manifest(owner_manifest));
    assert(restored_manager.owner_at(0) == "Оператор А");
    std::remove(owner_manifest.c_str());
    manager.set_active(0); auto& a = manager.active_model(); a = Greenhouse("A",10,10,5,1000);
    auto bed_a = std::make_unique<Bed>(1,1,2.0,1.0); a.add_bed(std::move(bed_a));
    manager.set_active(1); const Greenhouse& b = manager.active_model();
    assert(b.get_bed_count() == 0);
    manager.set_active(0); assert(manager.active_model().get_bed_count() == 1);

    // Solar panels recharge the greenhouse energy reserve while switched on.
    Greenhouse solar_greenhouse("Солнечная теплица", 10.0, 10.0, 4.0, 1000.0);
    solar_greenhouse.consume_energy(1000.0);
    auto solar_panel = std::make_unique<Solar_panel>("Панель крыши", 25.0);
    solar_panel->turn_on();
    solar_greenhouse.add_equipment(std::move(solar_panel));
    solar_greenhouse.update(2.0, false);
    assert(solar_greenhouse.get_current_energy() == 50.0);
    solar_greenhouse.get_equipment(0)->turn_off();
    solar_greenhouse.update(2.0, false);
    assert(solar_greenhouse.get_current_energy() == 50.0);

    Greenhouse conditioner_greenhouse("Теплица с регулятором", 10.0, 10.0, 4.0, 1000.0);
    Bed conditioner_bed(1, 1, 2.0, 1.0);
    auto conditioner_plant = std::make_unique<Plant>("conditioner-plant", "Томат", 0.0, 1.0, 22.0, 60.0);
    Plant* conditioner_plant_ptr = conditioner_plant.get();
    conditioner_bed.add_plant(std::move(conditioner_plant));
    conditioner_greenhouse.add_bed(std::make_unique<Bed>(std::move(conditioner_bed)));
    auto conditioner = std::make_unique<Soil_conditioner_equipment>("Регулятор", 5.0, 10.0, 1.0);
    conditioner_greenhouse.add_equipment(std::move(conditioner));
    const double ph_before = conditioner_greenhouse.get_bed(0)->get_soil_ph();
    conditioner_greenhouse.update(2.0, false);
    assert(conditioner_greenhouse.get_bed(0)->get_soil_ph() == ph_before);
    auto* one_shot_conditioner = dynamic_cast<Soil_conditioner_equipment*>(conditioner_greenhouse.get_equipment(0));
    assert(one_shot_conditioner != nullptr);
    one_shot_conditioner->turn_on();
    one_shot_conditioner->apply_to_bed(*conditioner_greenhouse.get_bed(0), 1.0);
    assert(conditioner_greenhouse.get_bed(0)->get_soil_ph() < ph_before);
    assert(one_shot_conditioner->get_resource_left() == 9.0);

    Humidity_sensor humidity_sensor("Датчик влажности", 1.0);
    humidity_sensor.set_environment_value(62.0);
    assert(humidity_sensor.read() == 62.0);
    assert(humidity_sensor.is_too_humid_for_dry_crops());

    bool oversized_greenhouse_rejected = false;
    try { Greenhouse oversized("Слишком большая", 51.0, 10.0, 4.0, 1000.0); }
    catch (const Invalid_argument_exception&) { oversized_greenhouse_rejected = true; }
    assert(oversized_greenhouse_rejected);
    Greenhouse bed_limit_greenhouse("Лимит грядок", 10.0, 10.0, 4.0, 1000.0);
    for (int i = 0; i < 40; ++i) bed_limit_greenhouse.add_bed(std::make_unique<Bed>(1, 1, 0.5, 0.5));
    bool forty_first_bed_rejected = false;
    try { bed_limit_greenhouse.add_bed(std::make_unique<Bed>(1, 1, 0.5, 0.5)); }
    catch (const Invalid_argument_exception&) { forty_first_bed_rejected = true; }
    assert(forty_first_bed_rejected);
    Greenhouse equipment_limit_greenhouse("Лимит оборудования", 10.0, 10.0, 4.0, 1000.0);
    for (int i = 0; i < 30; ++i) equipment_limit_greenhouse.add_equipment(std::make_unique<Solar_panel>("Панель", 1.0));
    bool thirty_first_equipment_rejected = false;
    try { equipment_limit_greenhouse.add_equipment(std::make_unique<Solar_panel>("Лишняя панель", 1.0)); }
    catch (const Invalid_argument_exception&) { thirty_first_equipment_rejected = true; }
    assert(thirty_first_equipment_rejected);

    Greenhouse bed_owner("Сервисная теплица", 10.0, 10.0, 4.0, 1000.0);
    Bed_management_service bed_management;
    const Bed& managed_bed = bed_management.create_bed(bed_owner, 2.0, 1.0, "Иванов Иван");
    assert(bed_owner.get_bed_count() == 1);
    assert(bed_management.index_of(bed_owner, &managed_bed) == 0);
    assert(managed_bed.get_position_x() == 0.0 && managed_bed.get_position_y() == 0.0);
    const Bed& second_bed = bed_management.create_bed(bed_owner, 2.0, 1.0, "Иванов Иван", 2.0, 0.0);
    assert(second_bed.get_position_x() == 2.0 && second_bed.get_position_y() == 0.0);
    bool overlapping_bed_rejected = false;
    try { bed_management.create_bed(bed_owner, 2.0, 1.0, "Иванов Иван", 1.0, 0.0); }
    catch (const Invalid_argument_exception&) { overlapping_bed_rejected = true; }
    assert(overlapping_bed_rejected);
    bed_management.remove_bed(bed_owner, 1);
    bed_management.remove_bed(bed_owner, 0);
    assert(bed_owner.get_bed_count() == 0);
    bool undersized_bed_rejected = false;
    try { bed_management.create_bed(bed_owner, 0.4, 1.0, "Иванов Иван"); }
    catch (const Invalid_argument_exception&) { undersized_bed_rejected = true; }
    assert(undersized_bed_rejected);
    bool invalid_bed_rejected = false;
    try { bed_management.create_bed(bed_owner, 20.0, 1.0, "Иванов Иван"); }
    catch (const Invalid_argument_exception&) { invalid_bed_rejected = true; }
    assert(invalid_bed_rejected);
    const Bed& maximum_bed = bed_management.create_bed(bed_owner, 8.0, 8.0, "Иванов Иван");
    assert(maximum_bed.get_area() == 64.0);
    bed_management.remove_bed(bed_owner, 0);
    bool oversized_bed_rejected = false;
    try { bed_management.create_bed(bed_owner, 8.5, 1.0, "Иванов Иван"); }
    catch (const Invalid_argument_exception&) { oversized_bed_rejected = true; }
    assert(oversized_bed_rejected);
    bool missing_agronomist_rejected = false;
    try { bed_management.create_bed(bed_owner, 1.0, 1.0, ""); }
    catch (const Invalid_argument_exception&) { missing_agronomist_rejected = true; }
    assert(missing_agronomist_rejected);

    Bed bed(1,1,1.0,1.0);
    Plant_type_data tomato(Plant_type_configuration{"Томат", 22, 60, 1, 1, "tomato", 0.8, 60});
    Planting_service planting;
    assert(planting.maximum_capacity(bed) == 4);
    auto plants = planting.plant(bed,tomato,4,"Иванов Иван");
    assert(plants.size() == 4 && bed.get_free_plant_area() < 1e-8);
    for (std::size_t i=0;i<4;++i) assert(bed.get_plant(i)->get_occupied_area() == 0.25);

    // Culture-specific growth multiplier must survive planting and affect development.
    Plant_type_data fast_crop(Plant_type_configuration{"Быстрая культура", 22, 60, 1, 2.0, "fast_crop"});
    Bed growth_bed(1, 1, 2.0, 1.0);
    auto fast_plants = planting.plant(growth_bed, fast_crop, 1, "Иванов Иван");
    assert(fast_plants.front()->get_culture_growth_speed() == 2.0);
    fast_plants.front()->update(4.0, 60.0, 6.5, 60.0, 800.0, 1.0);
    plants.front()->update(4.0, 60.0, 6.5, 60.0, 800.0, 1.0);
    assert(fast_plants.front()->get_stage_progress() > plants.front()->get_stage_progress());
    Plant lifecycle_plant("lifecycle", "Томат", 0.0, 1.0, 22.0, 60.0);
    lifecycle_plant.advance_stage(24.0);
    assert(lifecycle_plant.get_stage() == Growth_stage::Vegetative && !lifecycle_plant.get_is_mature());
    lifecycle_plant.advance_stage(36.0);
    assert(lifecycle_plant.get_stage() == Growth_stage::Flowering && !lifecycle_plant.get_is_mature());
    lifecycle_plant.advance_stage(30.0);
    assert(lifecycle_plant.get_stage() == Growth_stage::Fruiting && !lifecycle_plant.get_is_mature());
    assert(lifecycle_plant.get_hours_until_mature() == 48.0);
    lifecycle_plant.advance_stage(47.0);
    assert(!lifecycle_plant.get_is_mature());
    lifecycle_plant.advance_stage(1.0);
    assert(lifecycle_plant.get_stage() == Growth_stage::Mature && lifecycle_plant.get_is_mature());

    bool invalid_growth_rejected = false;
    try { fast_plants.front()->set_culture_growth_speed(0.0); }
    catch (const std::exception&) { invalid_growth_rejected = true; }
    assert(invalid_growth_rejected);

    Watering_equipment watering_device("Полив", 1.0, 100.0, 1.0);
    watering_device.turn_on();
    watering_device.use(1.0);
    watering_device.apply_wear(3.0); // ещё три растения на той же грядке
    assert(watering_device.get_wear_level() == 4.0);

    Test_equipment lamp;
    lamp.set_required_spare_parts(2.5);
    assert(lamp.get_required_spare_parts() == 2.5);
    lamp.apply_wear(100);
    std::vector<Equipment*> equipment{&lamp};
    Equipment_repair_service repair;
    repair.start_repair(lamp,"Иванов Иван",equipment,8);
    assert(lamp.get_repair_in_progress());
    bool blocked=false; try { lamp.turn_on(); } catch (...) { blocked=true; }
    assert(blocked);

    Test_equipment scheduled_service;
    scheduled_service.apply_wear(10.0);
    std::vector<Equipment*> scheduled_equipment{&scheduled_service};
    repair.start_repair(scheduled_service, "Плановый механик", scheduled_equipment, 8.0);
    assert(scheduled_service.get_repair_in_progress());
    scheduled_service.advance_repair(8.0);
    assert(!scheduled_service.get_repair_in_progress());
    assert(scheduled_service.get_wear_level() == 0.0);

    Test_equipment low_wear_service;
    low_wear_service.apply_wear(9.9);
    bool low_wear_repair_rejected = false;
    try { low_wear_service.start_repair("Ремонтник", 8.0); }
    catch (const Invalid_argument_exception&) { low_wear_repair_rejected = true; }
    assert(low_wear_repair_rejected);
    // Один агроном закрепляется только за одной задачей до её завершения.
    Test_equipment second_lamp;
    second_lamp.apply_wear(100);
    equipment.push_back(&second_lamp);
    bool second_task_blocked = false;
    try { repair.start_repair(second_lamp, "Иванов Иван", equipment, 8); }
    catch (const Invalid_argument_exception&) { second_task_blocked = true; }
    assert(second_task_blocked);
    repair.start_repair(second_lamp, "Петров Пётр", equipment, 8);
    repair.start_repair(lamp, "Сидоров Сергей", equipment, 8);
    assert(repair.is_agronomist_busy("Иванов Иван", equipment));
    assert(lamp.get_repair_agronomists().size() == 2);
    assert(second_lamp.get_repair_agronomists().size() == 1);
    lamp.advance_repair(8);
    second_lamp.advance_repair(8);
    assert(!repair.is_agronomist_busy("Иванов Иван", equipment));
    assert(!lamp.get_repair_in_progress() && !lamp.get_is_broken());

    Greenhouse passive_wear_greenhouse("Пассивный износ", 10.0, 10.0, 4.0, 1000.0);
    passive_wear_greenhouse.add_equipment(std::make_unique<Test_permanent_equipment>());
    passive_wear_greenhouse.update(100.0, false);
    assert(passive_wear_greenhouse.get_equipment(0)->get_wear_level() > 0.0);
    assert(passive_wear_greenhouse.get_equipment(0)->get_wear_level() < 1.0);

    Storage fertilizer_stock(10.0);
    fertilizer_stock.add("Удобрение", 1.0);
    assert(fertilizer_stock.get_amount("Удобрение") == 1.0);
    fertilizer_stock.remove("Удобрение", 0.5);
    assert(fertilizer_stock.get_amount("Удобрение") == 0.5);
    bool insufficient_fertilizer_rejected = false;
    try { fertilizer_stock.remove("Удобрение", 0.6); }
    catch (const Invalid_argument_exception&) { insufficient_fertilizer_rejected = true; }
    assert(insufficient_fertilizer_rejected);

    Storage harvest_storage(10.0);
    Bed harvest_bed(1, 1, 1.0, 1.0);
    auto tomato_harvest = std::make_unique<Plant>("tomato-harvest", "Томат", 0.0, 1.0, 22.0, 60.0);
    auto cucumber_harvest = std::make_unique<Plant>("cucumber-harvest", "Огурец", 0.0, 1.0, 22.0, 60.0);
    tomato_harvest->advance_stage(200.0);
    cucumber_harvest->advance_stage(200.0);
    harvest_bed.add_plant(std::move(tomato_harvest));
    harvest_bed.add_plant(std::move(cucumber_harvest));
    Bed_care_service care;
    assert(care.collect_mature(harvest_bed, harvest_storage, 1.5) == 2);
    assert(harvest_storage.get_amount("Томат") == 1.5);
    assert(harvest_storage.get_amount("Огурец") == 1.5);
    assert(harvest_storage.get_amount("Урожай") == 0.0);

    Storage storage(100);
    care.water_bed(bed,10);
    assert(bed.get_moisture() == 60);
    care.water_bed(bed, 100.0);
    assert(bed.get_moisture() == 100.0);
    bool watering_blocked_at_maximum = false;
    try { care.water_bed(bed, 1.0); }
    catch (const Invalid_argument_exception&) { watering_blocked_at_maximum = true; }
    assert(watering_blocked_at_maximum);

    Bed fertilizer_bed(1, 1, 1.0, 1.0);
    auto fertilizer_plants = planting.plant(fertilizer_bed, tomato, 1, "Иванов Иван");
    const double hours_before_fertilizer = fertilizer_plants.front()->get_hours_until_mature();
    care.fertilize_bed(fertilizer_bed, 0.1);
    assert(fertilizer_plants.front()->get_hours_until_mature() < hours_before_fertilizer);
    return 0;
}
