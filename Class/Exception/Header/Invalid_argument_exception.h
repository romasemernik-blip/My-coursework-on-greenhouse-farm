#pragma once
#include "Class/Exception/Header/Greenhouse_exception.h"
#include <array>
#include <string>
#include <utility>

class Invalid_argument_exception : public Greenhouse_exception {
private:
    std::string argument_name_;
    std::string value_repr_;
public:
    Invalid_argument_exception(const std::string& argument_name,
                               const std::string& value_repr)
        : Greenhouse_exception(
              "Недопустимое значение параметра «" + localize_name(argument_name) +
              "»: " + localize_detail(value_repr))
        , argument_name_(argument_name)
        , value_repr_(value_repr)
    {}

    const std::string& argument_name() const noexcept { return argument_name_; }
    const std::string& value_repr()    const noexcept { return value_repr_; }

private:
    static std::string localize_name(const std::string& name) {
        static const std::array<std::pair<const char*, const char*>, 100> names{{
            {"height", "высота"}, {"water_requirement", "потребность в воде"},
            {"current_health", "здоровье"}, {"bed_slot_index", "место на грядке"},
            {"growth_stage", "стадия роста"}, {"stage_progress", "прогресс стадии"},
            {"stage_duration", "длительность стадии"}, {"dt", "время шага"},
            {"amount", "количество"}, {"optimal_temperature", "оптимальная температура"},
            {"optimal_humidity", "оптимальная влажность"}, {"optimal_co2", "оптимальный CO₂"},
            {"optimal_ph", "оптимальная кислотность почвы"}, {"culture_growth_speed", "скорость роста культуры"},
            {"light_intensity", "освещённость"}, {"co2_level", "уровень CO₂"},
            {"target_temperature", "целевая температура"}, {"target_co2", "целевой уровень CO₂"},
            {"soil_ph", "кислотность почвы"}, {"moisture", "влажность"},
            {"length", "длина"}, {"width", "ширина"}, {"bed_area", "площадь грядки"},
            {"numb_row", "количество рядов"}, {"numb_crop_row", "количество рядов культур"},
            {"bed_position", "положение грядки"}, {"mature_age", "время после созревания"},
            {"growth_boost", "ускорение роста"}, {"co2_generation_rate", "производительность генератора CO₂"},
            {"bed", "грядка"}, {"plant", "растение"}, {"equipment", "оборудование"},
            {"access_level", "уровень доступа"}, {"account", "учётная запись"},
            {"agronomist", "агроном"}, {"agronomist_name", "имя агронома"},
            {"bed_dimensions", "размеры грядки"}, {"bed_limit", "лимит грядок"},
            {"brightness", "яркость"}, {"capacity", "вместимость"}, {"co2_sensor_value", "показания датчика CO₂"},
            {"count", "количество"}, {"crop", "культура"}, {"current_energy", "текущая энергия"},
            {"delay_hours", "задержка"}, {"duration_hours", "длительность"}, {"elapsed", "прошедшее время"},
            {"energy_cost", "расход энергии"}, {"energy_requirement", "потребление энергии"},
            {"equipment_limit", "лимит оборудования"}, {"equipment_type", "тип оборудования"},
            {"experience_years", "стаж"}, {"fertilizer", "удобрение"}, {"fertilizer_dose", "доза удобрения"},
            {"fertilizer_equipment", "дозатор удобрений"}, {"fertilizer_growth", "ускорение роста от удобрения"},
            {"fertilizer_stock", "запас удобрения"}, {"first_name", "имя"}, {"first_run_delay", "задержка первого запуска"},
            {"generation_rate", "производительность генератора"}, {"growth_speed", "скорость роста"},
            {"human", "сотрудник"}, {"humidity_sensor_value", "показания датчика влажности"},
            {"index", "индекс"}, {"input", "ввод"}, {"interval", "интервал"},
            {"last_name", "фамилия"}, {"lighting_equipment", "осветительное оборудование"},
            {"max_energy", "максимальная энергия"}, {"max_value", "максимальное значение"},
            {"min_value", "минимальное значение"}, {"name", "название"}, {"occupied_area", "занимаемая площадь"},
            {"operation", "операция"}, {"plant_area", "площадь растений"}, {"plant_id", "идентификатор растения"},
            {"plant_index", "индекс растения"}, {"plant_type", "тип растения"}, {"plant_types", "типы растений"},
            {"readiness", "готовность"}, {"repair", "ремонт"}, {"required_spare_parts", "необходимые запчасти"},
            {"resource_consumption", "расход ресурса"}, {"resource_left", "остаток ресурса"}, {"role", "роль"},
            {"schedule_operation", "автоматическая операция"}, {"shift", "смена"}, {"soil_conditioner", "регулятор почвы"},
            {"soil_solution", "раствор для почвы"}, {"spectrum_nm", "длина волны"}, {"start_year", "год начала работы"},
            {"target", "цель"}, {"temperature", "температура"}, {"time_manager", "игровое время"},
            {"type_name", "название типа культуры"}, {"water", "вода"}, {"watering_equipment", "система полива"},
            {"watering_resource", "запас воды"}, {"wear_level", "степень износа"}, {"worked_hours", "отработанное время"}
        }};
        for (const auto& [key, localized] : names) {
            if (name == key) return localized;
        }
        return name;
    }

