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
void set_equipment_field_visible(const QFormLayout& form, QWidget* field, bool visible) {
    field->setVisible(visible);
    if (QWidget* label = form.labelForField(field)) label->setVisible(visible);
}

void update_equipment_parameter_fields(const QFormLayout& form, const QComboBox& type_box,
        QDoubleSpinBox& brightness, QDoubleSpinBox& spectrum,
        QDoubleSpinBox& resource, QDoubleSpinBox& consumption) {
    const QString type = type_box.currentData().toString();
    const bool is_lighting = type == "Lighting";
    const bool is_consumable = type == "Watering_equipment" || type == "Fertilizer_equipment";
    set_equipment_field_visible(form, &brightness, is_lighting);
    set_equipment_field_visible(form, &spectrum, is_lighting);
    set_equipment_field_visible(form, &resource, is_consumable);
    set_equipment_field_visible(form, &consumption, is_consumable);

    const bool watering = type == "Watering_equipment";
    if (QLabel* label = qobject_cast<QLabel*>(form.labelForField(&resource))) {
        label->setText(watering ? "Запас воды (л):" : "Запас удобрений (кг):");
    }
    if (QLabel* label = qobject_cast<QLabel*>(form.labelForField(&consumption))) {
        label->setText(watering ? "Расход воды (л):" : "Расход удобрений (кг):");
    }
}
}

void MainWindow::on_add_equipment_clicked() {
    // В диалоге показываются только те типы оборудования, для которых в проекте
    // существуют конкретные (не абстрактные) классы и загрузчик файлов.
    QDialog dialog(this);
    dialog.setWindowTitle("Добавление оборудования");
    dialog.setMinimumWidth(460);

    auto* form = make_parent_owned<QFormLayout>(&dialog);
    auto* type_box = make_parent_owned<QComboBox>(&dialog);
    type_box->addItem("Осветительная лампа", "Lighting");
    type_box->addItem("Вентиляционная установка", "Ventilation_equipment");
    type_box->addItem("Датчик освещённости", "Light_sensor");
    type_box->addItem("Датчик CO2", "CO2_sensor");
    type_box->addItem("Система полива", "Watering_equipment");
    type_box->addItem("Система внесения удобрений", "Fertilizer_equipment");

    auto* name_edit = make_parent_owned<QLineEdit>(&dialog);
    name_edit->setPlaceholderText("Введите название оборудования");
    name_edit->setValidator(make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[А-Яа-яЁё0-9 _-]*$"), name_edit));

    auto* energy_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    energy_spin->setRange(0.0, 1000000.0);
    energy_spin->setDecimals(2);
    energy_spin->setValue(50.0);
    energy_spin->setSuffix(" ед.");

    // Параметры осветительного оборудования.
    auto* brightness_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    brightness_spin->setRange(0.0, 100.0);
    brightness_spin->setDecimals(1);
    brightness_spin->setValue(80.0);
    brightness_spin->setSuffix(" %");

    auto* spectrum_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    spectrum_spin->setRange(380.0, 780.0);
    spectrum_spin->setDecimals(0);
    spectrum_spin->setValue(550.0);
    spectrum_spin->setSuffix(" нм");

    // Параметры устройств, расходующих запас воды или удобрений.
    auto* resource_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    resource_spin->setRange(0.0, 1000000000.0);
    resource_spin->setDecimals(2);
    resource_spin->setValue(100.0);

    auto* consumption_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    consumption_spin->setRange(0.01, 1000000.0);
    consumption_spin->setDecimals(2);
    consumption_spin->setValue(1.0);

    form->addRow("Тип оборудования:", type_box);
    form->addRow("Название:", name_edit);
    form->addRow("Энергопотребление:", energy_spin);
    form->addRow("Яркость:", brightness_spin);
    form->addRow("Спектр излучения:", spectrum_spin);
    form->addRow("Начальный запас:", resource_spin);
    form->addRow("Расход за операцию:", consumption_spin);

    const auto update_parameter_fields = [form, type_box, brightness_spin, spectrum_spin,
                                         resource_spin, consumption_spin]() {
        update_equipment_parameter_fields(*form, *type_box, *brightness_spin,
            *spectrum_spin, *resource_spin, *consumption_spin);
    };
    connect(type_box, QOverload<int>::of(&QComboBox::currentIndexChanged),
            &dialog, [update_parameter_fields](int) { update_parameter_fields(); });
    update_parameter_fields();

    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         Qt::Horizontal, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Создать");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);

    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, name_edit]() {
        if (name_edit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Не указано название",
                                 "Введите название оборудования.");
            name_edit->setFocus();
            return;
        }
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    try {
        const QString type = type_box->currentData().toString();
        const std::string name = name_edit->text().trimmed().toUtf8().toStdString();
        const double energy = energy_spin->value();
        Equipment_factory equipment_factory;
        auto new_equipment = equipment_factory.create(type.toUtf8().toStdString(), name, energy,
            brightness_spin->value(), spectrum_spin->value(), resource_spin->value(), consumption_spin->value());

        const QString display_type = type_box->currentText();
        state_.model.greenhouse_->add_equipment(std::move(new_equipment));
        refresh_equipment_view();
        log(QString("Добавлено оборудование: %1 (%2).").arg(name_edit->text().trimmed(), display_type));
        log_business_action(QString("Добавлено оборудование: %1 (%2)").arg(name_edit->text().trimmed(), display_type), "Администратор");
        if (state_.model.sys_log_) {
            state_.model.sys_log_->log("Добавлено оборудование: " + name + " (" + type.toUtf8().toStdString() + ").");
        }

        // Если исходная папка уже выбрана, обновляем equipment.txt сразу.
        // Изменение немедленно фиксируется в активной теплице.
        if (!state_.paths.current_save_folder_.isEmpty()) {
            state_.model.file_manager_.save_equipment(
                QDir(state_.paths.current_save_folder_).filePath("equipment.txt").toUtf8().toStdString(),
                state_.model.greenhouse_->get_equipment_collection());
        }
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Добавление оборудования");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Добавление оборудования: ошибка пути");
    }
}

