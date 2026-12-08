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
#include <array>
#include <random>
#include <stdexcept>
#include <QStringList>
#include <QTextStream>

namespace {
QString equipment_type_label(const Equipment& equipment) {
    const std::string& type = equipment.get_type();
    if (type == "Lighting") return "Осветительная лампа";
    if (type == "Light_sensor") return "Датчик освещённости";
    if (type == "CO2_sensor") return "Датчик CO2";
    if (type == "Watering_equipment") return "Система полива";
    if (type == "Fertilizer_equipment") return "Система удобрений";
    return QString::fromStdString(type);
}

QString equipment_repairer_names(const Equipment& equipment) {
    QString names;
    for (const auto& repairer : equipment.get_repair_agronomists()) {
        if (!names.isEmpty()) names += ", ";
        names += QString::fromStdString(repairer);
    }
    return names;
}

QString equipment_sensor_text(const Equipment& equipment) {
    if (const auto* sensor = dynamic_cast<const Light_sensor*>(&equipment)) {
        return QString(" | Измерено: %1% ").arg(sensor->get_last_value(), 0, 'f', 1);
    }
    if (const auto* sensor = dynamic_cast<const CO2_sensor*>(&equipment)) {
        return QString(" | Измерено: %1 ppm").arg(sensor->get_last_value(), 0, 'f', 0);
    }
    return {};
}

QString equipment_status_text(const Equipment& equipment, bool repairing,
                              bool broken, const QString& repairers) {
    if (repairing) {
        const QString names = repairers.isEmpty() ? QString("исполнители не указаны") : repairers;
        return QString("РЕМОНТ: %1, осталось %2 ч").arg(names)
            .arg(equipment.get_repair_hours_left(), 0, 'f', 1);
    }
    if (broken) return "СЛОМАНО — требуется ремонт";
    return equipment.get_is_on() ? "ВКЛ" : "ВЫКЛ";
}

void style_equipment_item(QListWidgetItem& item, bool broken, bool repairing) {
    item.setSizeHint(QSize(item.sizeHint().width(), broken ? 66 : 38));
    if (broken && !repairing) {
        item.setBackground(QColor("#ffd6d6"));
        item.setForeground(QColor("#8b0000"));
        QFont font = item.font();
        font.setBold(true);
        item.setFont(font);
        item.setToolTip("Оборудование сломано. Выберите его и нажмите «Начать ремонт выбранного».");
    } else if (repairing) {
        item.setBackground(QColor("#fff1c2"));
        item.setForeground(QColor("#684900"));
        item.setToolTip("Агроном находится рядом с оборудованием и выполняет ремонт.");
    } else {
        item.setBackground(QColor("#e8f5e9"));
    }
}

void add_equipment_repair_row(MainWindowCore* window, QListWidget* list,
                              QListWidgetItem* item, const QString& row_text,
                              bool repairing, std::size_t equipment_index) {
    auto* row = make_parent_owned<QWidget>(list);
    auto* row_layout = make_parent_owned<QHBoxLayout>(row);
    row_layout->setContentsMargins(6, 2, 6, 2);
    auto* text_label = make_parent_owned<QLabel>(row_text, row);
    text_label->setWordWrap(true);
    text_label->setFont(QFont("Segoe UI", 10, QFont::DemiBold));
    text_label->setStyleSheet("color: #6b1010; background: transparent;");
    text_label->setMinimumHeight(28);
    auto* repair_button = make_parent_owned<QPushButton>(repairing ? "Добавить ремонтника" : "Починить", row);
    repair_button->setObjectName("repair_equipment_row_button");
    row_layout->addWidget(text_label, 1);
    row_layout->addWidget(repair_button);
    list->setItemWidget(item, row);
    QObject::connect(repair_button, &QPushButton::clicked, window, [window, list, equipment_index]() {
        list->setCurrentRow(static_cast<int>(equipment_index));
        QMetaObject::invokeMethod(window, "on_repair_equipment_clicked", Qt::DirectConnection);
    });
}
}

