#include "Class/Manager/Factory/Header/Equipment_factory.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Air_conditioner.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_regulator.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_generator.h" 
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Humidity_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Solar_panel.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Soil_conditioner_equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Fertilizer_Equipment.h"
#include "Class/Exception/Header/All_exception.h"

std::unique_ptr<Equipment> Equipment_factory::create(std::string_view type, std::string_view name,
        double energy, double brightness, double spectrum, double resource, double consumption) const {
    std::unique_ptr<Equipment> result;
    double spare_parts = 1.0;
    if (type == "Air_conditioner") { result = std::make_unique<Air_conditioner>(name, energy, brightness); spare_parts = 2.5; }
    else if (type == "CO2_regulator") { result = std::make_unique<CO2_regulator>(name, energy, resource > 0.0 ? resource : 800.0); spare_parts = 2.0; }
    else if (type == "CO2_generator") { result = std::make_unique<CO2_generator>(name, energy, consumption > 0.0 ? consumption : 80.0); spare_parts = 2.0; }
    else if (type == "Lighting") { result = std::make_unique<Lighting>(name, energy, brightness, spectrum); spare_parts = 2.0; }
    else if (type == "Ventilation_equipment") { result = std::make_unique<Ventilation_equipment>(name, energy); spare_parts = 1.5; }
    else if (type == "Light_sensor") { result = std::make_unique<Light_sensor>(name, energy); spare_parts = 0.5; }
    else if (type == "CO2_sensor") { result = std::make_unique<CO2_sensor>(name, energy); spare_parts = 0.5; }
    else if (type == "Humidity_sensor") { result = std::make_unique<Humidity_sensor>(name, energy); spare_parts = 0.5; }
    else if (type == "Solar_panel") { result = std::make_unique<Solar_panel>(name, consumption); spare_parts = 3.0; }
    else if (type == "Soil_conditioner_equipment") { result = std::make_unique<Soil_conditioner_equipment>(name, energy, resource, consumption); spare_parts = 2.0; }
    else if (type == "Watering_equipment") { result = std::make_unique<Watering_equipment>(name, energy, resource, consumption); spare_parts = 1.0; }
    else if (type == "Fertilizer_equipment") { result = std::make_unique<Fertilizer_equipment>(name, energy, resource, consumption); spare_parts = 1.5; }
    else throw Invalid_argument_exception("equipment_type", "Выбранный тип оборудования не поддерживается");
    result->set_required_spare_parts(spare_parts);
    return result;
}