void MainWindow::on_repair_equipment_clicked() {
    if (state_.widgets.equipment_list_widget_->currentRow() < 0) {
        QMessageBox::information(this, "Ремонт", "Выберите оборудование, которое требуется починить.");
        return;
    }
    const auto index = static_cast<std::size_t>(state_.widgets.equipment_list_widget_->currentRow());
    if (index >= state_.model.greenhouse_->get_equipment_count()) return;
    Equipment* equipment = state_.model.greenhouse_->get_equipment(index);
    if (!equipment->get_is_broken()) {
        QMessageBox::information(this, "Ремонт", "Выбранное оборудование не требует ремонта.");
        return;
    }
    QStringList agronomists;
    for (const auto& person : state_.model.humans_) {
        if (person && person->get_role() == "Agronomist") agronomists << QString::fromStdString(person->get_full_name());
    }
    if (agronomists.isEmpty()) {
        QMessageBox::warning(this, "Нет агрономов", "Для ремонта необходимо нанять агронома.");
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(equipment->get_repair_in_progress() ? "Добавить ремонтников" : "Назначить ремонт");
    auto* layout = make_parent_owned<QVBoxLayout>(&dialog);
    layout->addWidget(make_parent_owned<QLabel>("Выберите одного или нескольких агрономов. Один сотрудник может ремонтировать несколько единиц оборудования одновременно.", &dialog));
    auto* list = make_parent_owned<QListWidget>(&dialog);
    for (const QString& name : agronomists) {
        auto* item = make_parent_owned<QListWidgetItem>(name, list);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        const bool already_assigned = std::find(equipment->get_repair_agronomists().begin(), equipment->get_repair_agronomists().end(), name.toUtf8().toStdString()) != equipment->get_repair_agronomists().end();
        item->setCheckState(already_assigned ? Qt::Checked : Qt::Unchecked);
    }
    layout->addWidget(list);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    QStringList selected;
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->checkState() == Qt::Checked) selected << list->item(i)->text();
    if (selected.isEmpty()) {
        QMessageBox::warning(this, "Не выбраны ремонтники", "Отметьте хотя бы одного агронома.");
        return;
    }
    try {
        std::vector<Equipment*> equipment_items;
        for (std::size_t i = 0; i < state_.model.greenhouse_->get_equipment_count(); ++i) equipment_items.push_back(state_.model.greenhouse_->get_equipment(i));
        Equipment_repair_service repair_service;
        for (const QString& name : selected)
            repair_service.start_repair(*equipment, name.toUtf8().toStdString(), equipment_items, 8.0);
        refresh_equipment_view();
        log(QString("К ремонту оборудования «%1» назначены: %2.").arg(QString::fromStdString(equipment->get_name()), selected.join(", ")));
        log_business_action(QString("Начат ремонт оборудования «%1»; ремонтники: %2").arg(QString::fromStdString(equipment->get_name()), selected.join(", ")), "Агроном");
        save_current_data(false);
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Начало ремонта оборудования");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Начало ремонта оборудования: ошибка пути");
    }
}

void MainWindow::on_toggle_light_clicked() {
    for (std::size_t i = 0; i < state_.model.greenhouse_->get_equipment_count(); ++i) {
        Equipment* eq = state_.model.greenhouse_->get_equipment(i);
        if (eq->get_type() == "Lighting") {
            if (eq->get_is_on()) eq->turn_off(); else eq->turn_on();
            refresh_equipment_view();
            log("Свет переключен.");
            log_business_action(QString("Переключено освещение оборудования «%1»: %2").arg(QString::fromStdString(eq->get_name()), eq->get_is_on() ? "ВКЛ" : "ВЫКЛ"));
            save_current_data(false);
            return;
        }
    }
}