void MainWindowCore::refresh_all_views() {
    refresh_tree();
    refresh_storage_view();
    refresh_equipment_view();
    refresh_humans_view();
    refresh_schedule_view();
    if (state_.model.current_selected_bed_) state_.model.is_bed_light_on_ = state_.model.current_selected_bed_->get_lighting_on();
    state_.widgets.beds_widget_->set_bed(state_.model.current_selected_bed_, state_.model.is_bed_light_on_, state_.model.time_manager_.get_total_hours());
    refresh_plant_catalog_view();
    if (state_.widgets.environment_indicators_) {
        const Bed* bed = state_.model.current_selected_bed_;
        double light_intensity = 0.0;
        double moisture = 0.0;
        double soil_ph = 0.0;
        double co2_level = 0.0;
        if (bed != nullptr) {
            if (bed->get_lighting_on()) light_intensity = bed->get_light_intensity();
            moisture = bed->get_moisture();
            soil_ph = bed->get_soil_ph();
            co2_level = bed->get_co2_level();
        }
        state_.widgets.environment_indicators_->set_values(
            light_intensity, moisture, soil_ph, co2_level);
    }
    schedule_auto_save();
}

void MainWindowCore::refresh_plant_catalog_view() {
if (state_.widgets.plant_catalog_widget_) {
    if (state_.widgets.plant_collect_button_) state_.widgets.plant_collect_button_->setEnabled(false);
    if (state_.widgets.plant_remove_button_) state_.widgets.plant_remove_button_->setEnabled(false);
    const int previous_row = state_.widgets.plant_catalog_widget_->currentRow();
    state_.widgets.plant_catalog_widget_->clear();
    if (state_.model.greenhouse_) {
        for (std::size_t bi = 0; bi < state_.model.greenhouse_->get_bed_count(); ++bi) {
            const Bed* bed = state_.model.greenhouse_->get_bed(bi);
            for (std::size_t pi = 0; bed && pi < bed->get_plant_count(); ++pi) {
                const Plant* plant = bed->get_plant(pi);
                if (!plant) continue;
                QString state;
                if (plant->get_is_dead()) state = "сгнило";
                else if (plant->get_is_mature()) state = "взрослое растение — можно собрать";
                else {
                    const double left = plant->get_hours_until_mature();
                    state = QString("до созревания %1 ч.").arg(static_cast<int>(std::ceil(left)));
                }
                auto* item = make_parent_owned<QListWidgetItem>(QString("Грядка %1 — %2 (%3)")
                    .arg(bi + 1).arg(QString::fromStdString(plant->get_type()), state), state_.widgets.plant_catalog_widget_);
                item->setData(Qt::UserRole, static_cast<int>(bi));
                item->setData(Qt::UserRole + 1, static_cast<int>(pi));
            }
        }
    }
    if (state_.widgets.plant_catalog_widget_->count() > 0)
        state_.widgets.plant_catalog_widget_->setCurrentRow(std::clamp(previous_row, 0, state_.widgets.plant_catalog_widget_->count() - 1));
    else {
        if (state_.widgets.plant_details_label_) state_.widgets.plant_details_label_->setText("<h2>Карточка растения</h2><p>В теплице пока нет растений.</p>");
        if (state_.widgets.plant_visual_label_) { state_.widgets.plant_visual_label_->setPixmap(QPixmap()); state_.widgets.plant_visual_label_->setText("Нет растений"); }
        if (state_.widgets.plant_collect_button_) state_.widgets.plant_collect_button_->setEnabled(false);
        if (state_.widgets.plant_remove_button_) state_.widgets.plant_remove_button_->setEnabled(false);
    }
}
}

void MainWindowCore::refresh_tree() {
    state_.widgets.tree_widget_->clear();
    auto* root = make_parent_owned<QTreeWidgetItem>(state_.widgets.tree_widget_);
    root->setText(0, "Теплица — нажмите, чтобы раскрыть список грядок");
    root->setData(0, Qt::UserRole + 10, QString("greenhouse"));
    for (std::size_t i = 0; i < state_.model.greenhouse_->get_bed_count(); ++i) {
        auto* bed_item = make_parent_owned<QTreeWidgetItem>(root);
        const Bed* bed = state_.model.greenhouse_->get_bed(i);
        QMap<QString, int> crop_counts;
        for (std::size_t j = 0; j < bed->get_plant_count(); ++j) {
            const Plant* plant = bed->get_plant(j);
            if (plant) ++crop_counts[QString::fromStdString(plant->get_type())];
        }
        bed_item->setText(0, QString("Грядка %1 — %2 растений").arg(i + 1).arg(bed->get_plant_count()));
        bed_item->setData(0, Qt::UserRole, static_cast<int>(i));
        bed_item->setData(0, Qt::UserRole + 10, QString("bed"));
        for (auto it = crop_counts.cbegin(); it != crop_counts.cend(); ++it) {
            auto* p_item = make_parent_owned<QTreeWidgetItem>(bed_item);
            p_item->setText(0, QString("%1 — %2 шт.").arg(it.key()).arg(it.value()));
        }
    }
    state_.widgets.tree_widget_->expandItem(root);
}

