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
    if (operation_type == "VentilationOn" || operation_type == "VentilationOff") {
        return "Ventilation_equipment";
    }
    return "Lighting";
}

QString operation_effect_label(const QString& operation_type) {
    if (operation_type == "Watering") return "Увеличение влажности:";
    if (operation_type == "Fertilizer") return "Ускорение созревания (часы):";
    return "Эффект операции:";
}

void populate_equipment_options(const Greenhouse& greenhouse, QComboBox* equipment_box,
                                const QComboBox* type_box, QDoubleSpinBox* effect_spin,
                                const QFormLayout* form) {
    const QString operation_type = type_box->currentData().toString();
    const QString required_type = required_equipment_type(operation_type);
    const bool uses_effect = operation_type == "Watering" || operation_type == "Fertilizer";
    effect_spin->setValue(operation_type == "Fertilizer" ? 5.0 : 20.0);
    effect_spin->setToolTip(operation_type == "Fertilizer"
        ? "Дополнительное количество часов роста для растений на грядке."
        : "На сколько процентных пунктов увеличить влажность грядки.");
    if (QLabel* label = qobject_cast<QLabel*>(form->labelForField(effect_spin))) {
        label->setText(operation_effect_label(operation_type));
    }
    effect_spin->setVisible(uses_effect);
    if (QWidget* label = form->labelForField(effect_spin)) label->setVisible(uses_effect);

    equipment_box->clear();
    for (std::size_t index = 0; index < greenhouse.get_equipment_count(); ++index) {
        const Equipment* equipment = greenhouse.get_equipment(index);
        if (equipment == nullptr || QString::fromStdString(equipment->get_type()) != required_type) continue;
        equipment_box->addItem(QString::fromStdString(equipment->get_name()) +
            QString(" (%1)").arg(QString::fromStdString(equipment->get_type())),
            static_cast<int>(index));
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
        auto created_operation = std::make_unique<Auto_operation>(
            operation.operation_name.toUtf8().toStdString(), operation.energy_cost,
            nullptr, nullptr, std::move(options));
        state().model.schedule_.add_operation(std::move(created_operation));
        PersistenceController::save_schedule_data(*this);
        log_business_action(QString("Создана автоматическая операция «%1»").arg(operation.operation_name), "Администратор");
        log(QString("Создана автооперация '%1': первый запуск через %2 ч, повтор каждые %3 ч.")
            .arg(operation.operation_name)
            .arg(operation.first_run_delay, 0, 'f', 2)
            .arg(operation.interval, 0, 'f', 2));
        if (state().model.sys_log_) {
            state().model.sys_log_->log("Создана автооперация: " + operation.operation_name.toUtf8().toStdString() +
                "; тип: " + operation.operation_type.toUtf8().toStdString() +
                "; первый запуск через " + std::to_string(operation.first_run_delay) +
                " ч; интервал " + std::to_string(operation.interval) + " ч.");
        }
        refresh_schedule_view();
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Создание автоматической операции");
    }
}



