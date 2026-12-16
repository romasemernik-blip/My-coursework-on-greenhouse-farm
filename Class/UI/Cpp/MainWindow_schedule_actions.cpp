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
        save_schedule_data();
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

void MainWindow::on_add_schedule_operation_clicked() {
    if (state().model.greenhouse_->get_bed_count() == 0) {
        QMessageBox::warning(this, "Нет грядок", "Сначала загрузите или создайте хотя бы одну грядку.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Создание автоматической операции");
    dialog.setMinimumWidth(500);

    auto* form = make_parent_owned<QFormLayout>(&dialog);
    auto* name_edit = make_parent_owned<QLineEdit>("Автоматическая операция", &dialog);
    name_edit->setValidator(make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[А-Яа-яЁё0-9 _-]*$"), name_edit));

    auto* type_box = make_parent_owned<QComboBox>(&dialog);
    type_box->addItem("Автополив", "Watering");
    type_box->addItem("Автоудобрение", "Fertilizer");
    type_box->addItem("Автовключение освещения", "LightingOn");
    type_box->addItem("Автовыключение освещения", "LightingOff");
    type_box->addItem("Автовключение вентиляции", "VentilationOn");
    type_box->addItem("Автовыключение вентиляции", "VentilationOff");

    auto* bed_box = make_parent_owned<QComboBox>(&dialog);
    int selected_bed_index = 0;
    for (std::size_t i = 0; i < state().model.greenhouse_->get_bed_count(); ++i) {
        const Bed* bed = state().model.greenhouse_->get_bed(i);
        bed_box->addItem(QString("Грядка %1 (рядов: %2)")
                            .arg(static_cast<qulonglong>(i + 1))
                            .arg(bed ? bed->get_numb_row() : 0),
                        static_cast<int>(i));
        if (bed == state().model.current_selected_bed_) selected_bed_index = static_cast<int>(i);
    }
    bed_box->setCurrentIndex(selected_bed_index);

    auto* equipment_box = make_parent_owned<QComboBox>(&dialog);
    auto* first_run_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    first_run_spin->setRange(0.0, 720.0);
    first_run_spin->setDecimals(2);
    first_run_spin->setValue(0.0);
    first_run_spin->setSuffix(" ч после запуска");
    first_run_spin->setToolTip("Через сколько игровых часов выполнить операцию первый раз.");

    auto* interval_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    interval_spin->setRange(1.0, 720.0);
    interval_spin->setDecimals(2);
    interval_spin->setValue(24.0);
    interval_spin->setSuffix(" ч");
    interval_spin->setToolTip("Через сколько игровых часов повторять операцию после первого выполнения.");

    auto* priority_spin = make_parent_owned<QSpinBox>(&dialog);
    priority_spin->setRange(0, 100);
    priority_spin->setValue(1);

    auto* energy_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    energy_spin->setRange(0.0, 1000000.0);
    energy_spin->setDecimals(2);
    energy_spin->setReadOnly(true);
    energy_spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    energy_spin->setSuffix(" ед. за запуск");
    energy_spin->setToolTip("Рассчитывается автоматически по мощности выбранного оборудования и числу растений на грядке.");

    auto* effect_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    effect_spin->setRange(0.1, 100.0);
    effect_spin->setDecimals(1);
    effect_spin->setValue(20.0);
    effect_spin->setSuffix(" %");

    form->addRow("Название:", name_edit);
    form->addRow("Тип операции:", type_box);
    form->addRow("Целевая грядка:", bed_box);
    form->addRow("Оборудование:", equipment_box);
    form->addRow("Первый запуск:", first_run_spin);
    form->addRow("Частота повторения:", interval_spin);
    form->addRow("Приоритет (0–100):", priority_spin);
    form->addRow("Расчётные затраты:", energy_spin);
    form->addRow("Эффект операции:", effect_spin);

    const auto update_energy_estimate = [this, equipment_box, bed_box, energy_spin]() {
        const int equipment_index = equipment_box->currentData().toInt();
        const int bed_index = bed_box->currentData().toInt();
        const Equipment* equipment = equipment_index >= 0 ? state().model.greenhouse_->get_equipment(static_cast<std::size_t>(equipment_index)) : nullptr;
        const Bed* bed = bed_index >= 0 ? state().model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index)) : nullptr;
        const double plants = bed ? static_cast<double>(bed->get_plant_count()) : 0.0;
        const double load_factor = 1.0 + plants * 0.01;
        energy_spin->setValue(equipment ? equipment->get_energy_requirement() * load_factor : 0.0);
    };
    const auto update_equipment_options = [&, this]() {
        populate_equipment_options(*state().model.greenhouse_, equipment_box, type_box, effect_spin, form);
        update_energy_estimate();
    };
    connect(type_box, QOverload<int>::of(&QComboBox::currentIndexChanged),
            &dialog, [update_equipment_options](int) { update_equipment_options(); });
    update_equipment_options();
    connect(bed_box, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog, [update_energy_estimate](int) { update_energy_estimate(); });
    connect(equipment_box, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog, [update_energy_estimate](int) { update_energy_estimate(); });

    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Создать операцию");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);

    connect(buttons, &QDialogButtonBox::accepted, &dialog,
            [&dialog, name_edit, interval_spin, first_run_spin]() {
        if (name_edit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Не указано название", "Введите название операции.");
            name_edit->setFocus();
            return;
        }
        if (first_run_spin->value() > 720.0 || interval_spin->value() < 1.0 || interval_spin->value() > 720.0) {
            QMessageBox::warning(&dialog, "Неверное расписание", "Первый запуск: от 0 до 720 игровых часов. Повторение: от 1 до 720 игровых часов.");
            return;
        }
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) return;

    const QString operation_type = type_box->currentData().toString();
    const int bed_index = bed_box->currentData().toInt();
    if (const Bed* target_bed = (bed_index >= 0)
            ? state().model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index)) : nullptr;
        !target_bed) {
        QMessageBox::warning(this, "Грядка не выбрана", "Выберите существующую грядку.");
        return;
    }

    const int equipment_index = equipment_box->currentData().toInt();
    if (equipment_index < 0 || !state().model.greenhouse_->get_equipment(static_cast<std::size_t>(equipment_index))) {
        QMessageBox::warning(this, "Не выбрано оборудование", "Для автооперации необходимо выбрать подходящее оборудование.");
        return;
    }

    const ScheduleOperationConfig operation{
        operation_type, name_edit->text().trimmed(), bed_index, equipment_index,
        effect_spin->value(), interval_spin->value(), first_run_spin->value(),
        energy_spin->value(), priority_spin->value()};
    save_schedule_operation(operation);
}