void MainWindowCore::refresh_storage_view() {
    state_.widgets.storage_list_widget_->clear();
    state_.widgets.storage_capacity_label_->setText(QString("Склад: %1 / %2 кг")
        .arg(state_.model.storage_.get_current_load()).arg(state_.model.storage_.get_capacity()));
    for (const auto& [crop, amount] : state_.model.storage_.get_contents()) { // structured binding
        state_.widgets.storage_list_widget_->addItem(QString("%1: %2 кг")
            .arg(QString::fromStdString(crop)).arg(amount));
    }
}

void MainWindowCore::refresh_equipment_view() {
    state_.widgets.equipment_list_widget_->clear();
    for (std::size_t index = 0; index < state_.model.greenhouse_->get_equipment_count(); ++index) {
        const Equipment* equipment = state_.model.greenhouse_->get_equipment(index);
        if (equipment == nullptr) continue;
        const bool repairing = equipment->get_repair_in_progress();
        const bool broken = equipment->get_is_broken();
        const QString repairers = equipment_repairer_names(*equipment);
        QString row_text = QString("%1 (%2) | Износ: %3% | %4%5")
            .arg(QString::fromStdString(equipment->get_name()))
            .arg(equipment_type_label(*equipment))
            .arg(equipment->get_wear_level())
            .arg(equipment_status_text(*equipment, repairing, broken, repairers))
            .arg(equipment_sensor_text(*equipment));
        if (repairing) row_text += QString("\nРемонтники: %1").arg(repairers);

        auto* item = make_parent_owned<QListWidgetItem>(row_text, state_.widgets.equipment_list_widget_);
        style_equipment_item(*item, broken, repairing);
        if (broken) {
            add_equipment_repair_row(this, state_.widgets.equipment_list_widget_,
                                     item, row_text, repairing, index);
        }
    }
    schedule_auto_save();
}

void MainWindowCore::refresh_humans_view() {
    state_.widgets.humans_list_widget_->clear();
    for (std::size_t i = 0; i < state_.model.humans_.size(); ++i) {
        const Human* h = state_.model.humans_[i].get();
        if (!h) continue;
        const QString role = h->get_role() == "Operator" ? "Оператор" : "Агроном";
        const QString gender = h->get_gender() == "M" ? "мужской" : "женский";
        const QString label_text = QString("%1 (%2) | Пол: %3")
            .arg(QString::fromStdString(h->get_full_name())).arg(role).arg(gender);
        auto* item = make_parent_owned<QListWidgetItem>(state_.widgets.humans_list_widget_);
        item->setSizeHint(QSize(260, 42));
        auto* row = make_parent_owned<QWidget>(state_.widgets.humans_list_widget_);
        auto* layout = make_parent_owned<QHBoxLayout>(row);
        layout->setContentsMargins(6, 2, 6, 2);
        auto* label = make_parent_owned<QLabel>(label_text, row);
        auto* edit_button = make_parent_owned<QPushButton>("Изменить", row);
        layout->addWidget(label, 1);
        layout->addWidget(edit_button);
        state_.widgets.humans_list_widget_->setItemWidget(item, row);
        connect(edit_button, &QPushButton::clicked, this, [this, i]() {
            QMetaObject::invokeMethod(this, "on_edit_human_clicked", Qt::DirectConnection,
                                      Q_ARG(int, static_cast<int>(i)));
        });
    }
}

