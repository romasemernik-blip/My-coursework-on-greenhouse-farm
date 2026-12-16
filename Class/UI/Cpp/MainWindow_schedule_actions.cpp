#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/MainWindow.h"
#include "Class/Manager/File_manager/Header/Storage_loader.h"
#include "Class/Manager/File_manager/Header/Human_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Weather/Header/Clear.h"
#include "Class/Inheritor/Weather/Header/Rain.h"
#include "Class/Inheritor/Weather/Header/Storm.h"
#include "Class/Inheritor/Weather/Header/Snow.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Air_conditioner.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_regulator.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_generator.h" 
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Fertilizer_Equipment.h"
#include "Class/Inheritor/Operation/Header/Auto_Operation.h"
#include "Class/Inheritor/Human/Header/Agronomist.h"
#include "Class/Inheritor/Human/Header/Operator.h"
#include "Class/Manager/Authorization/Header/Authorization_manager.h"
#include "Class/Manager/Visual_loader/Header/Visual_asset_loader.h"
#include "Class/Manager/Planting/Header/Planting_service.h"
#include "Class/Manager/Equipment_service/Header/Equipment_repair_service.h"
#include "Class/Manager/Bed_care/Header/Bed_care_service.h"
#include "Class/Manager/Bed_management/Header/Bed_management_service.h"
#include "Class/Manager/Simulation/Header/Simulation_service.h"
#include "Class/Manager/Factory/Header/Equipment_factory.h"
#include "Class/Manager/Factory/Header/Human_factory.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QComboBox>
#include <QMap>
#include <QFileDialog>
#include <QMessageBox>
#include <QSplitter>
#include <QInputDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QAbstractSpinBox>
#include <QDate>
#include <QFileInfo>
#include <QFile>
#include <QLabel>
#include <QPixmap>
#include <QMenu>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QTimer>
#include <QCloseEvent>
#include <cmath>
#include <QDateTime>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDir>
#include <QDebug>
#include <QColor>
#include <QFont>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <random>
#include <stdexcept>
#include <QStringList>
#include <QTextStream>

namespace {
QString required_equipment_type(const QString& operation_type) {
    if (operation_type == "Watering") return "Watering_equipment";
    if (operation_type == "Fertilizer") return "Fertilizer_equipment";
    if (operation_type == "TemperatureControl") return "Air_conditioner";
    if (operation_type == "CO2Control") return "CO2_regulator";
    if (operation_type == "VentilationOn" || operation_type == "VentilationOff") {
        return "Ventilation_equipment";
    }
    return "Lighting";
}

QString operation_effect_label(const QString& operation_type) {
    if (operation_type == "Watering") return "Увеличение влажности:";
    if (operation_type == "Fertilizer") return "Разовая доза на растение (кг):";
    if (operation_type == "TemperatureControl") return "Целевая температура:";
    if (operation_type == "CO2Control") return "Целевой уровень CO₂:";
    return "Эффект операции:";
}

void populate_equipment_options(const Greenhouse& greenhouse, QComboBox* equipment_box,
                                const QComboBox* type_box, QDoubleSpinBox* effect_spin,
                                const QFormLayout* form) {
    const QString operation_type = type_box->currentData().toString();
    const QString required_type = required_equipment_type(operation_type);
    const bool uses_effect = operation_type == "Watering" || operation_type == "Fertilizer" || operation_type == "TemperatureControl" || operation_type == "CO2Control";
    effect_spin->setRange(operation_type == "CO2Control" ? 300.0 :
                           (operation_type == "TemperatureControl" ? 5.0 :
                           (operation_type == "Fertilizer" ? 0.01 : 0.1)),
                           operation_type == "CO2Control" ? 2000.0 :
                           (operation_type == "TemperatureControl" ? 40.0 :
                           (operation_type == "Fertilizer" ? 100000.0 : 100.0)));
    effect_spin->setDecimals(operation_type == "CO2Control" ? 0 : 1);
    effect_spin->setSuffix(operation_type == "Fertilizer" ? " кг/растение" :
        (operation_type == "TemperatureControl" ? " °C" : (operation_type == "CO2Control" ? " ppm" : " %")));
    effect_spin->setReadOnly(operation_type == "Fertilizer" || operation_type == "Watering");
    effect_spin->setValue(operation_type == "Fertilizer" ? 0.10 :
        (operation_type == "TemperatureControl" ? 22.0 : (operation_type == "CO2Control" ? 800.0 : 20.0)));
    effect_spin->setToolTip(operation_type == "Fertilizer"
        ? "Количество кг на одно растение; 1 кг соответствует 1 часу ускорения роста."
        : (operation_type == "TemperatureControl" ? "Целевая температура выбранной грядки."
        : (operation_type == "CO2Control" ? "Целевая концентрация CO₂ выбранной грядки."
        : "На сколько процентных пунктов увеличить влажность грядки.")));
    if (QLabel* label = qobject_cast<QLabel*>(form->labelForField(effect_spin))) {
        label->setText(operation_effect_label(operation_type));
    }
    effect_spin->setVisible(uses_effect);
    if (QWidget* label = form->labelForField(effect_spin)) label->setVisible(uses_effect);

    equipment_box->clear();
    if (operation_type == "CO2Control") {
        const bool generator_available = std::any_of(
            greenhouse.get_equipment_collection().begin(), greenhouse.get_equipment_collection().end(),
            [](const std::unique_ptr<Equipment>& equipment) {
                const auto* generator = equipment ? dynamic_cast<const CO2_generator*>(equipment.get()) : nullptr;
                return generator && !generator->get_is_broken() && !generator->get_repair_in_progress();
            });
        if (!generator_available) return;
    }
    for (std::size_t index = 0; index < greenhouse.get_equipment_count(); ++index) {
        const Equipment* equipment = greenhouse.get_equipment(index);
        if (equipment == nullptr || QString::fromStdString(equipment->get_type()) != required_type ||
            equipment->get_is_broken() || equipment->get_repair_in_progress()) continue;
        equipment_box->addItem(QString::fromStdString(equipment->get_name()) +
            QString(" (%1)").arg(QString::fromStdString(equipment->get_type())),
            static_cast<int>(index));
    }
    if (operation_type == "Fertilizer" || operation_type == "Watering") {
        const int selected_index = equipment_box->currentIndex() >= 0 ? equipment_box->currentData().toInt() : -1;
        const Equipment* selected = selected_index >= 0
            ? greenhouse.get_equipment(static_cast<std::size_t>(selected_index)) : nullptr;
        const auto* dispenser = operation_type == "Fertilizer"
            ? dynamic_cast<const Fertilizer_equipment*>(selected) : nullptr;
        const auto* pump = operation_type == "Watering"
            ? dynamic_cast<const Watering_equipment*>(selected) : nullptr;
        effect_spin->setValue(dispenser ? dispenser->get_resource_consumption()
            : (pump ? pump->get_resource_consumption() : 0.0));
    }
}
}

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
            operation.operation_type == "TemperatureControl" || operation.operation_type == "CO2Control";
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



