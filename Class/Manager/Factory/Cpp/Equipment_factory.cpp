#include "Class/Manager/Factory/Header/Equipment_factory.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Fertilizer_Equipment.h"
#include "Class/Exception/Header/All_exception.h"

std::unique_ptr<Equipment> Equipment_factory::create(const std::string& type, const std::string& name,
        double energy, double brightness, double spectrum, double resource, double consumption) const {
    if (type == "Lighting") return std::make_unique<Lighting>(name, energy, brightness, spectrum);
    if (type == "Ventilation_equipment") return std::make_unique<Ventilation_equipment>(name, energy);
    if (type == "Light_sensor") return std::make_unique<Light_sensor>(name, energy);
    if (type == "CO2_sensor") return std::make_unique<CO2_sensor>(name, energy);
    if (type == "Watering_equipment") return std::make_unique<Watering_equipment>(name, energy, resource, consumption);
    if (type == "Fertilizer_equipment") return std::make_unique<Fertilizer_equipment>(name, energy, resource, consumption);
    throw Invalid_argument_exception("equipment_type", "Выбранный тип оборудования не поддерживается");
}