void MainWindowCore::refresh_schedule_view() {
    if (!state_.widgets.schedule_table_widget_) return;
    state_.widgets.schedule_table_widget_->setRowCount(static_cast<int>(state_.model.schedule_.get_operation_count()));
    for (std::size_t i = 0; i < state_.model.schedule_.get_operation_count(); ++i) {
        const auto* auto_op = dynamic_cast<const Auto_operation*>(state_.model.schedule_.get_operation(i));
        if (!auto_op) continue;
        const int bed_index = auto_op->get_bed_index();
        const int equipment_index = auto_op->get_equipment_index();
        const QString bed_text = bed_index >= 0 ? QString("Грядка %1").arg(bed_index + 1) : "—";
        QString equipment_text = "Без привязки";
        if (equipment_index >= 0 && static_cast<std::size_t>(equipment_index) < state_.model.greenhouse_->get_equipment_count())
            equipment_text = QString::fromStdString(state_.model.greenhouse_->get_equipment(static_cast<std::size_t>(equipment_index))->get_name());
        QString type = QString::fromStdString(auto_op->get_operation_type());
        if (type == "Watering") type = "Автополив";
        else if (type == "Fertilizer") type = "Автоудобрение";
        else if (type == "LightingOn") type = "Включение света";
        else if (type == "LightingOff") type = "Выключение света";
        else if (type == "VentilationOn") type = "Включение вентиляции";
        else if (type == "VentilationOff") type = "Выключение вентиляции";
        const QString status = auto_op->is_first_execution_pending() ? "Ожидает первого запуска" : "Повторяется";
        const std::array<QString, 8> values{{
            QString::fromStdString(auto_op->get_name()), type, bed_text, equipment_text,
            QString::number(auto_op->get_first_run_delay(), 'f', 2),
            QString::number(auto_op->get_interval(), 'f', 2),
            QString::number(auto_op->get_priority_level()), status
        }};
        for (std::size_t column = 0; column < values.size(); ++column) {
            state_.widgets.schedule_table_widget_->setItem(
                static_cast<int>(i), static_cast<int>(column),
                make_parent_owned<QTableWidgetItem>(values[column]));
        }
    }
}

void MainWindowCore::handle_tree_item_clicked(QTreeWidgetItem *item, int column) {
    Q_UNUSED(column)
    if (!item || !state_.model.greenhouse_) return;
    const QString kind = item->data(0, Qt::UserRole + 10).toString();
    if (kind == "greenhouse") {
        item->setExpanded(!item->isExpanded());
        if (state_.model.greenhouse_->get_bed_count() > 0) {
            state_.model.current_selected_bed_ = state_.model.greenhouse_->get_bed(0);
            state_.model.is_bed_light_on_ = state_.model.current_selected_bed_->get_lighting_on();
            state_.widgets.beds_widget_->set_bed(state_.model.current_selected_bed_, state_.model.is_bed_light_on_, state_.model.time_manager_.get_total_hours());
            state_.widgets.tab_widget_->setCurrentWidget(state_.widgets.beds_widget_);
        }
        return;
    }
    const int bed_index = item->data(0, Qt::UserRole).toInt();
    if (bed_index < 0 || static_cast<std::size_t>(bed_index) >= state_.model.greenhouse_->get_bed_count()) return;
    state_.model.current_selected_bed_ = state_.model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
    state_.model.is_bed_light_on_ = state_.model.current_selected_bed_->get_lighting_on();
    state_.widgets.beds_widget_->set_bed(state_.model.current_selected_bed_, state_.model.is_bed_light_on_, state_.model.time_manager_.get_total_hours());
    state_.widgets.tab_widget_->setCurrentWidget(state_.widgets.beds_widget_);
    if (kind == "plant") {
        const int plant_index = item->data(0, Qt::UserRole + 1).toInt();
        if (plant_index < 0 || static_cast<std::size_t>(plant_index) >= state_.model.current_selected_bed_->get_plant_count()) return;
        const Plant* plant = state_.model.current_selected_bed_->get_plant(static_cast<std::size_t>(plant_index));
        if (!plant) return;
        QMessageBox::information(this, "Вид и характеристики растения",
            QString("Вид: %1\nСтадия: %2\nЗдоровье: %3%\nВысота: %4 м\nПлощадь: %5 м²\nПотребность в воде: %6\nТемпература: %7 °C\nВлажность: %8%\nОсвещённость: %9%\npH: %10\nCO₂: %11 ppm")
                .arg(QString::fromStdString(plant->get_type()))
                .arg(QString::fromStdString(growth_stage_to_string(plant->get_stage())))
                .arg(plant->get_current_health(), 0, 'f', 1).arg(plant->get_height(), 0, 'f', 2)
                .arg(plant->get_occupied_area(), 0, 'f', 2).arg(plant->get_water_requirement(), 0, 'f', 2)
                .arg(plant->get_optimal_temperature(), 0, 'f', 1).arg(plant->get_optimal_humidity(), 0, 'f', 1)
                .arg(plant->get_optimal_light_intensity(), 0, 'f', 1).arg(plant->get_optimal_ph(), 0, 'f', 1)
                .arg(plant->get_optimal_co2(), 0, 'f', 0));
    }
}


