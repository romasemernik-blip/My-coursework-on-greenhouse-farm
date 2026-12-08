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

void MainWindow::on_add_bed_clicked() {
    bool ok = false;
    const double length = QInputDialog::getDouble(this, "Новая грядка", "Длина грядки (м):",
        5.0, 0.1, state_.model.greenhouse_->get_length(), 2, &ok);
    if (!ok) return;
    const double width = QInputDialog::getDouble(this, "Новая грядка", "Ширина грядки (м):",
        2.0, 0.1, state_.model.greenhouse_->get_width(), 2, &ok);
    if (!ok) return;
    QString agronomist_name;
    if (!assign_agronomist_dialog(&agronomist_name)) return;
    try {
        Bed_management_service bed_service;
        bed_service.create_bed(*state_.model.greenhouse_, length, width, agronomist_name.toUtf8().toStdString());
        log(QString("Добавлена грядка размером %1×%2 м.").arg(length).arg(width));
        log_business_action(QString("Добавлена грядка %1×%2 м; агроном: %3").arg(length).arg(width).arg(agronomist_name));
        if (state_.model.act_log_) state_.model.act_log_->log_action("Оператор", state_.model.current_operator_name_.toUtf8().toStdString(), "Добавил грядку с проверкой геометрии");
        refresh_all_views();
    } catch (const Greenhouse_full_exception& e) {
        handle_exception(e, "Добавление грядки (недостаточно площади)");
    } catch (const Greenhouse_exception& e) {
        handle_exception(e, "Добавление грядки (проверьте границы и пересечения)");
    }
}

void MainWindow::on_remove_bed_clicked() {
    if (!state_.model.current_selected_bed_) {
        QMessageBox::warning(this, "Внимание", "Выберите грядку для удаления!");
        return;
    }
    try {
        Bed_management_service bed_service;
        const std::size_t index_to_remove = bed_service.index_of(*state_.model.greenhouse_, state_.model.current_selected_bed_);
        bed_service.remove_bed(*state_.model.greenhouse_, index_to_remove);
        state_.model.current_selected_bed_ = nullptr;
        log("Грядка удалена.");
        log_business_action("Удалена грядка");
        refresh_all_views();
    } catch (const Greenhouse_exception& e) {
        handle_exception(e, "Удаление грядки");
    }
}

