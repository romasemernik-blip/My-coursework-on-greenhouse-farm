#include "Class/Greenhouse/Header/Greenhouse_manager.h"
#include "Class/Manager/Planting/Header/Planting_service.h"
#include "Class/Manager/Equipment_service/Header/Equipment_repair_service.h"
#include "Class/Manager/Bed_care/Header/Bed_care_service.h"
#include "Class/Manager/Bed_management/Header/Bed_management_service.h"
#include "Class/Base/Header/Equipment.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Manager/File_manager/Header/Plant_type_data.h"
#include <cassert>
#include <memory>
#include <vector>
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
    Greenhouse_manager manager;
    assert(manager.add_greenhouse("A", "/tmp/a"));
    assert(manager.add_greenhouse("B", "/tmp/b"));
    manager.set_active(0); auto& a = manager.active_model(); a = Greenhouse("A",10,10,5,1000);
    auto bed_a = std::make_unique<Bed>(1,1,2.0,1.0); a.add_bed(std::move(bed_a));
    manager.set_active(1); const Greenhouse& b = manager.active_model();
    assert(b.get_bed_count() == 0);
    manager.set_active(0); assert(manager.active_model().get_bed_count() == 1);

    Greenhouse bed_owner("Сервисная теплица", 10.0, 10.0, 4.0, 1000.0);
    Bed_management_service bed_management;
    const Bed& managed_bed = bed_management.create_bed(bed_owner, 2.0, 1.0, "Иванов Иван");
    assert(bed_owner.get_bed_count() == 1);
    assert(bed_management.index_of(bed_owner, &managed_bed) == 0);
    bed_management.remove_bed(bed_owner, 0);
    assert(bed_owner.get_bed_count() == 0);
    bool invalid_bed_rejected = false;
    try { bed_management.create_bed(bed_owner, 20.0, 1.0, "Иванов Иван"); }
    catch (const Invalid_argument_exception&) { invalid_bed_rejected = true; }
    assert(invalid_bed_rejected);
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

    Test_equipment lamp;
    lamp.apply_wear(100);
    std::vector<Equipment*> equipment{&lamp};
    Equipment_repair_service repair;
    repair.start_repair(lamp,"Иванов Иван",equipment,8);
    assert(lamp.get_repair_in_progress());
    bool blocked=false; try { lamp.turn_on(); } catch (...) { blocked=true; }
    assert(blocked);
    // Один сотрудник может быть назначен на несколько объектов,
    // а на один объект можно назначить несколько сотрудников.
    Test_equipment second_lamp;
    second_lamp.apply_wear(100);
    equipment.push_back(&second_lamp);
    repair.start_repair(second_lamp, "Иванов Иван", equipment, 8);
    repair.start_repair(lamp, "Петров Пётр", equipment, 8);
    assert(!repair.is_agronomist_busy("Иванов Иван", equipment));
    assert(lamp.get_repair_agronomists().size() == 2);
    assert(second_lamp.get_repair_agronomists().size() == 1);
    lamp.advance_repair(8);
    second_lamp.advance_repair(8);
    assert(!lamp.get_repair_in_progress() && !lamp.get_is_broken());

    Storage storage(100);
    Bed_care_service care;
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