void MainWindow::on_tree_item_clicked(QTreeWidgetItem* item, int column) {
    handle_tree_item_clicked(item, column);
}


void MainWindowCore::handle_plant_context_action(int plant_index, const QString& action) {
    Bed* bed = state_.model.current_selected_bed_;
    if (bed == nullptr || plant_index < 0 ||
        static_cast<std::size_t>(plant_index) >= bed->get_plant_count()) return;
    Plant* plant = bed->get_plant(static_cast<std::size_t>(plant_index));
    if (plant == nullptr) return;

    if (action == "requirements" || action == "info" ||
        action == "remove_rotten" || action == "collect") {
        handle_plant_lifecycle_action(plant_index, *plant, action);
        return;
    }
    handle_plant_care_action(*plant, action);
}

void MainWindowCore::handle_plant_lifecycle_action(int plant_index, Plant& plant,
                                                    const QString& action) {
    if (action == "requirements") {
        QDialog dialog(this);
        dialog.setWindowTitle("Требования отдельного растения");
        auto* form = make_parent_owned<QFormLayout>(&dialog);
        auto* temperature = make_parent_owned<QDoubleSpinBox>(&dialog);
        temperature->setRange(-20.0, 80.0);
        temperature->setDecimals(1);
        temperature->setValue(plant.get_optimal_temperature());
        auto* humidity = make_parent_owned<QDoubleSpinBox>(&dialog);
        humidity->setRange(0.0, 100.0);
        humidity->setDecimals(1);
        humidity->setValue(plant.get_optimal_humidity());
        auto* light = make_parent_owned<QDoubleSpinBox>(&dialog);
        light->setRange(0.0, 100.0);
        light->setDecimals(1);
        light->setValue(plant.get_optimal_light_intensity());
        auto* ph = make_parent_owned<QDoubleSpinBox>(&dialog);
        ph->setRange(0.0, 14.0);
        ph->setDecimals(1);
        ph->setValue(plant.get_optimal_ph());
        auto* co2 = make_parent_owned<QDoubleSpinBox>(&dialog);
        co2->setRange(0.0, 10000.0);
        co2->setDecimals(0);
        co2->setValue(plant.get_optimal_co2());
        form->addRow("Оптимальная температура (°C):", temperature);
        form->addRow("Оптимальная влажность (%):", humidity);
        form->addRow("Оптимальная освещённость (%):", light);
        form->addRow("Оптимальный pH:", ph);
        form->addRow("Оптимальный CO₂ (ppm):", co2);
        auto* buttons = make_parent_owned<QDialogButtonBox>(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return;
        plant.set_optimal_temperature(temperature->value());
        plant.set_optimal_humidity(humidity->value());
        plant.set_optimal_light_intensity(light->value());
        plant.set_optimal_ph(ph->value());
        plant.set_optimal_co2(co2->value());
        refresh_all_views();
        save_current_data(false);
        return;
    }

    if (action == "info") {
        QMessageBox::information(this, "Характеристики растения",
            QString("Культура: %1\nСтадия: %2\nЗдоровье: %3%\nВысота: %4 м\nПлощадь: %5 м²\nВода: %6")
                .arg(QString::fromStdString(plant.get_type()))
                .arg(QString::fromStdString(growth_stage_to_string(plant.get_stage())))
                .arg(plant.get_current_health(), 0, 'f', 1).arg(plant.get_height(), 0, 'f', 2)
                .arg(plant.get_occupied_area(), 0, 'f', 2).arg(plant.get_water_requirement(), 0, 'f', 2));
        return;
    }

    if (action == "remove_rotten") {
        if (!plant.get_is_dead()) {
            QMessageBox::information(this, "Удаление сгнившего растения", "Это растение ещё не погибло.");
            return;
        }
        const QString plant_type = QString::fromStdString(plant.get_type());
        state_.model.current_selected_bed_->remove_plant(static_cast<std::size_t>(plant_index));
        log("Сгнившее растение удалено с грядки.");
        log_business_action("Удалено сгнившее растение «" + plant_type + "»");
        refresh_all_views();
        return;
    }

    if (action == "collect") {
        if (!plant.get_is_mature() || plant.get_is_dead()) {
            QMessageBox::information(this, "Сбор урожая", "Растение ещё не готово к сбору.");
            return;
        }
        const QString plant_type = QString::fromStdString(plant.get_type());
        try {
            Bed_care_service{}.collect_plant(*state_.model.current_selected_bed_,
                static_cast<std::size_t>(plant_index), state_.model.storage_, 1.5,
                [](Plant*) { /* The owning view refreshes after collection. */ });
            log("Растение собрано и отправлено на склад.");
            log_business_action("Сбор отдельного растения «" + plant_type + "»");
            refresh_all_views();
            save_current_data(false);
        } catch (const Greenhouse_exception& error) {
            handle_exception(error, "Сбор урожая");
        } catch (const std::filesystem::filesystem_error& error) {
            handle_exception(error, "Сбор урожая: ошибка пути");
        }
    }
}

void MainWindowCore::handle_plant_care_action(Plant& plant, const QString& action) {
    Bed* bed = state_.model.current_selected_bed_;
    if (bed == nullptr || (action != "water" && action != "fertilize")) return;
    if (bed->get_agronomist_name().empty()) {
        QMessageBox::warning(this, "Не назначен агроном", "Назначьте агронома этой грядке.");
        return;
    }
    if (is_agronomist_repairing(bed->get_agronomist_name())) {
        QMessageBox::warning(this, "Агроном занят", "Ответственный агроном занят ремонтом оборудования.");
        return;
    }
    if (action == "water" && bed->get_moisture() >= 100.0) {
        QMessageBox::information(this, "Полив заблокирован",
            "Эта функция заблокирована, т.к. несет вред растениям.");
        return;
    }
    try {
        const QString plant_type = QString::fromStdString(plant.get_type());
        if (action == "water") {
            Bed_care_service{}.water_plant(*bed, plant, 10.0);
            log("Агроном " + QString::fromStdString(bed->get_agronomist_name()) + " полил растение.");
            log_business_action("Полив отдельного растения «" + plant_type + "»", "Агроном");
        } else {
            Bed_care_service{}.fertilize_plant(*bed, plant, 10.0, 5.0);
            log("Растение удобрено ответственным агрономом.");
            log_business_action("Удобрение отдельного растения «" + plant_type + "»", "Агроном");
        }
        refresh_all_views();
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Операция с растением");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Операция с растением: ошибка пути");
    }
}


