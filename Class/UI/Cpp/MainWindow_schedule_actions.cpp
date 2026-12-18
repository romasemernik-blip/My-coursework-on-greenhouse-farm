#include "Class/UI/Header/MainWindow.h"
#include "Class/Inheritor/Operation/Header/Auto_Operation.h"
#include <memory>
#include "Class/Exception/Header/All_exception.h"

#include <string>
#include <utility>

void MainWindowCore::save_schedule_operation(const ScheduleOperationConfig& operation) {
    try {
        auto action = build_schedule_action(operation.operation_type, operation.operation_name,
            operation.bed_index, operation.equipment_index, operation.effect, operation.energy_cost);
        Auto_operation_options options;
        options.interval = operation.interval;
        options.priority_level = operation.priority;
        options.action = std::move(action);
        options.first_run_delay = operation.first_run_delay;
        options.operation_type = operation.operation_type.toUtf8().toStdString();
        options.bed_index = operation.bed_index;
        options.equipment_index = operation.equipment_index;
        options.effect = operation.effect;
        const bool continuous_equipment_action =
            operation.operation_type == "LightingOn" || operation.operation_type == "LightingOff" ||
            operation.operation_type == "VentilationOn" || operation.operation_type == "VentilationOff" ||
            operation.operation_type == "TemperatureControl" || operation.operation_type == "CO2Control" ||
            operation.operation_type == "PassiveEquipmentOn";
        const double launch_energy_cost = continuous_equipment_action ? 0.0 : operation.energy_cost;
        auto created_operation = std::make_unique<Auto_operation>(
            operation.operation_name.toUtf8().toStdString(), launch_energy_cost,
            nullptr, nullptr, std::move(options));
        state().model.schedule_.add_operation(std::move(created_operation));
        PersistenceController::save_schedule_data(*this);
        log_business_action(QString("Создана автоматическая операция «%1»").arg(operation.operation_name), "Администратор");
        log(QString("Создана автооперация '%1': до следующего применения %2 ч, повтор каждые %3 ч.")
            .arg(operation.operation_name)
            .arg(operation.first_run_delay, 0, 'f', 2)
            .arg(operation.interval, 0, 'f', 2));
        if (state().model.sys_log_) {
            state().model.sys_log_->log("Создана автооперация: " + operation.operation_name.toUtf8().toStdString() +
                "; тип: " + operation.operation_type.toUtf8().toStdString() +
                "; до следующего применения через " + std::to_string(operation.first_run_delay) +
                " ч; интервал " + std::to_string(operation.interval) + " ч.");
        }
        refresh_schedule_view();
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Создание автоматической операции");
    }
}


void MainWindowCore::replace_schedule_operation(std::size_t index,
        const ScheduleOperationConfig& operation, double elapsed, bool first_pending) {
    try {
        auto action = build_schedule_action(operation.operation_type, operation.operation_name,
            operation.bed_index, operation.equipment_index, operation.effect, operation.energy_cost);
        Auto_operation_options options;
        options.interval = operation.interval;
        options.priority_level = operation.priority;
        options.action = std::move(action);
        options.first_run_delay = operation.first_run_delay;
        options.operation_type = operation.operation_type.toUtf8().toStdString();
        options.bed_index = operation.bed_index;
        options.equipment_index = operation.equipment_index;
        options.effect = operation.effect;
        const bool continuous_equipment_action =
            operation.operation_type == "LightingOn" || operation.operation_type == "LightingOff" ||
            operation.operation_type == "VentilationOn" || operation.operation_type == "VentilationOff" ||
            operation.operation_type == "TemperatureControl" || operation.operation_type == "CO2Control" ||
            operation.operation_type == "PassiveEquipmentOn";
        auto replacement = std::make_unique<Auto_operation>(
            operation.operation_name.toUtf8().toStdString(),
            continuous_equipment_action ? 0.0 : operation.energy_cost,
            nullptr, nullptr, std::move(options));
        replacement->restore_timer_state(elapsed, first_pending);
        state().model.schedule_.remove_operation(index);
        state().model.schedule_.add_operation(std::move(replacement));
        PersistenceController::save_schedule_data(*this);
        log_business_action(QString("Изменена автоматическая операция «%1»").arg(operation.operation_name), "Администратор");
        refresh_schedule_view();
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Изменение автоматической операции");
    }
}