void MainWindow::on_plant_clicked(int slot_index) {
    if (!state_.model.current_selected_bed_) return;
    Planting_service planting_service;
    constexpr double plant_cell_area = Planting_service::plant_footprint_area;
    const auto total_slots = static_cast<int>(std::floor((state_.model.current_selected_bed_->get_area() + 1e-9) / plant_cell_area));
    const auto occupied_slots = static_cast<int>(state_.model.current_selected_bed_->get_plant_count());
    const int max_count = std::max(0, total_slots - occupied_slots);
    Q_UNUSED(slot_index) // Любое свободное место на грядке доступно для посадки.
    if (max_count <= 0) {
        QMessageBox::warning(this, "Нет свободного места", QString("Свободная площадь: %1 м². Для одного растения требуется %2 м².")
            .arg(state_.model.current_selected_bed_->get_free_plant_area(), 0, 'f', 2).arg(plant_cell_area, 0, 'f', 2));
        return;
    }
    const auto& types = state_.model.file_manager_.get_plant_types();
    QStringList items;
    QMap<QString, const Plant_type_data*> available_types;
    for (const auto& type : types) {
        const QString visual_id = QString::fromStdString(type.get_visual_id());
        if (state_.widgets.beds_widget_ && state_.widgets.beds_widget_->has_plant_visuals(visual_id)) {
            const QString display = QString::fromStdString(type.get_type_name());
            items << display;
            available_types.insert(display, &type);
        }
    }
    if (items.isEmpty()) {
        QMessageBox::warning(this, "Нет доступных культур", "Для посадки добавьте все три изображения культуры в папку visuals/plants/<visual_id>.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Посадка культуры");
    dialog.setMinimumWidth(420);
    auto* form = make_parent_owned<QFormLayout>(&dialog);
    auto* crop_box = make_parent_owned<QComboBox>(&dialog);
    crop_box->addItems(items);
    auto* count_spin = make_parent_owned<QSpinBox>(&dialog);
    count_spin->setRange(1, max_count);
    count_spin->setValue(std::min(4, max_count));
    auto* agronomist_box = make_parent_owned<QComboBox>(&dialog);
    for (const auto& person : state_.model.humans_) {
        if (person && person->get_role() == "Agronomist" && !is_agronomist_repairing(person->get_full_name()))
            agronomist_box->addItem(QString::fromStdString(person->get_full_name()));
    }
    if (!state_.model.current_selected_bed_->get_agronomist_name().empty())
        agronomist_box->setCurrentText(QString::fromStdString(state_.model.current_selected_bed_->get_agronomist_name()));
    auto* capacity_label = make_parent_owned<QLabel>(&dialog);
    auto update_capacity = [=]() {
        capacity_label->setText(QString("Максимум: %1 растений | Размер одного растения: %2 м² | Свободно: %3 м²")
            .arg(max_count).arg(plant_cell_area, 0, 'f', 2).arg(state_.model.current_selected_bed_->get_free_plant_area(), 0, 'f', 2));
    };
    update_capacity();
    form->addRow("Культура:", crop_box);
    form->addRow("Количество:", count_spin);
    form->addRow("Ответственный агроном:", agronomist_box);
    form->addRow("Вместимость:", capacity_label);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (agronomist_box->count() == 0) {
        QMessageBox::warning(this, "Нет агрономов", "Сначала наймите агронома.");
        return;
    }
    if (dialog.exec() != QDialog::Accepted) return;
    const auto* selected_data = available_types.value(crop_box->currentText(), nullptr);
    if (!selected_data) return;
    const int count = count_spin->value();
    if (!state_.model.current_selected_bed_->can_fit_plants(static_cast<std::size_t>(count), plant_cell_area)) {
        QMessageBox::warning(this, "Недостаточно места", QString("Можно посадить не более %1 растений.").arg(max_count));
        return;
    }
    try {
        const auto planted = planting_service.plant(*state_.model.current_selected_bed_, *selected_data,
            static_cast<std::size_t>(count), agronomist_box->currentText().toUtf8().toStdString(),
            slot_index < 0 ? 0u : static_cast<std::size_t>(slot_index));
        log(QString("Посажено %1 растений культуры «%2». Агроном: %3.").arg(count).arg(crop_box->currentText()).arg(agronomist_box->currentText()));
        log_business_action(QString("Посадка: %1 растений культуры «%2», агроном: %3").arg(count).arg(crop_box->currentText()).arg(agronomist_box->currentText()), "Агроном");
        refresh_all_views();
        save_current_data(false);
    } catch (const Greenhouse_exception& e) { handle_exception(e, "Посадка растений"); }
}

void MainWindow::on_change_bed_agronomist_clicked() {
    if (!state_.model.current_selected_bed_) return;
    QStringList names;
    for (const auto& person : state_.model.humans_) {
        if (person && person->get_role() == "Agronomist" &&
            !is_agronomist_repairing(person->get_full_name()))
            names << QString::fromStdString(person->get_full_name());
    }
    names.removeDuplicates();
    if (names.isEmpty()) {
        QMessageBox::warning(this, "Нет доступных агрономов", "Наймите агронома или дождитесь завершения ремонта оборудования.");
        return;
    }
    bool ok = false;
    const QString current = QString::fromStdString(state_.model.current_selected_bed_->get_agronomist_name());
    const QString selected = QInputDialog::getItem(this, "Ответственный агроном",
        "Выберите агронома для грядки:", names, std::max(0, static_cast<int>(names.indexOf(current))), false, &ok);
    if (!ok || selected.isEmpty()) return;
    state_.model.current_selected_bed_->set_agronomist_name(selected.toUtf8().toStdString());
    log("Для грядки назначен агроном: " + selected);
    log_business_action("Назначен агроном грядки: " + selected, "Администратор");
    refresh_all_views();
    save_current_data(false);
}

void MainWindow::on_water_clicked() {
    if (!state_.model.current_selected_bed_) return;
    if (state_.model.current_selected_bed_->get_moisture() >= 100.0) {
        QMessageBox::information(this, "Полив заблокирован", "Эта функция заблокирована, т.к. несет вред растениям.");
        return;
    }
    if (is_agronomist_repairing(state_.model.current_selected_bed_->get_agronomist_name())) { QMessageBox::warning(this, "Агроном занят", "Ответственный агроном ремонтирует оборудование и временно не может выполнять полив."); return; }
    if (state_.model.current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(this, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }
    Single_use_equipment* selected_equipment = nullptr;
    QStringList equipment_names;
    std::vector<Single_use_equipment*> watering_devices;
    for (std::size_t i = 0; state_.model.greenhouse_ && i < state_.model.greenhouse_->get_equipment_count(); ++i) {
        Equipment* equipment = state_.model.greenhouse_->get_equipment(i);
        if (equipment && equipment->get_type() == "Watering_equipment") {
            if (auto* device = dynamic_cast<Single_use_equipment*>(equipment)) {
                watering_devices.push_back(device);
                equipment_names << QString::fromStdString(device->get_name());
            }
        }
    }
    if (watering_devices.size() > 1) {
        bool chosen = false;
        const QString name = QInputDialog::getItem(this, "Выбор системы полива",
            "Какое оборудование использовать для выбранной грядки?", equipment_names, 0, false, &chosen);
        if (!chosen) return;
        const int index = equipment_names.indexOf(name);
        if (index >= 0) selected_equipment = watering_devices[static_cast<std::size_t>(index)];
    } else if (!watering_devices.empty()) selected_equipment = watering_devices.front();
    try {
        if (selected_equipment && selected_equipment->get_resource_left() < selected_equipment->get_resource_consumption())
            throw Invalid_argument_exception("watering_resource", "В выбранной системе недостаточно воды");
        if (selected_equipment) selected_equipment->turn_on();
        Bed_care_service{}.water_bed(*state_.model.current_selected_bed_, 15.0);
        if (selected_equipment) selected_equipment->use(selected_equipment->get_resource_consumption());
        log("Грядка полита.");
        log_business_action("Полив грядки; агроном: " + QString::fromStdString(state_.model.current_selected_bed_->get_agronomist_name()), "Агроном");
        refresh_all_views();
    } catch (const Greenhouse_exception& e) {
        if (selected_equipment) selected_equipment->turn_off();
        handle_exception(e, "Полив (влажность > 100% или проблема оборудования)");
    }
}

void MainWindow::on_fertilize_clicked() {
    if (!state_.model.current_selected_bed_) return;
    if (is_agronomist_repairing(state_.model.current_selected_bed_->get_agronomist_name())) { QMessageBox::warning(this, "Агроном занят", "Ответственный агроном ремонтирует оборудование и временно не может удобрять грядку."); return; }
    if (state_.model.current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(this, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }
    Single_use_equipment* selected_equipment = nullptr;
    QStringList equipment_names;
    std::vector<Single_use_equipment*> fertilizer_devices;
    for (std::size_t i = 0; state_.model.greenhouse_ && i < state_.model.greenhouse_->get_equipment_count(); ++i) {
        Equipment* equipment = state_.model.greenhouse_->get_equipment(i);
        if (equipment && equipment->get_type() == "Fertilizer_equipment") {
            if (auto* device = dynamic_cast<Single_use_equipment*>(equipment)) {
                fertilizer_devices.push_back(device);
                equipment_names << QString::fromStdString(device->get_name());
            }
        }
    }
    if (fertilizer_devices.size() > 1) {
        bool chosen = false;
        const QString name = QInputDialog::getItem(this, "Выбор дозатора удобрений",
            "Какое оборудование использовать для выбранной грядки?", equipment_names, 0, false, &chosen);
        if (!chosen) return;
        const int index = equipment_names.indexOf(name);
        if (index >= 0) selected_equipment = fertilizer_devices[static_cast<std::size_t>(index)];
    } else if (!fertilizer_devices.empty()) selected_equipment = fertilizer_devices.front();
    try {
        if (selected_equipment && selected_equipment->get_resource_left() < selected_equipment->get_resource_consumption())
            throw Invalid_argument_exception("fertilizer_resource", "В выбранном дозаторе недостаточно удобрения");
        if (selected_equipment) selected_equipment->turn_on();
        Bed_care_service{}.fertilize_bed(*state_.model.current_selected_bed_, 0.5);
        if (selected_equipment) selected_equipment->use(selected_equipment->get_resource_consumption());
        log("Грядка удобрена.");
        log_business_action("Удобрение грядки; агроном: " + QString::fromStdString(state_.model.current_selected_bed_->get_agronomist_name()), "Агроном");
        refresh_all_views();
    } catch (const Greenhouse_exception& e) {
        if (selected_equipment) selected_equipment->turn_off();
        handle_exception(e, "Удобрение (pH вышел за пределы или проблема оборудования)");
    }
}

void MainWindow::on_toggle_bed_light_clicked() {
    if (!state_.model.current_selected_bed_) return;
    state_.model.is_bed_light_on_ = !state_.model.current_selected_bed_->get_lighting_on();
    state_.model.current_selected_bed_->set_lighting_on(state_.model.is_bed_light_on_);
    if (state_.model.is_bed_light_on_) {
        bool ok = false;
        const double intensity = QInputDialog::getDouble(this, "Освещённость грядки",
            "Интенсивность освещения (%):", state_.model.current_selected_bed_->get_light_intensity(), 0.0, 100.0, 1, &ok);
        if (!ok) { state_.model.is_bed_light_on_ = false; return; }
        state_.model.current_selected_bed_->set_light_intensity(intensity);
    }
    log_business_action(QString("Освещение грядки: %1; интенсивность: %2%").arg(state_.model.is_bed_light_on_ ? "ВКЛ" : "ВЫКЛ").arg(state_.model.is_bed_light_on_ ? state_.model.current_selected_bed_->get_light_intensity() : 0.0));
    log(QString("Свет на грядке: %1; интенсивность: %2%")
        .arg(state_.model.is_bed_light_on_ ? "ВКЛ" : "ВЫКЛ").arg(state_.model.is_bed_light_on_ ? state_.model.current_selected_bed_->get_light_intensity() : 0.0));
    refresh_all_views();
}

void MainWindow::on_collect_to_storage_clicked() {
    if (!state_.model.current_selected_bed_) return;
    if (is_agronomist_repairing(state_.model.current_selected_bed_->get_agronomist_name())) { QMessageBox::warning(this, "Агроном занят", "Ответственный агроном ремонтирует оборудование и временно не может собирать урожай."); return; }
    if (state_.model.current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(this, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }

    try {
        const auto harvested = Bed_care_service{}.collect_mature(*state_.model.current_selected_bed_, state_.model.storage_, 1.5,
            [](Plant*) { /* No per-plant callback is needed; the owning view refreshes after the batch operation. */ });
        if (harvested == 0) {
            log("Нет созревших растений.");
            return;
        }
        log(QString("Собрано растений: %1.").arg(harvested));
        log_business_action(QString("Сбор урожая: %1 растений со грядки").arg(harvested), "Агроном");
        refresh_all_views();
    } catch (const Storage_overflow_exception& e) {
        handle_exception(e, "Сбор урожая (склад переполнен)");
    }
}

void MainWindow::on_remove_dead_clicked() {
    if (!state_.model.current_selected_bed_) return;
    try {
        const auto removed = static_cast<int>(Bed_care_service{}.remove_dead(*state_.model.current_selected_bed_,
            [this](Plant*) {
                constexpr double fertilizer_yield = 0.25;
                if (state_.model.storage_.get_free_space() >= fertilizer_yield) state_.model.storage_.add("Удобрение", fertilizer_yield);
                for (std::size_t i = 0; i < state_.model.greenhouse_->get_equipment_count(); ++i) {
                    Equipment* equipment = state_.model.greenhouse_->get_equipment(i);
                    if (equipment && equipment->get_type() == "Fertilizer_equipment") {
                        if (auto* fertilizer = dynamic_cast<Single_use_equipment*>(equipment))
                            fertilizer->add_resource(fertilizer_yield);
                        break;
                    }
                }
            }));
        if (removed > 0) {
            log(QString("Собрано погибших растений: %1. Получено удобрения: %2 ед.").arg(removed).arg(removed * 0.25, 0, 'f', 2));
            log_business_action(QString("Удаление погибших растений: %1; получено удобрения: %2 ед.").arg(removed).arg(removed * 0.25, 0, 'f', 2), "Агроном");
            refresh_all_views();
        }
    } catch (const Greenhouse_exception& e) {
        handle_exception(e, "Удаление мертвых растений");
    }
}