void MainWindow::on_plant_context_action(int plant_index, const QString& action) {
    handle_plant_context_action(plant_index, action);
}


namespace {
void execute_watering_operation(Bed& bed, Equipment* equipment, double effect) {
    if (equipment != nullptr) {
        auto* watering = dynamic_cast<Watering_equipment*>(equipment);
        if (watering == nullptr) {
            throw Invalid_argument_exception("schedule_operation", "Оборудование не является системой полива.");
        }
        watering->turn_on();
        watering->water(watering->get_resource_consumption());
    }
    bed.set_moisture(std::min(100.0, bed.get_moisture() + effect));
}

void execute_fertilizer_operation(Bed& bed, Equipment* equipment, double effect) {
    if (equipment != nullptr) {
        auto* fertilizer = dynamic_cast<Fertilizer_equipment*>(equipment);
        if (fertilizer == nullptr) {
            throw Invalid_argument_exception("schedule_operation", "Оборудование не является системой удобрения.");
        }
        fertilizer->turn_on();
        fertilizer->fertilize(fertilizer->get_resource_consumption());
    }
    Bed_care_service{}.fertilize_bed(bed, 0.1);
    for (std::size_t index = 0; index < bed.get_plant_count(); ++index) {
        Plant* plant = bed.get_plant(index);
        if (plant != nullptr && !plant->get_is_dead() && !plant->get_is_mature()) {
            plant->accelerate_growth(std::max(0.0, effect));
        }
    }
}

void execute_ventilation_operation(Equipment* equipment, const QString& type) {
    if (equipment == nullptr) {
        throw Invalid_argument_exception("schedule_operation", "Для автооперации вентиляции выберите вентиляционную установку.");
    }
    auto* ventilation = dynamic_cast<Ventilation_equipment*>(equipment);
    if (ventilation == nullptr) {
        throw Invalid_argument_exception("schedule_operation", "Выбрано несовместимое оборудование для вентиляции.");
    }
    if (type == "VentilationOn") ventilation->turn_on();
    else ventilation->turn_off();
}

void execute_lighting_operation(Bed& bed, Equipment* equipment,
                                const QString& type, MainWindowState& state) {
    const bool turn_on = type == "LightingOn";
    if (equipment != nullptr) {
        auto* lighting = dynamic_cast<Lighting*>(equipment);
        if (lighting == nullptr) {
            throw Invalid_argument_exception("schedule_operation", "Оборудование не является осветительной лампой.");
        }
        if (turn_on) lighting->turn_on();
        else lighting->turn_off();
    }
    bed.set_lighting_on(turn_on);
    if (state.model.current_selected_bed_ == &bed) state.model.is_bed_light_on_ = turn_on;
}
}

