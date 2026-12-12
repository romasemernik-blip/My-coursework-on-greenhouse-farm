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
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Solar_panel.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Soil_conditioner_equipment.h"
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
#include <QSize>
#include <QBrush>
#include <QIcon>
#include <QHeaderView>
#include <QSizePolicy>
#include <QProgressBar>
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
    if (type == "Ventilation_equipment") return "Вентиляция";
    if (type == "Sensor") return "Датчик контроля среды";
    if (type == "Light_sensor") return "Датчик освещённости";
    if (type == "CO2_sensor") return "Датчик CO2";
    if (type == "Solar_panel") return "Солнечная панель";
    if (type == "Watering_equipment") return "Система полива";
    if (type == "Fertilizer_equipment") return "Система удобрений";
    if (type == "Soil_conditioner_equipment") return "Регулятор кислотности";
    return QString::fromStdString(type);
}

QString equipment_category_label(const Equipment& equipment) {
    const std::string type = equipment.get_type();
    if (type == "Light_sensor" || type == "CO2_sensor" || type == "Sensor") return "ДАТЧИКИ";
    if (type == "Lighting" || type == "Solar_panel") return "ОСВЕЩЕНИЕ И ЭНЕРГИЯ";
    if (type == "Ventilation_equipment" || type == "Soil_conditioner_equipment") return "МИКРОКЛИМАТ И ПОЧВА";
    if (type == "Watering_equipment" || type == "Fertilizer_equipment") return "УХОД ЗА ГРЯДКАМИ";
    return "ОБОРУДОВАНИЕ";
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
    item.setSizeHint(QSize(760, broken ? 140 : 128));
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

void add_equipment_control_row(MainWindowCore* window, QListWidget* list,
                               QListWidgetItem* item, const QString& row_text,
                               bool repairable, bool repairing, bool toggleable,
                               bool is_on, std::size_t equipment_index) {
    auto* row = make_parent_owned<QWidget>(list);
    row->setMinimumWidth(820);
    row->setMinimumHeight(116);
    row->setStyleSheet(repairing ? "background:#fff3cf;border-radius:8px;" :
        (repairable ? "background:#ffe9e5;border-radius:8px;" : "background:#f1f7f1;border-radius:8px;"));
    auto* root = make_parent_owned<QVBoxLayout>(row);
    root->setContentsMargins(10, 7, 10, 7);
    root->setSpacing(5);
    auto* label = make_parent_owned<QLabel>(row_text, row);
    label->setWordWrap(true);
    label->setMinimumWidth(440);
    label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    label->setFont(QFont("Segoe UI", 10, QFont::DemiBold));
    label->setStyleSheet("color:#314a36;background:transparent;padding:3px;");
    auto* controls = make_parent_owned<QHBoxLayout>();
    auto* wear_label = make_parent_owned<QLabel>("Износ", row);
    auto* wear_bar = make_parent_owned<QProgressBar>(row);
    wear_bar->setRange(0, 100);
    wear_bar->setValue(item->data(Qt::UserRole + 2).toInt());
    wear_bar->setMinimumWidth(280);
    wear_bar->setMaximumHeight(20);
    wear_bar->setTextVisible(true);
    wear_bar->setFormat("%p%");
    controls->addWidget(wear_label);
    controls->addWidget(wear_bar, 1);
    if (repairable) {
        auto* repair_button = make_parent_owned<QPushButton>(repairing ? "Добавить ремонтника" : "Починить", row);
        repair_button->setObjectName("repair_equipment_row_button");
        repair_button->setMinimumWidth(repairing ? 160 : 112);
        repair_button->setMinimumHeight(34);
        controls->addWidget(repair_button);
        QObject::connect(repair_button, &QPushButton::clicked, window, [window, list, equipment_index]() {
            list->setCurrentRow(static_cast<int>(equipment_index));
            QMetaObject::invokeMethod(window, "on_repair_equipment_clicked", Qt::DirectConnection);
        });
    }
    if (toggleable) {
        auto* toggle = make_parent_owned<QPushButton>(is_on ? "Выключить" : "Включить", row);
        toggle->setMinimumWidth(112);
        toggle->setMinimumHeight(34);
        toggle->setEnabled(!repairing && !item->text().contains("СЛОМАНО"));
        controls->addWidget(toggle);
        QObject::connect(toggle, &QPushButton::clicked, window, [window, list, equipment_index]() {
            list->setCurrentRow(static_cast<int>(equipment_index));
            QMetaObject::invokeMethod(window, "on_toggle_selected_equipment_clicked", Qt::DirectConnection);
        });
    }
    root->addWidget(label);
    root->addLayout(controls);
    list->setItemWidget(item, row);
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
                const QString type_name = QString::fromStdString(plant->get_type());
                const QString status_label = plant->get_is_dead() ? "НУЖНО УДАЛИТЬ" : (plant->get_is_mature() ? "ГОТОВО К СБОРУ" : "РАСТЁТ");
                const QString card_text = QString("%1\nГрядка %2 · растение %3\n%4\nЗдоровье: %5%")
                    .arg(type_name).arg(bi + 1).arg(pi + 1).arg(status_label)
                    .arg(plant->get_current_health(), 0, 'f', 0);
                auto* item = make_parent_owned<QListWidgetItem>(card_text, state_.widgets.plant_catalog_widget_);
                item->setData(Qt::UserRole, static_cast<int>(bi));
                item->setData(Qt::UserRole + 1, static_cast<int>(pi));
                item->setSizeHint(QSize(330, 92));
                item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
                QFont card_font = item->font();
                card_font.setPointSize(10);
                card_font.setWeight(QFont::DemiBold);
                item->setFont(card_font);
                item->setForeground(plant->get_is_dead() ? QBrush(QColor("#8b3c37")) :
                    (plant->get_is_mature() ? QBrush(QColor("#28653c")) : QBrush(QColor("#294d37"))));
                item->setToolTip(QString("%1\n%2\nЗдоровье: %3%")
                    .arg(type_name, state).arg(plant->get_current_health(), 0, 'f', 1));
                const QString visual_id = QString::fromStdString(plant->get_visual_id());
                QString image_path = QDir(state_.paths.current_save_folder_).filePath(
                    "visuals/plants/" + visual_id + "/" + visual_id + (plant->get_is_dead() ? "_died.jpg" : (plant->get_is_mature() ? "_adult.jpg" : "_begin.jpg")));
                if (!QFileInfo::exists(image_path)) image_path = QDir(QCoreApplication::applicationDirPath()).filePath(
                    "visuals/plants/" + visual_id + "/" + visual_id + (plant->get_is_dead() ? "_died.jpg" : (plant->get_is_mature() ? "_adult.jpg" : "_begin.jpg")));
                const QPixmap thumbnail(image_path);
                if (!thumbnail.isNull()) item->setIcon(QIcon(thumbnail.scaled(72, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
            }
        }
    }
    if (state_.widgets.plant_filter_) {
        const QString needle = state_.widgets.plant_filter_->text().trimmed();
        for (int i = 0; i < state_.widgets.plant_catalog_widget_->count(); ++i)
            state_.widgets.plant_catalog_widget_->item(i)->setHidden(!state_.widgets.plant_catalog_widget_->item(i)->text().contains(needle, Qt::CaseInsensitive));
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
    root->setText(0, "ТЕПЛИЦА");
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
    if (state_.widgets.greenhouse_summary_label_ && state_.model.greenhouse_) {
        std::size_t plant_count = 0, dead_count = 0, mature_count = 0;
        for (std::size_t bi = 0; bi < state_.model.greenhouse_->get_bed_count(); ++bi) {
            const Bed* bed = state_.model.greenhouse_->get_bed(bi);
            if (!bed) continue;
            for (std::size_t pi = 0; pi < bed->get_plant_count(); ++pi) {
                const Plant* plant = bed->get_plant(pi);
                if (!plant) continue;
                ++plant_count;
                if (plant->get_is_dead()) ++dead_count;
                if (plant->get_is_mature()) ++mature_count;
            }
        }
        state_.widgets.greenhouse_summary_label_->setText(
            QString("<h2>Структура теплицы</h2><p><b>%1</b></p><p>Размеры: %2 × %3 м · Общая площадь: %4 м²</p><p>Грядок: <b>%5</b> · Растений: <b>%6</b></p><p>Созрело для сбора: <b>%7</b> · Погибших: <b>%8</b></p><p>Занято грядками: %9 м² · Свободно: %10 м²</p><p>Дерево грядок и растений находится слева. Выберите грядку там, чтобы открыть её параметры во вкладке «Грядки».</p>")
            .arg(QString::fromStdString(state_.model.greenhouse_->get_name()))
            .arg(state_.model.greenhouse_->get_length()).arg(state_.model.greenhouse_->get_width())
            .arg(state_.model.greenhouse_->get_total_area())
            .arg(static_cast<qulonglong>(state_.model.greenhouse_->get_bed_count()))
            .arg(static_cast<qulonglong>(plant_count)).arg(static_cast<qulonglong>(mature_count))
            .arg(static_cast<qulonglong>(dead_count)).arg(state_.model.greenhouse_->get_used_area())
            .arg(state_.model.greenhouse_->get_free_area()));
    }
}

void MainWindowCore::refresh_storage_view() {
    state_.widgets.storage_list_widget_->clear();
    state_.widgets.storage_capacity_label_->setText(QString("Склад: %1 / %2 кг")
        .arg(state_.model.storage_.get_current_load()).arg(state_.model.storage_.get_capacity()));
    for (const auto& [crop, amount] : state_.model.storage_.get_contents()) { // structured binding
        state_.widgets.storage_list_widget_->addItem(QString("%1: %2 кг")
            .arg(QString::fromStdString(crop)).arg(amount));
    }
    for (auto& warehouse : state_.model.additional_warehouses_) {
        if (!warehouse.list || !warehouse.capacity_label) continue;
        warehouse.list->clear();
        warehouse.capacity_label->setText(QString("%1: %2 / %3 кг")
            .arg(warehouse.name).arg(warehouse.storage.get_current_load(), 0, 'f', 1)
            .arg(warehouse.storage.get_capacity(), 0, 'f', 1));
        for (const auto& [resource, amount] : warehouse.storage.get_contents())
            warehouse.list->addItem(QString("%1: %2 кг").arg(QString::fromStdString(resource)).arg(amount, 0, 'f', 2));
    }
    if (state_.widgets.procurement_list_widget_) {
        state_.widgets.procurement_list_widget_->clear();
        for (const auto& order : state_.runtime.procurement_orders_) {
            state_.widgets.procurement_list_widget_->addItem(QString("%1 · %2 кг · склад: %3 · %4 · %5")
                .arg(QString::fromStdString(order.resource)).arg(order.amount,0,'f',2)
                .arg(QString::fromStdString(order.destination_warehouse))
                .arg(QString::fromStdString(order.agronomist))
                .arg(order.waiting_for_space ? QString("ожидает места") : QString("%1 ч").arg(order.remaining_hours,0,'f',1)));
        }
        if (state_.runtime.procurement_orders_.empty())
            state_.widgets.procurement_list_widget_->addItem("Активных заказов нет");
        if (state_.widgets.orders_filter_) {
            const QString needle = state_.widgets.orders_filter_->text().trimmed();
            for (int i = 0; i < state_.widgets.procurement_list_widget_->count(); ++i)
                state_.widgets.procurement_list_widget_->item(i)->setHidden(!state_.widgets.procurement_list_widget_->item(i)->text().contains(needle, Qt::CaseInsensitive));
        }
    }
    if (state_.widgets.storage_filter_) {
        const QString needle = state_.widgets.storage_filter_->text().trimmed();
        for (int i = 0; i < state_.widgets.storage_list_widget_->count(); ++i)
            state_.widgets.storage_list_widget_->item(i)->setHidden(!state_.widgets.storage_list_widget_->item(i)->text().contains(needle, Qt::CaseInsensitive));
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
        QString row_text = QString("[%1] %2 (%3) | Износ: %4% | Запчасти для ремонта: %7 кг | %5%6")
            .arg(equipment_category_label(*equipment))
            .arg(QString::fromStdString(equipment->get_name()))
            .arg(equipment_type_label(*equipment))
            .arg(equipment->get_wear_level(), 0, 'f', 1)
            .arg(equipment_status_text(*equipment, repairing, broken, repairers))
            .arg(equipment_sensor_text(*equipment))
            .arg(equipment->get_required_spare_parts(), 0, 'f', 2);
        if (const auto* panel = dynamic_cast<const Solar_panel*>(equipment)) {
            row_text += QString("\nВыработка: %1 ед. энергии/ч%2")
                .arg(panel->get_generation_rate(), 0, 'f', 1)
                .arg(panel->get_is_on() ? " | Генерация включена" : " | Выключена");
        }
        if (dynamic_cast<const Soil_conditioner_equipment*>(equipment)) {
            row_text += equipment->get_is_on()
                ? "\nСостояние регулятора кислотности: ВКЛЮЧЁН"
                : "\nСостояние регулятора кислотности: ВЫКЛЮЧЕН";
        }
        if (equipment->get_type() == "Lighting") {
            row_text += equipment->get_is_on()
                ? "\nСостояние освещения: ВКЛЮЧЕНО"
                : "\nСостояние освещения: ВЫКЛЮЧЕНО";
        }
        if (!broken && !repairing && equipment->get_wear_level() >= 10.0)
            row_text += "\nДоступен плановый ремонт (износ не менее 10%)";
        if (repairing) row_text += QString("\nРемонтники: %1").arg(repairers);

        const bool repairable = broken || equipment->get_wear_level() >= 10.0;
        auto* item = make_parent_owned<QListWidgetItem>(row_text, state_.widgets.equipment_list_widget_);
        item->setData(Qt::UserRole + 2, static_cast<int>(std::clamp(equipment->get_wear_level(), 0.0, 100.0)));
        item->setSizeHint(QSize(760, repairable ? 126 : 100));
        style_equipment_item(*item, broken, repairing);
        const bool toggleable = equipment->get_type() == "Lighting" ||
            equipment->get_type() == "Solar_panel" ||
            equipment->get_type() == "Soil_conditioner_equipment" ||
            equipment->get_type() == "Sensor" || equipment->get_type() == "Light_sensor" ||
            equipment->get_type() == "CO2_sensor";
        add_equipment_control_row(this, state_.widgets.equipment_list_widget_, item,
            row_text, repairable, repairing, toggleable, equipment->get_is_on(), index);
    }
    if (state_.widgets.equipment_filter_) {
        const QString needle = state_.widgets.equipment_filter_->text().trimmed();
        for (int i = 0; i < state_.widgets.equipment_list_widget_->count(); ++i)
            state_.widgets.equipment_list_widget_->item(i)->setHidden(!state_.widgets.equipment_list_widget_->item(i)->text().contains(needle, Qt::CaseInsensitive));
    }
    schedule_auto_save();
}

void MainWindowCore::refresh_humans_view() {
    auto* operators = state_.widgets.operators_table_widget_;
    auto* agronomists = state_.widgets.agronomists_table_widget_;
    if (!operators || !agronomists) return;
    operators->setRowCount(0);
    agronomists->setRowCount(0);
    bool current_user_is_admin = false;
    for (const auto& candidate : state_.model.humans_) {
        if (candidate && QString::fromStdString(candidate->get_full_name()) == state_.model.current_operator_name_) {
            const auto* op = dynamic_cast<const Operator*>(candidate.get());
            current_user_is_admin = op && op->get_access_level() >= 5;
            break;
        }
    }
    const int current_year = QDate::currentDate().year();
    for (std::size_t i = 0; i < state_.model.humans_.size(); ++i) {
        const Human* h = state_.model.humans_[i].get();
        if (!h) continue;
        const QString full_name = QString::fromStdString(h->get_full_name());
        const bool is_operator = h->get_role() == "Operator";
        QTableWidget* table = is_operator ? operators : agronomists;
        const int row = table->rowCount();
        table->insertRow(row);
        auto* name_item = make_parent_owned<QTableWidgetItem>(full_name);
        name_item->setData(Qt::UserRole, static_cast<int>(i));
        table->setItem(row, 0, name_item);
        if (is_operator) {
            const auto* op = dynamic_cast<const Operator*>(h);
            table->setItem(row, 1, make_parent_owned<QTableWidgetItem>(
                op ? QString::number(op->get_access_level()) : QString("—")));
        } else {
            const int age = std::max(0, current_year - static_cast<int>(h->get_birth_date()));
            const auto* agr = dynamic_cast<const Agronomist*>(h);
            const int experience = agr ? agr->get_experience_years() : 0;
            const int start_year = agr ? agr->get_start_year() : 0;
            QString status = "Доступен";
            const int rest = agronomist_rest_seconds(h->get_full_name());
            if (rest > 0) status = QString("Отдых %1:%2").arg(rest/60,2,10,QChar('0')).arg(rest%60,2,10,QChar('0'));
            else {
                bool on_procurement = false;
                for (const auto& order : state_.runtime.procurement_orders_)
                    if (order.agronomist == h->get_full_name()) { status = order.waiting_for_space ? "Приёмка: нет места" : "Закупка / приёмка"; on_procurement = true; break; }
                if (!on_procurement && is_agronomist_repairing(h->get_full_name())) status = "Занят";
            }
            table->setItem(row, 1, make_parent_owned<QTableWidgetItem>(QString::number(age)));
            table->setItem(row, 2, make_parent_owned<QTableWidgetItem>(QString("%1 лет").arg(experience)));
            table->setItem(row, 3, make_parent_owned<QTableWidgetItem>(start_year ? QString::number(start_year) : "—"));
            table->setItem(row, 4, make_parent_owned<QTableWidgetItem>(status));
            table->setRowHeight(row, 48);
        }
        auto* actions = make_parent_owned<QWidget>(table);
        auto* action_layout = make_parent_owned<QHBoxLayout>(actions);
        action_layout->setContentsMargins(3, 2, 3, 2);
        action_layout->setSpacing(4);
        auto* edit_button = make_parent_owned<QPushButton>("Изменить", actions);
        edit_button->setMinimumWidth(96);
        edit_button->setMaximumWidth(108);
        edit_button->setMinimumHeight(30);
        auto* remove_button = make_parent_owned<QPushButton>("Удалить", actions);
        remove_button->setMinimumWidth(82);
        remove_button->setMaximumWidth(92);
        remove_button->setMinimumHeight(30);
        remove_button->setVisible(current_user_is_admin && full_name != state_.model.current_operator_name_);
        action_layout->addWidget(edit_button);
        action_layout->addWidget(remove_button);
        table->setCellWidget(row, is_operator ? 2 : 5, actions);
        table->setColumnWidth(is_operator ? 2 : 5, 235);
        connect(edit_button, &QPushButton::clicked, this, [this, i]() {
            QMetaObject::invokeMethod(this, "on_edit_human_clicked", Qt::DirectConnection,
                                      Q_ARG(int, static_cast<int>(i)));
        });
        connect(remove_button, &QPushButton::clicked, this, [this, i]() {
            QMetaObject::invokeMethod(this, "on_remove_human_clicked", Qt::DirectConnection,
                                      Q_ARG(int, static_cast<int>(i)));
        });
        table->setRowHeight(row, 46);
        if (is_operator) operators->setRowHeight(row, 46);
    }
    auto install_expand_behavior = [](QTableWidget* table) {
        QObject::disconnect(table, &QTableWidget::cellClicked, nullptr, nullptr);
        QObject::connect(table, &QTableWidget::cellClicked, table, [table](int row, int) {
            const int compact_height = 46;
            const int expanded_height = 92;
            table->setRowHeight(row, table->rowHeight(row) > compact_height ? compact_height : expanded_height);
        });
        for (int row = 0; row < table->rowCount(); ++row)
            for (int column = 0; column < table->columnCount(); ++column)
                if (auto* cell = table->item(row, column)) cell->setToolTip(cell->text());
    };
    install_expand_behavior(operators);
    install_expand_behavior(agronomists);
    operators->setAlternatingRowColors(true);
    agronomists->setAlternatingRowColors(true);
    agronomists->setMinimumHeight(260);
    operators->setStyleSheet("QTableWidget { background: #fbfdfb; alternate-background-color: #edf4ee; gridline-color: #dce7de; border: 1px solid #d5e2d7; border-radius: 8px; } QHeaderView::section { background: #e4eee5; color: #294d37; font-weight: 700; padding: 6px; border: 0; }");
    agronomists->setStyleSheet(operators->styleSheet());
    if (state_.widgets.operators_filter_) {
        const QString needle = state_.widgets.operators_filter_->text().trimmed();
        for (int r = 0; r < operators->rowCount(); ++r)
            operators->setRowHidden(r, !operators->item(r,0)->text().contains(needle, Qt::CaseInsensitive));
    }
    if (state_.widgets.agronomists_filter_) {
        const QString needle = state_.widgets.agronomists_filter_->text().trimmed();
        for (int r = 0; r < agronomists->rowCount(); ++r) {
            QString row_text;
            for (int c = 0; c < agronomists->columnCount(); ++c)
                if (agronomists->item(r,c)) row_text += agronomists->item(r,c)->text() + " ";
            agronomists->setRowHidden(r, !row_text.contains(needle, Qt::CaseInsensitive));
        }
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
    if (state_.widgets.schedule_filter_) {
        const QString needle = state_.widgets.schedule_filter_->text().trimmed();
        for (int r = 0; r < state_.widgets.schedule_table_widget_->rowCount(); ++r) {
            QString row_text;
            for (int c = 0; c < state_.widgets.schedule_table_widget_->columnCount(); ++c)
                if (state_.widgets.schedule_table_widget_->item(r,c)) row_text += state_.widgets.schedule_table_widget_->item(r,c)->text() + " ";
            state_.widgets.schedule_table_widget_->setRowHidden(r, !row_text.contains(needle, Qt::CaseInsensitive));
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
        if (state_.model.current_selected_bed_ &&
            !ensure_bed_agronomist_available(state_.model.current_selected_bed_)) return;
        if (!plant.get_is_dead()) {
            QMessageBox::information(this, "Удаление сгнившего растения", "Это растение ещё не погибло.");
            return;
        }
        const QString plant_type = QString::fromStdString(plant.get_type());
        state_.model.current_selected_bed_->remove_plant(static_cast<std::size_t>(plant_index));
        log("Сгнившее растение удалено с грядки.");
        log_business_action("Удалено сгнившее растение «" + plant_type + "»");
        if (state_.model.current_selected_bed_)
            register_agronomist_action(state_.model.current_selected_bed_->get_agronomist_name());
        refresh_all_views();
        return;
    }

    if (action == "collect") {
        if (state_.model.current_selected_bed_ &&
            !ensure_bed_agronomist_available(state_.model.current_selected_bed_)) return;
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
            if (state_.model.current_selected_bed_)
                register_agronomist_action(state_.model.current_selected_bed_->get_agronomist_name());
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
    if (!ensure_bed_agronomist_available(bed)) return;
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
            constexpr double fertilizer_per_plant_kg = 0.10;
            if (state_.model.storage_.get_amount("Удобрение") + 1e-9 < fertilizer_per_plant_kg)
                throw Invalid_argument_exception("fertilizer_stock", "На складе недостаточно удобрения: на одно растение требуется 0,10 кг.");
            state_.model.storage_.remove("Удобрение", fertilizer_per_plant_kg);
            Bed_care_service{}.fertilize_plant(*bed, plant, 10.0, 5.0);
            log("Растение удобрено. Со склада списано 0,10 кг.");
            log_business_action("Удобрение отдельного растения «" + plant_type + "»; расход 0,10 кг", "Агроном");
        }
        register_agronomist_action(bed->get_agronomist_name());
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
void execute_watering_operation(Bed& bed, Equipment* equipment, double effect, Storage& storage) {
    if (equipment != nullptr) {
        auto* watering = dynamic_cast<Watering_equipment*>(equipment);
        if (watering == nullptr) {
            throw Invalid_argument_exception("schedule_operation", "Оборудование не является системой полива.");
        }
        if (watering->get_is_broken() || watering->get_repair_in_progress())
            throw Invalid_argument_exception("watering_equipment", "Система полива неисправна или находится на ремонте.");
        if (watering->get_resource_left() + 1e-9 < watering->get_resource_consumption()) {
            const double refill = watering->get_resource_consumption() - watering->get_resource_left();
            if (storage.get_amount("Вода") + 1e-9 < refill)
                throw Invalid_argument_exception("watering_resource", "В системе полива закончилась вода. Закажите её на склад.");
            watering->add_resource(refill);
            storage.remove("Вода", refill);
        }
        watering->turn_on();
        watering->water(watering->get_resource_consumption());
    }
    bed.set_moisture(std::min(100.0, bed.get_moisture() + effect));
}

void execute_fertilizer_operation(Bed& bed, Equipment* equipment, double effect, Storage& storage) {
    constexpr double fertilizer_per_plant_kg = 0.10;
    std::size_t fertilizable_plants = 0;
    for (std::size_t i = 0; i < bed.get_plant_count(); ++i) {
        const Plant* plant = bed.get_plant(i);
        if (plant && !plant->get_is_dead() && !plant->get_is_mature()) ++fertilizable_plants;
    }
    if (fertilizable_plants == 0)
        throw Invalid_argument_exception("fertilizer_stock", "Автоудобрение отменено: на грядке нет растений, которым нужна подкормка.");
    const double warehouse_fertilizer_required = fertilizer_per_plant_kg * static_cast<double>(fertilizable_plants);
    if (storage.get_amount("Удобрение") + 1e-9 < warehouse_fertilizer_required) {
        throw Invalid_argument_exception("fertilizer_stock", "Автоудобрение отменено: нужно " + std::to_string(warehouse_fertilizer_required) + " кг удобрения для " + std::to_string(fertilizable_plants) + " растений.");
    }
    if (equipment != nullptr) {
        auto* fertilizer = dynamic_cast<Fertilizer_equipment*>(equipment);
        if (fertilizer == nullptr) {
            throw Invalid_argument_exception("schedule_operation", "Оборудование не является системой удобрения.");
        }
        if (fertilizer->get_is_broken() || fertilizer->get_repair_in_progress())
            throw Invalid_argument_exception("fertilizer_equipment", "Дозатор удобрений неисправен или находится на ремонте.");
        if (fertilizer->get_resource_left() + 1e-9 < fertilizer->get_resource_consumption()) {
            const double refill = fertilizer->get_resource_consumption() - fertilizer->get_resource_left();
            if (storage.get_amount("Концентрат для дозатора") + 1e-9 < refill)
                throw Invalid_argument_exception("fertilizer_resource", "В дозаторе закончился концентрат. Закажите его на склад.");
            fertilizer->add_resource(refill);
            storage.remove("Концентрат для дозатора", refill);
        }
    }
    Bed_care_service{}.fertilize_bed(bed, 0.1);
    storage.remove("Удобрение", warehouse_fertilizer_required);
    if (auto* fertilizer = dynamic_cast<Fertilizer_equipment*>(equipment)) {
        fertilizer->turn_on();
        fertilizer->fertilize(fertilizer->get_resource_consumption());
    }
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
            execute_watering_operation(*bed, equipment, effect, state_.model.storage_);
        } else if (type == "Fertilizer") {
            execute_fertilizer_operation(*bed, equipment, effect, state_.model.storage_);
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