    static std::string localize_detail(const std::string& detail) {
        if (detail == "out of range") return "значение вне допустимого диапазона";
        if (detail == "must be non-negative") return "значение не может быть отрицательным";
        if (detail == "must be positive") return "значение должно быть положительным";
        if (detail == "must not be null") return "значение не может быть пустым";
        if (detail == "must not be empty") return "значение не должно быть пустым";
        if (detail == "no resource left") return "ресурс закончился";
        if (detail == "must be finite") return "значение должно быть конечным числом";
        if (detail == "must be finite and non-negative") return "значение должно быть конечным неотрицательным числом";
        if (detail == "must be finite and positive") return "значение должно быть конечным положительным числом";
        if (detail == "must be in [0, 14]") return "значение должно находиться в диапазоне от 0 до 14";
        if (detail == "must be in [0, 10000]") return "значение должно находиться в диапазоне от 0 до 10 000";
        if (detail == "must be in [-20, 80]") return "значение должно находиться в диапазоне от −20 до 80";
        if (detail == "must be in [0, 1]") return "значение должно находиться в диапазоне от 0 до 1";
        if (detail == "must be >= -1") return "значение должно быть не меньше −1";
        if (detail == "must be non-negative") return "значение не может быть отрицательным";
        if (detail == "must be positive") return "значение должно быть положительным";
        if (detail == "unknown growth stage") return "неизвестная стадия роста";
        if (detail == "must be finite and in [0, 100]") return "значение должно находиться в диапазоне от 0 до 100";
        if (detail == "must be in [0, 100]") return "значение должно находиться в диапазоне от 0 до 100";
        if (detail == "must be in [380, 780]") return "значение должно находиться в диапазоне от 380 до 780";
        if (detail == "must be less than max_value") return "значение должно быть меньше максимального";
        if (detail == "must be greater than min_value") return "значение должно быть больше минимального";
        if (detail == "plant is not mature") return "растение ещё не созрело";
        if (detail == "is not set") return "значение не задано";
        if (detail == "must be in [0, 5]") return "значение должно находиться в диапазоне от 0 до 5";
        if (detail == "must be in [0, max_energy]") return "значение превышает доступную энергию";
        if (detail == "must be in (0, 10]") return "значение должно быть больше 0 и не более 10";
        if (detail == "must be finite and in (0, 10]") return "значение должно быть конечным, больше 0 и не более 10";
        if (detail == "must be positive and finite") return "значение должно быть конечным и положительным";
        if (detail == "cannot be less than current load") return "значение не может быть меньше текущей загрузки";
        if (detail == "equipment index out of range") return "индекс оборудования вне допустимого диапазона";
        if (detail == "operation index out of range") return "индекс операции вне допустимого диапазона";
        if (detail == "plant index out of range") return "индекс растения вне допустимого диапазона";
        if (detail == "not enough crop in storage") return "на складе недостаточно урожая";
        if (detail == "not enough free bed area") return "на грядке недостаточно свободного места";
        if (detail == "not enough resource") return "недостаточно ресурса";
        if (detail == "repair already in progress") return "ремонт уже выполняется";
        if (detail == "repair is not in progress") return "оборудование сейчас не ремонтируется";
        if (detail == "string must not be empty") return "строка не должна быть пустой";
        if (detail == "only ASCII letters, digits, underscore and hyphen are allowed")
            return "допускаются только латинские буквы, цифры, знак подчёркивания и дефис";
        if (detail.rfind("not a number: ", 0) == 0) return "введено не число: " + detail.substr(14);
        if (detail.rfind("not an integer: ", 0) == 0) return "введено не целое число: " + detail.substr(16);
        if (detail.rfind("not a positive integer: ", 0) == 0) return "введено не положительное целое число: " + detail.substr(24);
        return detail;
    }
};