std::function<void()> MainWindowCore::build_schedule_action(const QString& type, const QString& name,
        int bed_index, int equipment_index, double effect, double energy_cost) {
    return [this, type, name, bed_index, equipment_index, effect, energy_cost]() {
        execute_schedule_action(type, name, bed_index, equipment_index, effect, energy_cost);
    };
}

void MainWindowCore::execute_schedule_action(const QString& type, const QString& name,
        int bed_index, int equipment_index, double effect, double energy_cost) {
    Equipment* equipment = nullptr;
    try {
        if (bed_index < 0 || static_cast<std::size_t>(bed_index) >= state_.model.greenhouse_->get_bed_count()) {
            throw Invalid_argument_exception("schedule_operation", "Целевая грядка больше не существует.");
        }
        Bed* bed = state_.model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
        if (equipment_index >= 0 &&
            static_cast<std::size_t>(equipment_index) < state_.model.greenhouse_->get_equipment_count()) {
            equipment = state_.model.greenhouse_->get_equipment(static_cast<std::size_t>(equipment_index));
        }
        if (type == "Watering" &&
            (!std::isfinite(effect) || effect < 0.0 || bed->get_moisture() >= 100.0)) {
            throw Invalid_argument_exception("schedule_operation", "Эта функция заблокирована, т.к. несет вред растениям.");
        }
        state_.model.greenhouse_->consume_energy(energy_cost);
        if (type == "Watering") {
            execute_watering_operation(*bed, equipment, effect);
        } else if (type == "Fertilizer") {
            execute_fertilizer_operation(*bed, equipment, effect);
        } else if (type == "VentilationOn" || type == "VentilationOff") {
            execute_ventilation_operation(equipment, type);
        } else {
            execute_lighting_operation(*bed, equipment, type, state_);
        }
        log(QString("Автооперация '%1' выполнена.").arg(name));
        if (state_.model.act_log_) {
            state_.model.act_log_->log_action("Автоматизация",
                state_.model.current_operator_name_.toUtf8().toStdString(),
                "Выполнена операция: " + name.toUtf8().toStdString());
        }
        refresh_equipment_view();
        refresh_all_views();
    } catch (const Greenhouse_exception& error) {
        if (equipment != nullptr) equipment->set_is_on(false);
        log(QString("Не удалось выполнить автооперацию '%1': %2")
            .arg(name, QString::fromUtf8(error.what())));
    }
}
