#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
out="${TMPDIR:-/tmp}/greenhouse_core_logic_tests"
cd "$root"
g++ -std=c++17 -I. tests/core_logic_tests.cpp \
  Class/Base/Cpp/Bed.cpp \
  Class/Base/Cpp/Human.cpp \
  Class/Inheritor/Human/Cpp/Agronomist.cpp \
  Class/Base/Cpp/Bed_inventory.cpp \
  Class/Base/Cpp/Plant_traits.cpp \
  Class/Base/Cpp/Plant_environment.cpp \
  Class/Base/Cpp/Plant_identity.cpp \
  Class/Base/Cpp/Equipment.cpp \
  Class/Inheritor/Equipment/Cpp/Single_use_Equipment.cpp \
  Class/Inheritor/Inheritor2/Single_use_Equipment/Cpp/Watering_Equipment.cpp \
  Class/Base/Cpp/Plant.cpp \
  Class/Base/Cpp/Greenhouse.cpp \
  Class/Base/Cpp/Greenhouse_properties.cpp \
  Class/Inheritor/Equipment/Cpp/Permanent_Equipment.cpp \
  Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Solar_panel.cpp \
  Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Soil_conditioner_equipment.cpp \
  Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Humidity_sensor.cpp \
  Class/Inheritor/Inheritor2/Permanent_Equipment/Cpp/Sensor.cpp \
  Class/Base/Cpp/Storage.cpp \
  Class/Manager/File_manager/Cpp/Plant_type_data.cpp \
  Class/Manager/Planting/Cpp/Planting_service.cpp \
  Class/Manager/Equipment_service/Cpp/Equipment_repair_service.cpp \
  Class/Manager/Bed_care/Cpp/Bed_care_service.cpp \
  Class/Manager/Bed_management/Cpp/Bed_management_service.cpp \
  Class/Greenhouse/Cpp/Greenhouse_manager.cpp \
  -o "$out"
"$out"
g++ -std=c++17 -I. -fsyntax-only Class/Manager/Simulation/Cpp/Simulation_service.cpp
python3 tests/check_class_method_limits.py
echo "Основные тесты логики и архитектурная проверка пройдены."
