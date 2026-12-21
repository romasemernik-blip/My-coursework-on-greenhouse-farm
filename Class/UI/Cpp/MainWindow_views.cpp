#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/MainWindow.h"
#include "Class/UI/Controller/Header/PersistenceController.h"
#include "Class/UI/Header/MainWindow_runtime_support.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Air_conditioner.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_regulator.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_generator.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Soil_conditioner_equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Humidity_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Fertilizer_Equipment.h"
#include "Class/Inheritor/Operation/Header/Auto_Operation.h"
#include "Class/Inheritor/Human/Header/Agronomist.h"
#include "Class/Inheritor/Human/Header/Operator.h"
#include "Class/Manager/Bed_care/Header/Bed_care_service.h"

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
#include <QScrollBar>
#include <QSizePolicy>
#include <QProgressBar>
#include <QFrame>
#include <QTimer>
#include <QCloseEvent>
#include <cmath>
#include <limits>
#include <QDateTime>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDir>
#include <QDebug>
#include <QColor>
#include <QFont>
#include <filesystem>
#include <algorithm>
#include <array>
#include <QStringList>
#include <QTextStream>

namespace {
QString equipment_type_label(const Equipment& equipment) {
    const std::string& type = equipment.get_type();
    if (type == "Lighting") return "Осветительная лампа";
    if (type == "Air_conditioner") return "Кондиционер грядок";
    if (type == "CO2_regulator") return "Регулятор CO₂";
    if (type == "CO2_generator") return "Генератор CO₂";
    if (type == "Ventilation_equipment") return "Вентиляция";
    if (type == "Sensor") return "Датчик контроля среды";
    if (type == "Light_sensor") return "Датчик освещённости";
    if (type == "CO2_sensor") return "Датчик CO₂";
    if (type == "Humidity_sensor") return "Пассивный датчик влажности почвы";
    if (type == "Solar_panel") return "Солнечная панель";
    if (type == "Watering_equipment") return "Система полива";
    if (type == "Fertilizer_equipment") return "Система удобрений";
    if (type == "Soil_conditioner_equipment") return "Регулятор кислотности";
    return QString::fromStdString(type);
}

QString equipment_category_label(const Equipment& equipment) {
    const std::string type = equipment.get_type();
    if (type == "Light_sensor" || type == "CO2_sensor" || type == "Humidity_sensor" || type == "Sensor") return "ДАТЧИКИ";
    if (type == "Lighting" || type == "Solar_panel") return "ОСВЕЩЕНИЕ И ЭНЕРГИЯ";
    if (type == "Ventilation_equipment" || type == "Soil_conditioner_equipment" || type == "Air_conditioner" || type == "CO2_regulator" || type == "CO2_generator") return "МИКРОКЛИМАТ И ПОЧВА";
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
    if (const auto* sensor = dynamic_cast<const Humidity_sensor*>(&equipment)) {
        return QString(" | Влажность: %1% (пассивно)").arg(sensor->get_last_value(), 0, 'f', 1);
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
    if (equipment.get_type() == "Humidity_sensor") return "ПАССИВНОЕ ИЗМЕРЕНИЕ";
    if (equipment.get_type() == "Soil_conditioner_equipment") return "ОДНОРАЗОВАЯ ОБРАБОТКА";
    return equipment.get_is_on() ? "ВКЛ" : "ВЫКЛ";
}

void style_equipment_item(QListWidgetItem& item, bool broken, bool repairing) {
    const int wear = item.data(Qt::UserRole + 2).toInt();
    const int durability = std::clamp(100 - wear, 0, 100);
    // Фон строки остаётся нейтральным: состояние обозначается только текстовым
    // индикатором состояния в карточке, а не цветом кнопок или всей строки.
    item.setSizeHint(QSize(0, 112));
    item.setBackground(QBrush(QColor("#ffffff")));
    item.setForeground(QBrush(QColor("#26382c")));
    QString technical_state = "эксплуатация";
    if (repairing) technical_state = "ремонт";
    else if (broken) technical_state = "неисправность";
    item.setToolTip(QString("Техническое состояние: %1 · Прочность: %2% · Износ: %3%")
        .arg(technical_state).arg(durability).arg(wear));
}

template <typename RefreshView, typename SaveData, typename WriteLog>
void edit_equipment_item(MainWindowCore* window, MainWindowState& state, std::size_t equipment_index,
                         RefreshView&& refresh_view, SaveData&& save_data, WriteLog&& write_log) {
    if (!state.model.greenhouse_ || equipment_index >= state.model.greenhouse_->get_equipment_count()) return;
    Equipment* target = state.model.greenhouse_->get_equipment(equipment_index);
    if (!target) return;
    QDialog dialog(window);
    dialog.setWindowTitle("Изменение оборудования");
    dialog.setMinimumWidth(390);
    auto* dialog_layout = make_parent_owned<QVBoxLayout>(&dialog);
    auto* form = make_parent_owned<QFormLayout>();
    auto* name = make_parent_owned<QLineEdit>(QString::fromStdString(target->get_name()), &dialog);
    auto* energy = make_parent_owned<QDoubleSpinBox>(&dialog);
    energy->setRange(0.0, 100000.0);
    energy->setDecimals(2);
    energy->setSuffix(" ед./ч");
    energy->setValue(target->get_energy_requirement());
    auto* spare = make_parent_owned<QDoubleSpinBox>(&dialog);
    spare->setRange(0.0, 100000.0);
    spare->setDecimals(2);
    spare->setSuffix(" кг");
    spare->setValue(target->get_required_spare_parts());
    form->addRow("Название:", name);
    form->addRow("Потребление энергии:", energy);
    form->addRow("Запчасти для ремонта:", spare);
    dialog_layout->addLayout(form);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Save)->setText("Сохранить");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    dialog_layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    const QString new_name = name->text().trimmed();
    if (new_name.isEmpty()) {
        QMessageBox::warning(window, "Некорректное название", "Название оборудования не может быть пустым.");
        return;
    }
    target->set_name(new_name.toStdString());
    target->set_energy_requirement(energy->value());
    target->set_required_spare_parts(spare->value());
    refresh_view();
    save_data(false);
    write_log(QString("Изменены параметры оборудования «%1».").arg(new_name));
}

template <typename RefreshView, typename SaveData, typename WriteLog>
void delete_equipment_item(MainWindowCore* window, MainWindowState& state, std::size_t equipment_index,
                           RefreshView&& refresh_view, SaveData&& save_data, WriteLog&& write_log) {
    if (!state.model.greenhouse_ || equipment_index >= state.model.greenhouse_->get_equipment_count()) return;
    const Equipment* target = state.model.greenhouse_->get_equipment(equipment_index);
    if (!target) return;
    const QString name = QString::fromStdString(target->get_name());
    for (std::size_t operation_index = 0; operation_index < state.model.schedule_.get_operation_count(); ++operation_index) {
        const auto* operation = dynamic_cast<const Auto_operation*>(state.model.schedule_.get_operation(operation_index));
        if (operation && operation->get_equipment_index() >= static_cast<int>(equipment_index)) {
            QMessageBox::warning(window, "Оборудование используется", "Сначала удалите или переназначьте автооперацию, использующую это оборудование.");
            return;
        }
    }
    if (!MainWindowRuntimeSupport::confirm_greenhouse_owner(*window, state,
            QString("удаление оборудования «%1»").arg(name))) return;
    state.model.greenhouse_->remove_equipment(equipment_index);
    refresh_view();
    save_data(false);
    write_log(QString("Оборудование «%1» удалено.").arg(name));
}

struct EquipmentRowContext {
    MainWindowCore* window = nullptr;
    QListWidget* list = nullptr;
    QListWidgetItem* item = nullptr;
    QString row_text;
    bool repairable = false;
    bool repairing = false;
    bool toggleable = false;
    bool is_on = false;
    QString passive_label = "Пассивное\nоборудование";
    std::size_t equipment_index = 0;
    std::function<void(std::size_t)> edit_handler;
    std::function<void(std::size_t)> delete_handler;
};

QString passive_equipment_label(const Equipment& equipment) {
    const QString type = QString::fromStdString(equipment.get_type());
    if (type == "Ventilation_equipment") {
        return equipment.get_is_on() ? "Автоматический воздухообмен\nработает" : "Автоматический режим\nожидает расписания";
    }
    if (type == "Watering_equipment" || type == "Fertilizer_equipment" ||
        type == "Soil_conditioner_equipment") return "Одноразовое\nдействие";
    if (type == "Air_conditioner" || type == "CO2_regulator" || type == "CO2_generator")
        return "Управление через\nавтооперации";
    return "Пассивное\nоборудование";
}

void add_equipment_control_row(const EquipmentRowContext& context);

void populate_equipment_row(MainWindowCore& window, MainWindowState& state,
        const Equipment& equipment, std::size_t index) {
    const bool repairing = equipment.get_repair_in_progress();
    const bool broken = equipment.get_is_broken();
    const QString name = QString::fromStdString(equipment.get_name());
    const QString type = equipment_type_label(equipment);
    QString status;
    if (repairing) status = " · ремонт";
    else if (broken) status = " · неисправно";
    const QString row_text = QString("%1  ·  %2%3").arg(name.toHtmlEscaped(), type.toHtmlEscaped(), status);
    const bool repairable = broken || equipment.get_wear_level() >= 10.0;
    auto* item = make_parent_owned<QListWidgetItem>(row_text, state.widgets.equipment_list_widget_);
    item->setData(Qt::UserRole + 2, static_cast<int>(std::clamp(equipment.get_wear_level(), 0.0, 100.0)));
    item->setData(Qt::UserRole + 3, static_cast<qulonglong>(index));
    if (equipment.get_type() == "Ventilation_equipment") {
        item->setToolTip("Вентиляция обеспечивает воздухообмен: постепенно выравнивает температуру с внешней средой и возвращает CO₂ к естественному уровню. Используйте её для проветривания; для точного поддержания температуры нужен кондиционер.");
    }
    style_equipment_item(*item, broken, repairing);

    EquipmentRowContext context;
    context.window = &window;
    context.list = state.widgets.equipment_list_widget_;
    context.item = item;
    context.row_text = row_text;
    context.repairable = repairable;
    context.repairing = repairing;
    context.toggleable = false;
    context.is_on = equipment.get_is_on();
    context.passive_label = passive_equipment_label(equipment);
    context.equipment_index = index;
    context.edit_handler = [&window, &state](std::size_t equipment_index) {
        edit_equipment_item(&window, state, equipment_index,
            [&window]() { window.refresh_equipment_view(); },
            [&window](bool show_message) { PersistenceController::save_current_data(window, show_message); },
            [&window](const QString& message) { window.log(message); });
    };
    context.delete_handler = [&window, &state](std::size_t equipment_index) {
        delete_equipment_item(&window, state, equipment_index,
            [&window]() { window.refresh_equipment_view(); },
            [&window](bool show_message) { PersistenceController::save_current_data(window, show_message); },
            [&window](const QString& message) { window.log(message); });
    };
    add_equipment_control_row(context);
}

int find_equipment_row(const QListWidget* list, qulonglong equipment_index) {
    for (int row = 0; row < list->count(); ++row) {
        const QListWidgetItem* item = list->item(row);
        if (item && item->data(Qt::UserRole + 3).toULongLong() == equipment_index) return row;
    }
    return -1;
}

int find_plant_catalog_row(const QListWidget* catalog, int bed_index, const QString& plant_id) {
    if (plant_id.isEmpty()) return -1;
    for (int row = 0; row < catalog->count(); ++row) {
        const QListWidgetItem* candidate = catalog->item(row);
        if (candidate && candidate->data(Qt::UserRole).toInt() == bed_index &&
            candidate->data(Qt::UserRole + 2).toString() == plant_id) return row;
    }
    return -1;
}

void apply_plant_catalog_filter(const QListWidget* catalog, const QLineEdit* filter) {
    if (!filter) return;
    const QString needle = filter->text().trimmed();
    for (int index = 0; index < catalog->count(); ++index) {
        if (QListWidgetItem* item = catalog->item(index))
            item->setHidden(!item->text().contains(needle, Qt::CaseInsensitive));
    }
}

void clear_plant_catalog_details(MainWindowState& state) {
    if (state.widgets.plant_details_label_)
        state.widgets.plant_details_label_->setText("<h2>Карточка растения</h2><p>В теплице пока нет растений.</p>");
    if (state.widgets.plant_visual_label_) {
        state.widgets.plant_visual_label_->setPixmap(QPixmap());
        state.widgets.plant_visual_label_->setText("Нет растений");
    }
    if (state.widgets.plant_collect_button_) state.widgets.plant_collect_button_->setEnabled(false);
    if (state.widgets.plant_remove_button_) state.widgets.plant_remove_button_->setEnabled(false);
}

void add_equipment_control_row(const EquipmentRowContext& context) {
    auto* window = context.window;
    auto* list = context.list;
    auto* item = context.item;
    const QString& row_text = context.row_text;
    const bool repairable = context.repairable;
    const bool repairing = context.repairing;
    const bool toggleable = context.toggleable;
    const bool is_on = context.is_on;
    const QString passive_label = context.passive_label;
    const std::size_t equipment_index = context.equipment_index;
    const auto& edit_handler = context.edit_handler;
    const auto& delete_handler = context.delete_handler;
    item->setSizeHint(QSize(0, 112));
    auto* row = make_parent_owned<QWidget>(list);
    row->setObjectName("equipment_card");
    row->setMinimumWidth(0);
    row->setMinimumHeight(100);
    row->setStyleSheet(
        "QWidget#equipment_card{background:#ffffff;border:1px solid #d5e0d7;border-radius:10px;}"
        "QLabel{border:0;background:transparent;color:#26382c;}"
        "QPushButton{border-radius:7px;padding:6px 12px;font-weight:600;min-height:28px;}"
        "QPushButton:disabled{background:#e8ece9;color:#89938b;border:1px solid #d5dcd6;}");

    auto* layout = make_parent_owned<QHBoxLayout>(row);
    layout->setContentsMargins(12, 9, 12, 9);
    layout->setSpacing(14);

    // Левая колонка — сведения и обслуживание.
    auto* details_column = make_parent_owned<QVBoxLayout>();
    details_column->setContentsMargins(0, 0, 0, 0);
    details_column->setSpacing(5);
    auto* title = make_parent_owned<QLabel>(row_text, row);
    title->setWordWrap(true);
    title->setStyleSheet("font-size:11pt;font-weight:700;color:#203b2a;");
    title->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    details_column->addWidget(title);

    QString state_text = "● Работает в штатном режиме";
    if (repairing) state_text = "● Идёт ремонт";
    else if (item->text().contains("неисправно", Qt::CaseInsensitive)) state_text = "● Неисправно";
    else if (repairable) state_text = "● Доступно плановое обслуживание";
    auto* state_label = make_parent_owned<QLabel>(state_text, row);
    const int wear_percent = item->data(Qt::UserRole + 2).toInt();
    const int remaining_durability = std::clamp(100 - wear_percent, 0, 100);
    const bool broken = item->text().contains("неисправно", Qt::CaseInsensitive) ||
                        item->text().contains("сломано", Qt::CaseInsensitive);
    QString state_color = "#55715d";
    if (repairing) state_color = "#49658f";
    else if (broken || remaining_durability < 30) state_color = "#b33a32";
    else if (remaining_durability < 55) state_color = "#a45c1b";
    else if (remaining_durability < 80) state_color = "#8a711e";
    state_label->setStyleSheet(QString("color:%1;font-size:9pt;font-weight:700;").arg(state_color));
    details_column->addWidget(state_label);

    auto* info_buttons = make_parent_owned<QHBoxLayout>();
    info_buttons->setSpacing(7);
    auto* details_button = make_parent_owned<QPushButton>("Характеристики", row);
    details_button->setMinimumWidth(156);
    details_button->setMaximumWidth(172);
    details_button->setMinimumHeight(36);
    details_button->setStyleSheet("QPushButton{background:#e5f0e7;color:#28583a;border:1px solid #b9d1be;border-radius:7px;padding:7px 14px;font-weight:700;} QPushButton:hover{background:#d7e9da;}");
    QObject::connect(details_button, &QPushButton::clicked, window, [list, item]() { list->itemClicked(item); });
    info_buttons->addWidget(details_button);

    auto* edit_button = make_parent_owned<QPushButton>("Изменить", row);
    edit_button->setMinimumWidth(96);
    edit_button->setMaximumWidth(104);
    edit_button->setMinimumHeight(30);
    edit_button->setStyleSheet("QPushButton{background:#e8effb;color:#2e568d;border:1px solid #c2d2ec;} QPushButton:hover{background:#dce7f8;}");
    QObject::connect(edit_button, &QPushButton::clicked, window, [list, equipment_index, edit_handler]() {
        list->setCurrentRow(static_cast<int>(equipment_index));
        if (edit_handler) edit_handler(equipment_index);
    });
    info_buttons->addWidget(edit_button);

    auto* delete_button = make_parent_owned<QPushButton>("Удалить", row);
    delete_button->setMinimumWidth(88);
    delete_button->setMaximumWidth(96);
    delete_button->setMinimumHeight(32);
    delete_button->setStyleSheet("QPushButton{background:#fde9e8;color:#963b35;border:1px solid #efc1bd;} QPushButton:hover{background:#f9d8d5;}");
    QObject::connect(delete_button, &QPushButton::clicked, window, [equipment_index, delete_handler]() {
        if (delete_handler) delete_handler(equipment_index);
    });
    info_buttons->addWidget(delete_button);

    if (repairable) {
        auto* repair_button = make_parent_owned<QPushButton>(repairing ? "Назначить ещё" : "Починить", row);
        repair_button->setObjectName("repair_equipment_row_button");
        repair_button->setStyleSheet("QPushButton{background:#fff0df;color:#94521c;border:1px solid #edc99f;} QPushButton:hover{background:#ffe5c9;}");
        QObject::connect(repair_button, &QPushButton::clicked, window, [window, list, equipment_index]() {
            list->setCurrentRow(static_cast<int>(equipment_index));
            EquipmentController::on_repair_equipment_clicked(*window);
        });
        info_buttons->addWidget(repair_button);
    }
    info_buttons->addStretch(1);
    details_column->addLayout(info_buttons);
    layout->addLayout(details_column, 1);

    // Правая колонка — отдельная панель управления, визуально отделена.
    auto* separator = make_parent_owned<QFrame>(row);
    separator->setFrameShape(QFrame::VLine);
    separator->setStyleSheet("color:#d8e1da;");
    layout->addWidget(separator);

    auto* control_panel = make_parent_owned<QVBoxLayout>();
    control_panel->setContentsMargins(4, 0, 0, 0);
    control_panel->setSpacing(6);
    if (toggleable) {
        auto* toggle = make_parent_owned<QPushButton>(is_on ? "⏻  ВЫКЛЮЧИТЬ" : "⏻  ВКЛЮЧИТЬ", row);
        toggle->setMinimumHeight(42);
        toggle->setMinimumWidth(150);
        toggle->setCursor(Qt::PointingHandCursor);
        toggle->setStyleSheet(is_on
            ? "QPushButton{background:#fde9e7;color:#9b342e;border:1px solid #e8b6b1;font-size:9pt;} QPushButton:hover{background:#fbd8d4;}"
            : "QPushButton{background:#e2f3e6;color:#24683a;border:1px solid #a9d2b2;font-size:9pt;} QPushButton:hover{background:#d0ebd7;}");
        toggle->setEnabled(!repairing && !item->text().contains("неисправно", Qt::CaseInsensitive));
        control_panel->addWidget(toggle);
        QObject::connect(toggle, &QPushButton::clicked, window, [window, list, equipment_index]() {
            list->setCurrentRow(static_cast<int>(equipment_index));
            EquipmentController::on_toggle_selected_equipment_clicked(*window);
        });
    } else {
        auto* passive = make_parent_owned<QLabel>(passive_label, row);
        passive->setAlignment(Qt::AlignCenter);
        passive->setStyleSheet("background:#eef1f4;color:#566574;border:1px solid #d5dde5;border-radius:7px;padding:8px;font-weight:600;");
        control_panel->addWidget(passive);
    }
    layout->addLayout(control_panel, 0);
    list->setItemWidget(item, row);
}

struct GreenhousePlantStats {
    std::size_t total = 0;
    std::size_t dead = 0;
    std::size_t mature = 0;
};

void append_bed_tree_items(QTreeWidgetItem* root, const Greenhouse& greenhouse) {
    for (std::size_t bed_index = 0; bed_index < greenhouse.get_bed_count(); ++bed_index) {
        const Bed* bed = greenhouse.get_bed(bed_index);
        if (!bed) continue;
        auto* bed_item = make_parent_owned<QTreeWidgetItem>(root);
        QMap<QString, int> crop_counts;
        for (std::size_t plant_index = 0; plant_index < bed->get_plant_count(); ++plant_index) {
            const Plant* plant = bed->get_plant(plant_index);
            if (plant) ++crop_counts[QString::fromStdString(plant->get_type())];
        }
        bed_item->setText(0, QString("Грядка %1 — %2 растений")
            .arg(bed_index + 1).arg(bed->get_plant_count()));
        bed_item->setData(0, Qt::UserRole, static_cast<int>(bed_index));
        bed_item->setData(0, Qt::UserRole + 10, QString("bed"));
        for (auto it = crop_counts.cbegin(); it != crop_counts.cend(); ++it) {
            auto* crop_item = make_parent_owned<QTreeWidgetItem>(bed_item);
            crop_item->setText(0, QString("%1 — %2 шт.").arg(it.key()).arg(it.value()));
            crop_item->setData(0, Qt::UserRole, static_cast<int>(bed_index));
            crop_item->setData(0, Qt::UserRole + 10, QString("bed_crop"));
        }
    }
}

GreenhousePlantStats collect_greenhouse_plant_stats(const Greenhouse& greenhouse) {
    GreenhousePlantStats stats;
    for (std::size_t bed_index = 0; bed_index < greenhouse.get_bed_count(); ++bed_index) {
        const Bed* bed = greenhouse.get_bed(bed_index);
        if (!bed) continue;
        for (std::size_t plant_index = 0; plant_index < bed->get_plant_count(); ++plant_index) {
            const Plant* plant = bed->get_plant(plant_index);
            if (!plant) continue;
            ++stats.total;
            stats.dead += plant->get_is_dead() ? 1u : 0u;
            stats.mature += plant->get_is_mature() ? 1u : 0u;
        }
    }
    return stats;
}

void update_greenhouse_summary(MainWindowState& state) {
    auto* summary = state.widgets.greenhouse_summary_label_;
    const Greenhouse* greenhouse = state.model.greenhouse_;
    if (!summary || !greenhouse) return;

    const GreenhousePlantStats stats = collect_greenhouse_plant_stats(*greenhouse);
    QString owner = "Не назначен";
    if (const auto active_index = state.model.greenhouse_manager_.active_index();
        active_index < state.model.greenhouse_manager_.all().size()) {
        const std::string& owner_name = state.model.greenhouse_manager_.owner_at(active_index);
        if (!owner_name.empty()) owner = QString::fromStdString(owner_name);
    }
    summary->setText(QString(
        "<table width='100%' cellspacing='6'><tr>"
        "<td bgcolor='#e7f0e5' style='padding:8px' width='50%'><span style='color:#55705a'>ОБЪЕКТ</span><br><b style='font-size:14pt'>%1</b><br>%2 × %3 м</td>"
        "<td bgcolor='#edf2f7' style='padding:8px'><span style='color:#55705a'>ПЛОЩАДЬ</span><br><b style='font-size:14pt'>%4 м²</b><br>Занято %5 м² · свободно %6 м²</td>"
        "</tr><tr><td bgcolor='#f3eee5' style='padding:8px'><span style='color:#725a3c'>ГРЯДКИ И РАСТЕНИЯ</span><br><b style='font-size:13pt'>%7 грядок · %8 растений</b></td>"
        "<td bgcolor='#f5eeee' style='padding:8px'><span style='color:#80504b'>СОСТОЯНИЕ УРОЖАЯ</span><br>Созрело: <b>%9</b> · погибло: <b>%10</b></td></tr>"
        "<tr><td bgcolor='#edf3f0' style='padding:8px'><span style='color:#55705a'>ОТВЕТСТВЕННЫЙ ОПЕРАТОР</span><br><b>%11</b></td>"
        "<td bgcolor='#f0f0f6' style='padding:8px'><span style='color:#5d5d78'>ЭНЕРГИЯ</span><br><b>%12 / %13</b></td></tr></table>")
        .arg(QString::fromStdString(greenhouse->get_name()).toHtmlEscaped())
        .arg(greenhouse->get_length()).arg(greenhouse->get_width())
        .arg(greenhouse->get_total_area()).arg(greenhouse->get_used_area()).arg(greenhouse->get_free_area())
        .arg(static_cast<qulonglong>(greenhouse->get_bed_count())).arg(static_cast<qulonglong>(stats.total))
        .arg(static_cast<qulonglong>(stats.mature)).arg(static_cast<qulonglong>(stats.dead))
        .arg(owner.toHtmlEscaped()).arg(greenhouse->get_current_energy(), 0, 'f', 1)
        .arg(greenhouse->get_max_energy(), 0, 'f', 1));
}

bool current_operator_is_admin(const MainWindowState& state) {
    for (const auto& candidate : state.model.humans_) {
        if (!candidate || QString::fromStdString(candidate->get_full_name()) != state.model.current_operator_name_)
            continue;
        const auto* op = dynamic_cast<const Operator*>(candidate.get());
        return op && op->get_access_level() >= 5;
    }
    return false;
}

QString agronomist_status_text(const MainWindowState& state, const Human& human,
                               int rest_seconds, bool repairing) {
    if (rest_seconds > 0) {
        return QString("Отдых %1:%2").arg(rest_seconds / 60, 2, 10, QChar('0'))
            .arg(rest_seconds % 60, 2, 10, QChar('0'));
    }
    for (const auto& order : state.runtime.procurement_orders_) {
        if (order.agronomist == human.get_full_name()) {
            return order.waiting_for_space ? QString("Приёмка: нет места") : QString("Закупка / приёмка");
        }
    }
    return repairing ? QString("Занят") : QString("Доступен");
}

struct HumanTableRowOptions {
    int current_year = 0;
    bool is_operator = false;
    bool can_remove = false;
    QString current_operator_name;
    QString status;
};

void append_human_table_row(QTableWidget* table, const Human& human, std::size_t human_index,
                            const HumanTableRowOptions& options, MainWindowCore* connection_context) {
    const int current_year = options.current_year;
    const bool is_operator = options.is_operator;
    const bool can_remove = options.can_remove;
    const QString& current_operator_name = options.current_operator_name;
    const QString& status = options.status;
    const QString full_name = QString::fromStdString(human.get_full_name());
    const int row = table->rowCount();
    table->insertRow(row);
    auto* name_item = make_parent_owned<QTableWidgetItem>(full_name);
    name_item->setData(Qt::UserRole, static_cast<int>(human_index));
    name_item->setTextAlignment(Qt::AlignCenter);
    table->setItem(row, 0, name_item);

    if (is_operator) {
        const auto* op = dynamic_cast<const Operator*>(&human);
        auto* access_item = make_parent_owned<QTableWidgetItem>(
            op ? QString::number(op->get_access_level()) : QString("—"));
        access_item->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, 1, access_item);
    } else {
        const int age = std::max(0, current_year - static_cast<int>(human.get_birth_date()));
        const auto* agronomist = dynamic_cast<const Agronomist*>(&human);
        const int experience = agronomist ? agronomist->get_experience_years() : 0;
        const int start_year = agronomist ? agronomist->get_start_year() : 0;
        const std::array<std::pair<int, QString>, 4> cells{{
            {1, QString::number(age)}, {2, QString("%1 лет").arg(experience)},
            {3, start_year ? QString::number(start_year) : QString("—")}, {4, status}}};
        for (const auto& [column, text] : cells) {
            auto* item = make_parent_owned<QTableWidgetItem>(text);
            item->setTextAlignment(Qt::AlignCenter);
            table->setItem(row, column, item);
        }
    }

    auto* actions = make_parent_owned<QWidget>(table);
    auto* action_layout = make_parent_owned<QVBoxLayout>(actions);
    action_layout->setContentsMargins(4, 4, 4, 4);
    action_layout->setSpacing(4);

    auto* edit_button = make_parent_owned<QPushButton>("Изменить", actions);
    edit_button->setMinimumSize(0, 34);
    edit_button->setMaximumHeight(38);
    edit_button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    edit_button->setAutoDefault(false);
    edit_button->setDefault(false);

    auto* remove_button = make_parent_owned<QPushButton>("Удалить", actions);
    remove_button->setMinimumSize(0, 34);
    remove_button->setMaximumHeight(38);
    remove_button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    remove_button->setAutoDefault(false);
    remove_button->setDefault(false);

    // Обе операции доступны администратору одновременно. Редактирование
    // одной записи не должно менять доступность удаления других сотрудников.
    // Кнопки остаются визуально активными при любом обновлении таблицы.
    // Проверка прав выполняется в StaffController непосредственно перед действием.
    edit_button->setEnabled(true);
    remove_button->setEnabled(true);
    if (!can_remove) {
        edit_button->setToolTip("Редактирование доступно администратору с уровнем доступа 5.");
        remove_button->setToolTip("Удаление доступно администратору с уровнем доступа 5.");
    } else if (full_name == current_operator_name) {
        remove_button->setToolTip("Нельзя удалить текущую учётную запись.");
    } else {
        edit_button->setToolTip("Изменить данные сотрудника.");
        remove_button->setToolTip("Удалить сотрудника.");
    }
    edit_button->setStyleSheet(
        "QPushButton{background:#e8f1fb;color:#28588a;border:1px solid #bfd2e9;"
        "border-radius:5px;padding:3px 5px;font-weight:600;}"
        "QPushButton:hover{background:#dceafb;border-color:#9eb8dc;}"
        "QPushButton:pressed{background:#cbdcf3;}"
        "QPushButton:focus{outline:none;border:1px solid #bfd2e9;}"
        "QPushButton:disabled{background:#f1f2f1;color:#9da49f;border-color:#dfe3df;}");
    remove_button->setStyleSheet(
        "QPushButton { background-color: #fff0ef; color: #963b35;"
        " border: 1px solid #e8c3bf; border-radius: 5px;"
        " padding: 3px 5px; font-weight: 600; }"
        "QPushButton:hover { background-color: #ffe1de; border-color: #d9a09a; }"
        "QPushButton:pressed { background-color: #f5c2bc; }"
        "QPushButton:focus { outline:none; border: 1px solid #e8c3bf; }"
        "QPushButton:disabled { background-color: #f1f2f1; color: #9da49f; border-color: #dfe3df; }");
    action_layout->addWidget(edit_button);
    action_layout->addWidget(remove_button);
    action_layout->activate();
    // Do not give the cell widget a minimum width: QTableWidget must be able
    // to keep it inside the actual column geometry.
    actions->setMinimumSize(0, 0);
    actions->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    table->setCellWidget(row, is_operator ? 2 : 5, actions);
    actions->setMinimumWidth(0);
    actions->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    table->setRowHeight(row, std::max(86, action_layout->sizeHint().height() + 10));
    QObject::connect(edit_button, &QPushButton::clicked, connection_context,
        [connection_context, human_index]() {
            if (connection_context)
                StaffController::on_edit_human_clicked(*connection_context, static_cast<int>(human_index));
        });
    QObject::connect(remove_button, &QPushButton::clicked, connection_context,
        [connection_context, human_index]() {
            if (connection_context)
                StaffController::on_remove_human_clicked(*connection_context, static_cast<int>(human_index));
        });
}


void append_plant_catalog_entry(MainWindowState& state, const Plant& plant,
                               std::size_t bed_index, std::size_t plant_index) {
    auto* catalog = state.widgets.plant_catalog_widget_;
    if (!catalog) return;

    const QString type_name = QString::fromStdString(plant.get_type());
    const bool is_dead = plant.get_is_dead();
    const bool is_mature = plant.get_is_mature();
    QString state_text;
    QString status_label;
    if (is_dead) {
        state_text = "сгнило";
        status_label = "НУЖНО УДАЛИТЬ";
    } else if (is_mature) {
        state_text = "взрослое растение — можно собрать";
        status_label = "ГОТОВО К СБОРУ";
    } else {
        state_text = QString("до созревания %1 ч.").arg(
            static_cast<int>(std::ceil(plant.get_hours_until_mature())));
        status_label = "РАСТЁТ";
    }

    const QString card_text = QString("%1\nГрядка %2 · растение %3\n%4\nЗдоровье: %5%")
        .arg(type_name).arg(bed_index + 1).arg(plant_index + 1).arg(status_label)
        .arg(plant.get_current_health(), 0, 'f', 0);
    auto* item = make_parent_owned<QListWidgetItem>(card_text, catalog);
    item->setData(Qt::UserRole, static_cast<int>(bed_index));
    item->setData(Qt::UserRole + 1, static_cast<int>(plant_index));
    item->setData(Qt::UserRole + 2, QString::fromStdString(plant.get_id()));
    item->setSizeHint(QSize(330, 92));
    item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    QFont card_font = item->font();
    card_font.setPointSize(10);
    card_font.setWeight(QFont::DemiBold);
    item->setFont(card_font);
    QBrush status_brush(QColor("#294d37"));
    if (is_dead) status_brush = QBrush(QColor("#8b3c37"));
    else if (is_mature) status_brush = QBrush(QColor("#28653c"));
    item->setForeground(status_brush);
    item->setToolTip(QString("%1\n%2\nЗдоровье: %3%")
        .arg(type_name, state_text).arg(plant.get_current_health(), 0, 'f', 1));

    const QString visual_id = QString::fromStdString(plant.get_visual_id());
    QString image_suffix = "_begin.jpg";
    if (is_dead) image_suffix = "_died.jpg";
    else if (is_mature) image_suffix = "_adult.jpg";
    const QString relative_path = "visuals/plants/" + visual_id + "/" + visual_id + image_suffix;
    QString image_path = QDir(state.paths.current_save_folder_).filePath(relative_path);
    if (!QFileInfo::exists(image_path)) {
        image_path = QDir(QCoreApplication::applicationDirPath()).filePath(relative_path);
    }
    const QPixmap thumbnail(image_path);
    if (!thumbnail.isNull()) {
        item->setIcon(QIcon(thumbnail.scaled(72, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }
}


QString table_row_search_text(const QTableWidget* table, int row, int columns_to_search) {
    QString text;
    for (int column = 0; column < columns_to_search; ++column) {
        if (const QTableWidgetItem* item = table->item(row, column)) {
            text += item->text() + QLatin1Char(' ');
        }
    }
    return text;
}

QStringList schedule_row_values(const Auto_operation& operation, const Greenhouse* greenhouse) {
    const int bed_index = operation.get_bed_index();
    const int equipment_index = operation.get_equipment_index();
    const QString bed_text = bed_index >= 0 ? QString("Грядка %1").arg(bed_index + 1) : QString("—");
    QString equipment_text = "Без привязки";
    if (greenhouse && equipment_index >= 0 &&
        static_cast<std::size_t>(equipment_index) < greenhouse->get_equipment_count()) {
        if (const Equipment* equipment = greenhouse->get_equipment(static_cast<std::size_t>(equipment_index))) {
            equipment_text = QString::fromStdString(equipment->get_name());
        }
    }

    QString type = QString::fromStdString(operation.get_operation_type());
    if (type == "Watering") type = "Автополив";
    else if (type == "Fertilizer") type = "Автоудобрение";
    else if (type == "LightingOn") type = "Включение света";
    else if (type == "LightingOff") type = "Выключение света";
    else if (type == "VentilationOn") type = "Включение вентиляции";
    else if (type == "VentilationOff") type = "Выключение вентиляции";
    else if (type == "VentilationControl") type = operation.get_effect() >= 0.5 ? "Вентиляция: вкл." : "Вентиляция: выкл.";
    else if (type == "PassiveEquipmentOn") type = "Включение пассивного оборудования";
    else if (type == "TemperatureControl") type = "Настройка температуры";
    else if (type == "CO2Control") type = "Настройка CO₂";

    const double required_hours = operation.is_first_execution_pending()
        ? operation.get_first_run_delay() : operation.get_interval();
    const double remaining_hours = std::max(0.0, required_hours - operation.get_elapsed_time());
    const QString status = operation.is_first_execution_pending()
        ? QString("До следующего применения") : QString("Ожидает следующего применения");
    return {
        QString::fromStdString(operation.get_name()), type, bed_text, equipment_text,
        QString::number(remaining_hours, 'f', 2),
        QString::number(operation.get_interval(), 'f', 2),
        QString::number(operation.get_priority_level()), status
    };
}

void populate_schedule_table_row(QTableWidget* table, int row, const QStringList& values) {
    for (int column = 0; column < values.size(); ++column) {
        auto* cell = make_parent_owned<QTableWidgetItem>(values.at(column));
        cell->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, column, cell);
    }
}

void apply_table_text_filter(QTableWidget* table, const QString& needle,
                             int columns_to_search = -1) {
    if (!table) return;
    const int column_count = columns_to_search < 0
        ? table->columnCount() : std::min(columns_to_search, table->columnCount());
    for (int row = 0; row < table->rowCount(); ++row) {
        const QString searchable_text = table_row_search_text(table, row, column_count);
        table->setRowHidden(row, !searchable_text.contains(needle, Qt::CaseInsensitive));
    }
}

void append_bed_catalog_entries(MainWindowState& state, const Bed& bed,
                                std::size_t bed_index) {
    for (std::size_t plant_index = 0; plant_index < bed.get_plant_count(); ++plant_index) {
        if (const Plant* plant = bed.get_plant(plant_index)) {
            append_plant_catalog_entry(state, *plant, bed_index, plant_index);
        }
    }
}

void resize_action_column_to_contents(QTableWidget* table, int column);

void configure_human_table(QTableWidget* table, bool is_operator, const QString& filter_text) {
    for (int row = 0; row < table->rowCount(); ++row) {
        for (int column = 0; column < table->columnCount(); ++column) {
            if (QTableWidgetItem* item = table->item(row, column)) item->setToolTip(item->text());
        }
        if (!filter_text.isEmpty()) {
            const int columns_to_search = is_operator ? 1 : table->columnCount();
            const QString searchable_text = table_row_search_text(table, row, columns_to_search);
            table->setRowHidden(row, !searchable_text.contains(filter_text, Qt::CaseInsensitive));
        }
    }
    table->resizeColumnsToContents();
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    if (!is_operator) {
        table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
        table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
        table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
        table->setMinimumHeight(260);
    }
    const int actions_column = is_operator ? 2 : 5;
    // Кнопки расположены вертикально: даже в узкой панели они остаются
    // внутри ячейки и не требуют горизонтального расширения таблицы.
    table->setColumnWidth(actions_column, 142);
    table->horizontalHeader()->setSectionResizeMode(actions_column, QHeaderView::Fixed);
    table->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    if (!is_operator) {
        table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    }
    table->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    table->setMinimumWidth(0);
    table->resizeRowsToContents();
    // Keep both management buttons fully visible; resizeRowsToContents can otherwise
    // calculate a smaller height from the text cells and clip the cell widget.
    for (int row = 0; row < table->rowCount(); ++row) {
        int required_height = table->rowHeight(row);
        if (const QWidget* actions = table->cellWidget(row, actions_column)) {
            if (actions->layout()) actions->layout()->activate();
            required_height = std::max(required_height,
                std::max(actions->sizeHint().height(), actions->minimumSizeHint().height()) + 18);
        }
        table->setRowHeight(row, required_height);
    }
    table->setWordWrap(true);
    table->setTextElideMode(Qt::ElideNone);
    table->setAlternatingRowColors(true);
    table->setStyleSheet("QTableWidget { background: #ffffff; alternate-background-color: #f5f8f5; gridline-color: #e1e8e2; border: 1px solid #d2ded4; border-radius: 9px; selection-background-color: #dcefe1; selection-color: #1f4d31; } QTableWidget::item { padding: 4px 5px; border-bottom: 1px solid #edf1ed; } QTableWidget::item:hover { background: #eef6ef; } QHeaderView::section { background: #e8f0e9; color: #294d37; font-weight: 700; padding: 8px 6px; border: none; border-bottom: 1px solid #d4e0d5; }");
}


void apply_list_filter(const QListWidget* list, const QString& needle) {
    if (!list) return;
    for (int index = 0; index < list->count(); ++index) {
        if (QListWidgetItem* item = list->item(index)) {
            item->setHidden(!item->text().contains(needle, Qt::CaseInsensitive));
        }
    }
}

void refresh_primary_storage_widgets(MainWindowState& state) {
    if (auto* list = state.widgets.storage_list_widget_; list) {
        const int previous_scroll = list->verticalScrollBar()->value();
        list->clear();
        for (const auto& [resource, amount] : state.model.storage_.get_contents()) {
            list->addItem(QString("%1: %2 кг").arg(QString::fromStdString(resource)).arg(amount));
        }
        list->verticalScrollBar()->setValue(previous_scroll);
        if (state.widgets.storage_filter_) {
            apply_list_filter(list, state.widgets.storage_filter_->text().trimmed());
        }
    }
    if (state.widgets.storage_capacity_label_) {
        state.widgets.storage_capacity_label_->setText(QString("Склад: %1 / %2 кг")
            .arg(state.model.storage_.get_current_load()).arg(state.model.storage_.get_capacity()));
    }
}

void refresh_additional_warehouse_widgets(MainWindowState& state) {
    for (auto& warehouse : state.model.additional_warehouses_) {
        if (!warehouse.list || !warehouse.capacity_label) continue;
        const int previous_scroll = warehouse.list->verticalScrollBar()->value();
        warehouse.list->clear();
        warehouse.capacity_label->setText(QString("%1: %2 / %3 кг")
            .arg(warehouse.name).arg(warehouse.storage.get_current_load(), 0, 'f', 1)
            .arg(warehouse.storage.get_capacity(), 0, 'f', 1));
        for (const auto& [resource, amount] : warehouse.storage.get_contents()) {
            warehouse.list->addItem(QString("%1: %2 кг")
                .arg(QString::fromStdString(resource)).arg(amount, 0, 'f', 2));
        }
        warehouse.list->verticalScrollBar()->setValue(previous_scroll);
    }
}

void refresh_procurement_widgets(MainWindowState& state) {
    auto* list = state.widgets.procurement_list_widget_;
    if (!list) return;
    const int previous_scroll = list->verticalScrollBar()->value();
    list->clear();
    for (const auto& order : state.runtime.procurement_orders_) {
        const QString timing = order.waiting_for_space
            ? QString("ожидает места")
            : QString("%1 ч").arg(order.remaining_hours, 0, 'f', 1);
        list->addItem(QString("%1 · %2 кг · склад: %3 · %4 · %5")
            .arg(QString::fromStdString(order.resource)).arg(order.amount, 0, 'f', 2)
            .arg(QString::fromStdString(order.destination_warehouse))
            .arg(QString::fromStdString(order.agronomist)).arg(timing));
    }
    if (state.runtime.procurement_orders_.empty()) {
        list->addItem("Активных заказов нет");
    }
    list->verticalScrollBar()->setValue(previous_scroll);
    if (state.widgets.orders_filter_) {
        apply_list_filter(list, state.widgets.orders_filter_->text().trimmed());
    }
}

}

namespace {
int action_column_content_width(const QTableWidget* table, int column) {
    if (!table) return 0;
    int required_width = 0;
    for (int row = 0; row < table->rowCount(); ++row) {
        if (const QWidget* cell = table->cellWidget(row, column)) {
            if (cell->layout()) cell->layout()->activate();
            const QSize content_size = cell->layout()
                ? cell->layout()->sizeHint() : cell->sizeHint();
            required_width = std::max(required_width, content_size.width());
        }
    }
    return required_width > 0 ? required_width + 12 : 0;
}

void resize_action_column_to_contents(QTableWidget* table, int column) {
    if (!table) return;
    const int width = action_column_content_width(table, column);
    if (width <= 0) return;
    table->setColumnWidth(column, width);
    table->horizontalHeader()->setSectionResizeMode(column, QHeaderView::Fixed);
}

QWidget* create_schedule_actions(MainWindowCore* window, Schedule& schedule,
                                 std::size_t index, const Auto_operation& operation) {
    auto* actions = make_parent_owned<QWidget>();
    auto* layout = make_parent_owned<QVBoxLayout>(actions);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    auto* toggle_button = make_parent_owned<QPushButton>(
        operation.is_enabled() ? "Отключить" : "Включить", actions);
    auto* remove_button = make_parent_owned<QPushButton>("Удалить операцию", actions);
    toggle_button->setMinimumWidth(204);
    remove_button->setMinimumWidth(204);
    toggle_button->setMinimumHeight(36);
    remove_button->setMinimumHeight(36);
    toggle_button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    remove_button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    toggle_button->setAttribute(Qt::WA_Hover, true);
    remove_button->setAttribute(Qt::WA_Hover, true);
    toggle_button->setMouseTracking(true);
    remove_button->setMouseTracking(true);
    remove_button->setFocusPolicy(Qt::StrongFocus);
    toggle_button->setStyleSheet(operation.is_enabled()
        ? "QPushButton{background:#fff3dc;color:#80520d;border:1px solid #e8c98f;border-radius:6px;padding:4px 10px;font-weight:600;} QPushButton:hover{background:#ffebc5;}"
        : "QPushButton{background:#e5f2e8;color:#285b38;border:1px solid #b9d5c0;border-radius:6px;padding:4px 10px;font-weight:600;} QPushButton:hover{background:#d7eadc;}");
    remove_button->setStyleSheet(
        "QPushButton { background-color: #fff0ef; color: #963b35;"
        " border: 1px solid #e8c3bf; border-radius: 6px;"
        " padding: 6px 10px; font-weight: 600; }"
        "QPushButton:hover { background-color: #ffd9d5; border-color: #d98f88; }"
        "QPushButton:pressed { background-color: #f5c2bc; }"
        "QPushButton:focus { border: 2px solid #c96e65; }");
    layout->addWidget(toggle_button);
    layout->addWidget(remove_button);
    layout->activate();
    actions->setMinimumSize(layout->sizeHint());
    actions->resize(layout->sizeHint());

    QObject::connect(toggle_button, &QPushButton::clicked, window,
        [window, schedule_ptr = &schedule, index, toggle_button]() {
            auto* item = dynamic_cast<Auto_operation*>(
                schedule_ptr->get_operation(index));
            if (!item) return;
            const bool enabled = !item->is_enabled();
            item->set_enabled(enabled);
            toggle_button->setText(enabled ? "Отключить" : "Включить");
            toggle_button->setStyleSheet(enabled
                ? "QPushButton{background:#fff3dc;color:#80520d;border:1px solid #e8c98f;border-radius:6px;padding:4px 10px;font-weight:600;} QPushButton:hover{background:#ffebc5;}"
                : "QPushButton{background:#e5f2e8;color:#285b38;border:1px solid #b9d5c0;border-radius:6px;padding:4px 10px;font-weight:600;} QPushButton:hover{background:#d7eadc;}");
            PersistenceController::save_schedule_data(*window);
            window->refresh_schedule_view();
        });
    QObject::connect(remove_button, &QPushButton::clicked, window,
        [window, schedule_ptr = &schedule, index]() {
        if (QMessageBox::question(window, "Удаление автооперации",
            "Удалить выбранную автоматическую операцию?") != QMessageBox::Yes) return;
        try {
            const auto removed = schedule_ptr->remove_operation(index);
            PersistenceController::save_schedule_data(*window);
            window->log_business_action(QString("Удалена автооперация «%1»")
                .arg(QString::fromStdString(removed ? removed->get_name() : std::string("без названия"))),
                "Администратор");
            window->refresh_schedule_view();
        } catch (const Greenhouse_exception& error) {
            window->handle_exception(error, "Удаление автооперации");
        }
    });
    return actions;
}

void configure_schedule_table_layout(QTableWidget* table) {
    table->resizeColumnsToContents();
    table->setColumnHidden(6, true);
    table->setColumnHidden(7, true);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    resize_action_column_to_contents(table, 8);
    table->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    table->resizeRowsToContents();

    for (int row = 0; row < table->rowCount(); ++row) {
        int required_height = table->rowHeight(row);
        if (const QWidget* actions = table->cellWidget(row, 8)) {
            if (actions->layout()) actions->layout()->activate();
            const int actions_height = std::max(
                actions->sizeHint().height(),
                actions->minimumSizeHint().height());
            required_height = std::max(required_height, actions_height + 8);
        }
        table->setRowHeight(row, required_height);
    }
}
}

void MainWindowCore::refresh_all_views() {
    refresh_tree();
    refresh_storage_view();
    refresh_equipment_view();
    refresh_humans_view();
    refresh_schedule_view();
    if (state().model.current_selected_bed_) state().model.is_bed_light_on_ = state().model.current_selected_bed_->get_lighting_on();
    if (state().widgets.beds_widget_) {
        state().widgets.beds_widget_->set_bed(state().model.current_selected_bed_,
            state().model.is_bed_light_on_, state().model.time_manager_.get_total_hours());
    }
    refresh_plant_catalog_view();
    if (state().widgets.environment_indicators_) {
        const Bed* bed = state().model.current_selected_bed_;
        double light_intensity = 0.0;
        double moisture = 0.0;
        double soil_ph = 0.0;
        double co2_level = 0.0;
        double temperature = 20.0;
        if (bed != nullptr) {
            light_intensity = bed->get_light_intensity();
            moisture = bed->get_moisture();
            soil_ph = bed->get_soil_ph();
            co2_level = bed->get_co2_level();
            temperature = bed->get_temperature();
        }
        state().widgets.environment_indicators_->set_values(
            light_intensity, moisture, soil_ph, co2_level, temperature);
    }
    PersistenceController::schedule_auto_save(*this);
}

void MainWindowCore::refresh_plant_catalog_view() {
    auto* catalog = state().widgets.plant_catalog_widget_;
    if (!catalog) return;
    if (state().widgets.plant_collect_button_) state().widgets.plant_collect_button_->setEnabled(false);
    if (state().widgets.plant_remove_button_) state().widgets.plant_remove_button_->setEnabled(false);

    const int previous_row = catalog->currentRow();
    const int previous_scroll = catalog->verticalScrollBar()->value();
    int selected_bed_index = -1;
    QString selected_plant_id;
    if (const QListWidgetItem* selected = catalog->currentItem()) {
        selected_bed_index = selected->data(Qt::UserRole).toInt();
        selected_plant_id = selected->data(Qt::UserRole + 2).toString();
    }
    catalog->clear();

    if (const Greenhouse* greenhouse = state().model.greenhouse_) {
        for (std::size_t index = 0; index < greenhouse->get_bed_count(); ++index) {
            if (const Bed* bed = greenhouse->get_bed(index)) append_bed_catalog_entries(state(), *bed, index);
        }
    }
    apply_plant_catalog_filter(catalog, state().widgets.plant_filter_);

    if (catalog->count() == 0) {
        clear_plant_catalog_details(state());
    } else {
        int restored_row = find_plant_catalog_row(catalog, selected_bed_index, selected_plant_id);
        if (restored_row < 0) restored_row = std::clamp(previous_row, 0, catalog->count() - 1);
        catalog->setCurrentRow(restored_row);
    }
    catalog->verticalScrollBar()->setValue(previous_scroll);
}

void MainWindowCore::refresh_tree() {
    auto* tree = state().widgets.tree_widget_;
    const Greenhouse* greenhouse = state().model.greenhouse_;
    if (!tree) return;

    const int previous_scroll = tree->verticalScrollBar()->value();
    tree->clear();
    auto* root = make_parent_owned<QTreeWidgetItem>(tree);
    root->setText(0, "ТЕПЛИЦА");
    root->setData(0, Qt::UserRole + 10, QString("greenhouse"));
    if (greenhouse) append_bed_tree_items(root, *greenhouse);
    tree->expandItem(root);
    tree->verticalScrollBar()->setValue(previous_scroll);
    update_greenhouse_summary(state());
    if (state().widgets.greenhouse_area_map_) state().widgets.greenhouse_area_map_->update();
}

void MainWindowCore::refresh_storage_view() {
    refresh_primary_storage_widgets(state());
    refresh_additional_warehouse_widgets(state());
    refresh_procurement_widgets(state());
}

void MainWindowCore::refresh_equipment_view() {
    auto* list = state().widgets.equipment_list_widget_;
    if (!list) return;
    const Greenhouse* greenhouse = state().model.greenhouse_;
    if (!greenhouse) {
        list->clear();
        return;
    }

    const int previous_scroll = list->verticalScrollBar()->value();
    const int previous_row = list->currentRow();
    const qulonglong previous_equipment_index = list->currentItem()
        ? list->currentItem()->data(Qt::UserRole + 3).toULongLong()
        : std::numeric_limits<qulonglong>::max();
    list->clear();
    for (std::size_t index = 0; index < greenhouse->get_equipment_count(); ++index) {
        if (const Equipment* equipment = greenhouse->get_equipment(index))
            populate_equipment_row(*this, state(), *equipment, index);
    }

    int restored_row = find_equipment_row(list, previous_equipment_index);
    if (restored_row < 0 && previous_row >= 0 && previous_row < list->count()) restored_row = previous_row;
    if (restored_row >= 0) list->setCurrentRow(restored_row);
    list->verticalScrollBar()->setValue(previous_scroll);
    apply_list_filter(list, state().widgets.equipment_filter_ ?
        state().widgets.equipment_filter_->text().trimmed() : QString());
    PersistenceController::schedule_auto_save(*this);
}

void MainWindowCore::refresh_humans_view() {
    auto* operators = state().widgets.operators_table_widget_;
    auto* agronomists = state().widgets.agronomists_table_widget_;
    if (!operators || !agronomists) return;

    const int operators_scroll = operators->verticalScrollBar()->value();
    const int agronomists_scroll = agronomists->verticalScrollBar()->value();
    operators->setRowCount(0);
    agronomists->setRowCount(0);

    const bool can_remove_humans = current_operator_is_admin(state());
    const int current_year = QDate::currentDate().year();
    for (std::size_t index = 0; index < state().model.humans_.size(); ++index) {
        const Human* human = state().model.humans_[index].get();
        if (!human) continue;

        const bool is_operator = human->get_role() == "Operator";
        QTableWidget* destination = is_operator ? operators : agronomists;
        QString status;
        if (!is_operator) {
            const int rest_seconds = MainWindowRuntimeSupport::agronomist_rest_seconds(state(), human->get_full_name());
            const bool repairing = MainWindowRuntimeSupport::is_agronomist_repairing(state(), human->get_full_name());
            status = agronomist_status_text(state(), *human, rest_seconds, repairing);
        }
        const HumanTableRowOptions row_options{
            current_year, is_operator, can_remove_humans,
            state().model.current_operator_name_, status};
        append_human_table_row(destination, *human, index, row_options, this);
    }

    const QString operator_filter = state().widgets.operators_filter_
        ? state().widgets.operators_filter_->text().trimmed() : QString();
    const QString agronomist_filter = state().widgets.agronomists_filter_
        ? state().widgets.agronomists_filter_->text().trimmed() : QString();
    configure_human_table(operators, true, operator_filter);
    configure_human_table(agronomists, false, agronomist_filter);
    operators->verticalScrollBar()->setValue(operators_scroll);
    agronomists->verticalScrollBar()->setValue(agronomists_scroll);
}

void MainWindowCore::refresh_schedule_view() {
    auto* table = state().widgets.schedule_table_widget_;
    if (!table) return;

    const int previous_scroll = table->verticalScrollBar()->value();
    const auto operation_count = state().model.schedule_.get_operation_count();
    table->setRowCount(static_cast<int>(operation_count));

    for (std::size_t index = 0; index < operation_count; ++index) {
        const auto* operation = dynamic_cast<const Auto_operation*>(
            state().model.schedule_.get_operation(index));
        if (!operation) continue;
        populate_schedule_table_row(table, static_cast<int>(index),
            schedule_row_values(*operation, state().model.greenhouse_));
        table->setCellWidget(static_cast<int>(index), 8,
            create_schedule_actions(this, state().model.schedule_, index, *operation));
    }

    configure_schedule_table_layout(table);
    if (state().widgets.schedule_filter_) {
        apply_table_text_filter(table, state().widgets.schedule_filter_->text().trimmed());
    }
    table->verticalScrollBar()->setValue(previous_scroll);
}

void MainWindowCore::handle_tree_item_clicked(QTreeWidgetItem *item, int column) {
    Q_UNUSED(column)
    if (!item || !state().model.greenhouse_) return;
    const QString kind = item->data(0, Qt::UserRole + 10).toString();
    if (kind == "greenhouse") {
        item->setExpanded(!item->isExpanded());
        if (state().model.greenhouse_->get_bed_count() > 0) {
            state().model.current_selected_bed_ = state().model.greenhouse_->get_bed(0);
            state().model.is_bed_light_on_ = state().model.current_selected_bed_->get_lighting_on();
            if (state().widgets.beds_widget_) {
        state().widgets.beds_widget_->set_bed(state().model.current_selected_bed_,
            state().model.is_bed_light_on_, state().model.time_manager_.get_total_hours());
    }
            if (state().widgets.greenhouse_area_map_) state().widgets.greenhouse_area_map_->update();
            if (state().widgets.tab_widget_) state().widgets.tab_widget_->setCurrentWidget(state().widgets.beds_widget_);
        }
        return;
    }
    const int bed_index = item->data(0, Qt::UserRole).toInt();
    if (bed_index < 0 || static_cast<std::size_t>(bed_index) >= state().model.greenhouse_->get_bed_count()) return;
    state().model.current_selected_bed_ = state().model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
    state().model.is_bed_light_on_ = state().model.current_selected_bed_->get_lighting_on();
    if (state().widgets.beds_widget_) {
        state().widgets.beds_widget_->set_bed(state().model.current_selected_bed_,
            state().model.is_bed_light_on_, state().model.time_manager_.get_total_hours());
    }
    if (state().widgets.tab_widget_) state().widgets.tab_widget_->setCurrentWidget(state().widgets.beds_widget_);
    if (state().widgets.greenhouse_area_map_) state().widgets.greenhouse_area_map_->update();
    if (kind == "plant") {
        const int plant_index = item->data(0, Qt::UserRole + 1).toInt();
        if (plant_index < 0 || static_cast<std::size_t>(plant_index) >= state().model.current_selected_bed_->get_plant_count()) return;
        const Plant* plant = state().model.current_selected_bed_->get_plant(static_cast<std::size_t>(plant_index));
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
    Bed* bed = state().model.current_selected_bed_;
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

namespace {
void show_plant_requirements(QWidget* parent, const Plant& plant) {
    const QString details = QString(
        "Требования культуры: %1\n\n"
        "Оптимальная температура: %2 °C\n"
        "Оптимальная влажность: %3 %\n"
        "Оптимальная освещённость: %4 %\n"
        "Оптимальный pH почвы: %5\n"
        "Оптимальный CO₂: %6 ppm\n"
        "Потребность в воде: %7 л на растение\n\n"
        "Эти значения определяются типом культуры и доступны только для просмотра.")
        .arg(QString::fromStdString(plant.get_type()))
        .arg(plant.get_optimal_temperature(), 0, 'f', 1)
        .arg(plant.get_optimal_humidity(), 0, 'f', 1)
        .arg(plant.get_optimal_light_intensity(), 0, 'f', 1)
        .arg(plant.get_optimal_ph(), 0, 'f', 1)
        .arg(plant.get_optimal_co2(), 0, 'f', 0)
        .arg(plant.get_water_requirement(), 0, 'f', 2);
    QMessageBox::information(parent, "Требования растения", details);
}

void show_plant_characteristics(QWidget* parent, const Plant& plant) {
    QMessageBox::information(parent, "Характеристики растения",
        QString("Культура: %1\nСтадия: %2\nЗдоровье: %3%\nВысота: %4 м\nПлощадь: %5 м²\nВода: %6")
            .arg(QString::fromStdString(plant.get_type()))
            .arg(QString::fromStdString(growth_stage_to_string(plant.get_stage())))
            .arg(plant.get_current_health(), 0, 'f', 1)
            .arg(plant.get_height(), 0, 'f', 2)
            .arg(plant.get_occupied_area(), 0, 'f', 2)
            .arg(plant.get_water_requirement(), 0, 'f', 2));
}

void remove_dead_plant(MainWindowCore& window, MainWindowState& state, int plant_index, const Plant& plant) {
    Bed* bed = state.model.current_selected_bed_;
    if (!bed || !MainWindowRuntimeSupport::ensure_bed_agronomist_available(window, state, bed)) return;
    if (!plant.get_is_dead()) {
        QMessageBox::information(&window, "Удаление сгнившего растения", "Это растение ещё не погибло.");
        return;
    }
    const QString plant_type = QString::fromStdString(plant.get_type());
    bed->remove_plant(static_cast<std::size_t>(plant_index));
    window.log("Сгнившее растение удалено с грядки.");
    window.log_business_action("Удалено сгнившее растение «" + plant_type + "»");
    MainWindowRuntimeSupport::register_agronomist_action(window, state, bed->get_agronomist_name());
    window.refresh_all_views();
}

void collect_mature_plant(MainWindowCore& window, MainWindowState& state, int plant_index, const Plant& plant) {
    Bed* bed = state.model.current_selected_bed_;
    if (!bed || !MainWindowRuntimeSupport::ensure_bed_agronomist_available(window, state, bed)) return;
    if (!plant.get_is_mature() || plant.get_is_dead()) {
        QMessageBox::information(&window, "Сбор урожая", "Растение ещё не готово к сбору.");
        return;
    }
    const QString plant_type = QString::fromStdString(plant.get_type());
    try {
        Storage* destination = &state.model.storage_;
        const QString warehouse_name = QString::fromStdString(bed->get_product_warehouse_name());
        if (warehouse_name != "Основной склад") {
            const auto found = std::find_if(state.model.additional_warehouses_.begin(),
                state.model.additional_warehouses_.end(),
                [&warehouse_name](const MainWindowWarehouse& item) { return item.name == warehouse_name; });
            if (found != state.model.additional_warehouses_.end()) destination = &found->storage;
        }
        Bed_care_service{}.collect_plant(*bed, static_cast<std::size_t>(plant_index),
            *destination, 1.5);
        window.log("Растение собрано и отправлено на склад «" + warehouse_name + "».");
        window.log_business_action("Сбор отдельного растения «" + plant_type + "»");
        MainWindowRuntimeSupport::register_agronomist_action(window, state, bed->get_agronomist_name());
        window.refresh_all_views();
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_exception& error) {
        window.handle_exception(error, "Сбор урожая");
    } catch (const std::filesystem::filesystem_error& error) {
        window.handle_exception(error, "Сбор урожая: ошибка пути");
    }
}
}

void MainWindowCore::handle_plant_lifecycle_action(int plant_index, const Plant& plant,
                                                    const QString& action) {
    if (action == "requirements") {
        show_plant_requirements(this, plant);
        return;
    }
    if (action == "info") {
        show_plant_characteristics(this, plant);
        return;
    }
    if (action == "remove_rotten") {
        remove_dead_plant(*this, state(), plant_index, plant);
        return;
    }
    if (action == "collect") collect_mature_plant(*this, state(), plant_index, plant);
}

namespace {
template <typename EquipmentType>
EquipmentType* choose_operational_equipment(QWidget* parent, Greenhouse* greenhouse,
        const QString& dialog_title, const QString& prompt, const QString& missing_message) {
    QStringList names;
    std::vector<EquipmentType*> candidates;
    if (greenhouse) {
        for (std::size_t index = 0; index < greenhouse->get_equipment_count(); ++index) {
            auto* candidate = dynamic_cast<EquipmentType*>(greenhouse->get_equipment(index));
            if (!candidate || candidate->get_is_broken() || candidate->get_repair_in_progress()) continue;
            names << QString::fromStdString(candidate->get_name());
            candidates.push_back(candidate);
        }
    }
    if (candidates.empty())
        throw Invalid_argument_exception("equipment", missing_message.toUtf8().toStdString());
    bool accepted = false;
    const QString selected_name = QInputDialog::getItem(parent, dialog_title, prompt, names, 0, false, &accepted);
    if (!accepted || selected_name.isEmpty()) return nullptr;
    const int selected_index = names.indexOf(selected_name);
    if (selected_index < 0 || static_cast<std::size_t>(selected_index) >= candidates.size()) return nullptr;
    return candidates[static_cast<std::size_t>(selected_index)];
}

bool water_single_plant(MainWindowCore& window, MainWindowState& state, Bed& bed, Plant& plant) {
    auto* pump = choose_operational_equipment<Watering_equipment>(&window,
        state.model.greenhouse_, "Выбор системы полива", "Выберите систему полива:",
        "Для полива растения нужна исправная система полива.");
    if (!pump) return false;
    const double dose = pump->get_resource_consumption();
    Storage& storage = state.model.storage_;
    if (pump->get_resource_left() + storage.get_amount("Вода") + 1e-9 < dose)
        throw Invalid_argument_exception("watering_resource", "Недостаточно воды для выбранного растения.");
    if (pump->get_resource_left() + 1e-9 < dose) {
        const double refill = dose - pump->get_resource_left();
        pump->add_resource(refill);
        storage.remove("Вода", refill);
    }
    pump->turn_on();
    pump->water(dose);
    Bed_care_service{}.water_plant(bed, plant, dose);
    const QString plant_type = QString::fromStdString(plant.get_type());
    window.log(QString("Растение полито. Израсходовано %1 л воды.").arg(dose, 0, 'f', 2));
    window.log_business_action(QString("Полив отдельного растения «%1»: %2 л")
        .arg(plant_type).arg(dose, 0, 'f', 2), "Агроном");
    return true;
}

bool fertilize_single_plant(MainWindowCore& window, MainWindowState& state, Bed& bed, Plant& plant) {
    auto* dispenser = choose_operational_equipment<Fertilizer_equipment>(&window,
        state.model.greenhouse_, "Выбор дозатора", "Выберите дозатор удобрений:",
        "Для подкормки отдельного растения нужен исправный дозатор удобрений.");
    if (!dispenser) return false;
    const double configured_dose = dispenser->get_resource_consumption();
    const double default_dose = configured_dose > 0.0 ? configured_dose : 0.10;
    bool accepted = false;
    const double dose = QInputDialog::getDouble(&window, "Разовая доза удобрения",
        "Количество удобрения для одного растения (кг):", default_dose, 0.01, 100.0, 2, &accepted);
    if (!accepted) return false;
    Storage& storage = state.model.storage_;
    if (dispenser->get_resource_left() + storage.get_amount("Удобрение") + 1e-9 < dose)
        throw Invalid_argument_exception("fertilizer_stock", "Недостаточно удобрения для выбранного растения.");
    if (dispenser->get_resource_left() + 1e-9 < dose) {
        const double refill = dose - dispenser->get_resource_left();
        dispenser->add_resource(refill);
        storage.remove("Удобрение", refill);
    }
    dispenser->turn_on();
    dispenser->fertilize(dose);
    Bed_care_service{}.fertilize_plant(bed, plant, 10.0, dose);
    const QString plant_type = QString::fromStdString(plant.get_type());
    window.log(QString("Растение удобрено: %1 кг. Ускорение роста — %2 ч.")
        .arg(dose, 0, 'f', 2).arg(dose, 0, 'f', 2));
    window.log_business_action(QString("Удобрение отдельного растения «%1»: %2 кг")
        .arg(plant_type).arg(dose, 0, 'f', 2), "Агроном");
    return true;
}
}

void MainWindowCore::handle_plant_care_action(Plant& plant, const QString& action) {
    Bed* bed = state().model.current_selected_bed_;
    if (!bed || (action != "water" && action != "fertilize")) return;
    if (bed->get_agronomist_name().empty()) {
        QMessageBox::warning(this, "Не назначен агроном", "Назначьте агронома этой грядке.");
        return;
    }
    if (!MainWindowRuntimeSupport::ensure_bed_agronomist_available(*this, state(), bed)) return;
    if (action == "water" && bed->get_moisture() >= 100.0) {
        QMessageBox::information(this, "Полив заблокирован",
            "Эта функция заблокирована, т.к. несет вред растениям.");
        return;
    }
    try {
        if (const bool completed = action == "water"
                ? water_single_plant(*this, state(), *bed, plant)
                : fertilize_single_plant(*this, state(), *bed, plant); !completed) return;
        MainWindowRuntimeSupport::register_agronomist_action(*this, state(), bed->get_agronomist_name());
        refresh_all_views();
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Операция с растением");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Операция с растением: ошибка пути");
    }
}

namespace {
void execute_watering_operation(Bed& bed, Equipment* equipment, double effect, Storage& storage) {
    Q_UNUSED(effect)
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
        watering->turn_off();
    }
    const auto* watering = dynamic_cast<const Watering_equipment*>(equipment);
    const double moisture_delta = watering ? watering->get_resource_consumption() : 0.0;
    bed.set_moisture(std::min(100.0, bed.get_moisture() + moisture_delta));
}

void execute_fertilizer_operation(Bed& bed, Equipment* equipment, double effect, Storage& storage) {
    Q_UNUSED(effect)
    auto* fertilizer = dynamic_cast<Fertilizer_equipment*>(equipment);
    if (!fertilizer)
        throw Invalid_argument_exception("schedule_operation", "Для автоудобрения необходимо выбрать исправный дозатор удобрений.");
    if (fertilizer->get_is_broken() || fertilizer->get_repair_in_progress())
        throw Invalid_argument_exception("fertilizer_equipment", "Дозатор удобрений неисправен или находится на ремонте.");
    std::size_t fertilizable_plants = 0;
    for (std::size_t i = 0; i < bed.get_plant_count(); ++i) {
        const Plant* plant = bed.get_plant(i);
        if (plant && !plant->get_is_dead() && !plant->get_is_mature()) ++fertilizable_plants;
    }
    if (fertilizable_plants == 0)
        throw Invalid_argument_exception("fertilizer_stock", "Автоудобрение отменено: на грядке нет растений, которым нужна подкормка.");

    // Расход оборудования задаётся на одно растение: 1 кг удобрения даёт 1 час ускорения.
    const double dose_per_plant = fertilizer->get_resource_consumption();
    if (!std::isfinite(dose_per_plant) || dose_per_plant <= 0.0)
        throw Invalid_argument_exception("fertilizer_dose", "У дозатора должна быть задана положительная разовая доза на растение.");
    const double total_dose = dose_per_plant * static_cast<double>(fertilizable_plants);
    if (storage.get_amount("Удобрение") + 1e-9 < total_dose)
        throw Invalid_argument_exception("fertilizer_stock", "Автоудобрение невозможно: на складе недостаточно удобрения для всей грядки. Требуется " + std::to_string(total_dose) + " кг.");
    if (fertilizer->get_resource_left() + storage.get_amount("Удобрение") + 1e-9 < total_dose)
        throw Invalid_argument_exception("fertilizer_stock", "Автоудобрение невозможно: общего запаса дозатора и склада не хватает на всю грядку.");
    if (fertilizer->get_resource_left() + 1e-9 < total_dose) {
        const double refill = total_dose - fertilizer->get_resource_left();
        fertilizer->add_resource(refill);
        storage.remove("Удобрение", refill);
    }

    fertilizer->turn_on();
    fertilizer->fertilize(total_dose);
    fertilizer->turn_off();
    for (std::size_t index = 0; index < bed.get_plant_count(); ++index) {
        Plant* plant = bed.get_plant(index);
        if (plant && !plant->get_is_dead() && !plant->get_is_mature())
            plant->accelerate_growth(dose_per_plant);
    }
}

void execute_ventilation_operation(Equipment* equipment, bool turn_on) {
    if (equipment == nullptr) {
        throw Invalid_argument_exception("schedule_operation", "Для автооперации вентиляции выберите вентиляционную установку.");
    }
    auto* ventilation = dynamic_cast<Ventilation_equipment*>(equipment);
    if (ventilation == nullptr) {
        throw Invalid_argument_exception("schedule_operation", "Выбрано несовместимое оборудование для вентиляции.");
    }
    if (ventilation->get_is_broken() || ventilation->get_repair_in_progress())
        throw Invalid_argument_exception("ventilation_equipment", "Вентиляция неисправна или находится на ремонте.");
    if (turn_on) ventilation->turn_on();
    else ventilation->turn_off();
}

double current_greenhouse_light(const MainWindowState& state, double fallback) {
    const Greenhouse* greenhouse = state.model.greenhouse_;
    if (!greenhouse) return fallback;
    for (std::size_t index = 0; index < greenhouse->get_equipment_count(); ++index) {
        const auto* sensor = dynamic_cast<const Light_sensor*>(greenhouse->get_equipment(index));
        if (!sensor) continue;
        if (const double measured = sensor->get_last_value(); measured > 0.0) return measured;
        break;
    }
    return fallback;
}

void execute_lighting_operation(Bed& bed, Equipment* equipment,
                                const QString& type, MainWindowState& state) {
    const bool turn_on = type == "LightingOn";
    if (equipment == nullptr)
        throw Invalid_argument_exception("schedule_operation", "Для автооперации освещения обязательно выберите лампу.");
    auto* lighting = dynamic_cast<Lighting*>(equipment);
    if (lighting == nullptr)
        throw Invalid_argument_exception("schedule_operation", "Выбрано несовместимое оборудование: требуется осветительная лампа.");
    if (lighting->get_is_broken() || lighting->get_repair_in_progress())
        throw Invalid_argument_exception("lighting_equipment", "Осветительная лампа неисправна или находится на ремонте.");
    if (turn_on) lighting->turn_on();
    else lighting->turn_off();
    if (turn_on) {
        const double greenhouse_light = current_greenhouse_light(state, bed.get_light_intensity());
        bed.set_light_intensity((bed.get_light_intensity() + greenhouse_light) / 2.0);
    }
    bed.set_lighting_on(turn_on);
    if (state.model.current_selected_bed_ == &bed) state.model.is_bed_light_on_ = turn_on;
}

void execute_temperature_control(Bed& bed, Equipment* equipment, double target) {
    auto* conditioner = dynamic_cast<Air_conditioner*>(equipment);
    if (!conditioner)
        throw Invalid_argument_exception("schedule_operation", "Для настройки температуры нужен кондиционер.");
    if (conditioner->get_is_broken() || conditioner->get_repair_in_progress())
        throw Invalid_argument_exception("equipment", "Кондиционер неисправен или находится на ремонте.");
    bed.set_target_temperature(target);
    conditioner->set_target_temperature(target);
    conditioner->turn_on();
}

CO2_generator* find_operational_co2_generator(Greenhouse& greenhouse) {
    for (std::size_t index = 0; index < greenhouse.get_equipment_count(); ++index) {
        auto* candidate = dynamic_cast<CO2_generator*>(greenhouse.get_equipment(index));
        if (candidate && !candidate->get_is_broken() && !candidate->get_repair_in_progress())
            return candidate;
    }
    return nullptr;
}

void execute_co2_control(Bed& bed, Equipment* equipment, double target, Greenhouse& greenhouse) {
    auto* regulator = dynamic_cast<CO2_regulator*>(equipment);
    if (!regulator)
        throw Invalid_argument_exception("schedule_operation", "Для настройки CO₂ нужен регулятор CO₂.");
    if (regulator->get_is_broken() || regulator->get_repair_in_progress())
        throw Invalid_argument_exception("equipment", "Регулятор CO₂ неисправен или находится на ремонте.");
    CO2_generator* generator = find_operational_co2_generator(greenhouse);
    if (!generator)
        throw Invalid_argument_exception("schedule_operation", "Для автонастройки CO₂ нужен исправный генератор CO₂.");
    bed.set_target_co2(target);
    regulator->set_target_co2(target);
    generator->turn_on();
    regulator->turn_on();
}

void defer_failed_schedule_operation(MainWindowCore& window, MainWindowState& state,
        const QString& name, const QString& reason, int bed_index, int equipment_index) {
    QDialog dialog(&window);
    dialog.setWindowTitle("Автооперация не выполнена");
    dialog.setMinimumWidth(440);
    auto* layout = make_parent_owned<QVBoxLayout>(&dialog);
    auto* explanation = make_parent_owned<QLabel>(
        QString("<b>Операция «%1» не может быть выполнена.</b><br><br>%2<br><br>Исправьте указанную проблему. Можно задать отсрочку следующей попытки.")
            .arg(name.toHtmlEscaped(), reason.toHtmlEscaped()), &dialog);
    explanation->setWordWrap(true);
    explanation->setTextFormat(Qt::RichText);
    layout->addWidget(explanation);
    auto* delay = make_parent_owned<QDoubleSpinBox>(&dialog);
    delay->setRange(0.1, 100000.0);
    delay->setDecimals(1);
    delay->setValue(1.0);
    delay->setSuffix(" игровых часов");
    layout->addWidget(make_parent_owned<QLabel>("Отсрочка до следующей попытки:", &dialog));
    layout->addWidget(delay);
    auto* buttons = make_parent_owned<QDialogButtonBox>(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Отложить");
    buttons->button(QDialogButtonBox::Cancel)->setText("Закрыть");
    auto* disable_button = make_parent_owned<QPushButton>("Отключить автооперацию", &dialog);
    disable_button->setStyleSheet("QPushButton{background:#fff0ef;color:#963b35;border:1px solid #e8c3bf;border-radius:6px;padding:7px 12px;font-weight:600;} QPushButton:hover{background:#ffe1de;}");
    buttons->addButton(disable_button, QDialogButtonBox::DestructiveRole);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(disable_button, &QPushButton::clicked, &dialog, [&dialog]() { dialog.setProperty("disable_operation", true); dialog.accept(); });
    if (dialog.exec() != QDialog::Accepted) {
        window.refresh_schedule_view();
        return;
    }

    const std::string operation_name = name.toStdString();
    for (std::size_t index = 0; index < state.model.schedule_.get_operation_count(); ++index) {
        auto* operation = dynamic_cast<Auto_operation*>(state.model.schedule_.get_operation(index));
        if (!operation || operation->get_name() != operation_name ||
            operation->get_bed_index() != bed_index || operation->get_equipment_index() != equipment_index) continue;
        if (dialog.property("disable_operation").toBool()) operation->set_enabled(false);
        else operation->defer_next_run(delay->value());
        PersistenceController::save_schedule_data(window);
        break;
    }
    window.refresh_schedule_view();
}

void execute_schedule_operation(const QString& type, Bed& bed, Equipment* equipment,
                                int equipment_index, double effect, MainWindowState& state) {
    Greenhouse& greenhouse = *state.model.greenhouse_;
    if (type == "Watering") {
        execute_watering_operation(bed, equipment, effect, state.model.storage_);
        return;
    }
    if (type == "Fertilizer") {
        execute_fertilizer_operation(bed, equipment, effect, state.model.storage_);
        return;
    }
    if (type == "TemperatureControl") {
        execute_temperature_control(bed, equipment, effect);
        return;
    }
    if (type == "CO2Control") {
        execute_co2_control(bed, equipment, effect, greenhouse);
        return;
    }
    if (type == "VentilationOn" || type == "VentilationOff" || type == "VentilationControl") {
        const bool turn_on = type == "VentilationOn" ||
            (type == "VentilationControl" && effect >= 0.5);
        execute_ventilation_operation(equipment, turn_on);
        return;
    }
    if (type == "PassiveEquipmentOn") {
        if (!equipment || equipment->get_is_broken() || equipment->get_repair_in_progress())
            throw Invalid_argument_exception("passive_equipment", "Пассивное оборудование отсутствует, неисправно или ремонтируется.");
        equipment->turn_on();
        const double duration = std::clamp(effect, 1.0, 300.0);
        state.runtime.passive_equipment_off_at_[equipment_index] =
            state.model.time_manager_.get_total_hours() + duration;
        return;
    }
    if (type == "LightingOn" || type == "LightingOff") {
        execute_lighting_operation(bed, equipment, type, state);
        return;
    }
    throw Invalid_argument_exception("schedule_operation", "Неизвестный тип автоматической операции.");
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
        Greenhouse* greenhouse = state().model.greenhouse_;
        if (!greenhouse || (type == "PassiveEquipmentOn"
            ? greenhouse->get_bed_count() == 0
            : (bed_index < 0 || static_cast<std::size_t>(bed_index) >= greenhouse->get_bed_count()))) {
            throw Invalid_argument_exception("schedule_operation", "Целевая грядка больше не существует.");
        }
        Bed* bed = greenhouse->get_bed(type == "PassiveEquipmentOn" ? 0u : static_cast<std::size_t>(bed_index));
        if (!bed)
            throw Invalid_argument_exception("schedule_operation", "Целевая грядка больше не существует.");
        if (equipment_index >= 0 &&
            static_cast<std::size_t>(equipment_index) < greenhouse->get_equipment_count()) {
            equipment = greenhouse->get_equipment(static_cast<std::size_t>(equipment_index));
        }
        if (type == "Watering" &&
            (!bed || !std::isfinite(effect) || effect < 0.0 || bed->get_moisture() >= 100.0)) {
            throw Invalid_argument_exception("schedule_operation", "Эта функция заблокирована, т.к. несет вред растениям.");
        }
        if (!equipment) {
            throw Invalid_argument_exception("schedule_operation", "Автооперация не может быть выполнена: необходимое оборудование отсутствует или не выбрано.");
        }
        if (!std::isfinite(energy_cost) || energy_cost < 0.0 ||
            greenhouse->get_current_energy() + 1e-9 < energy_cost) {
            throw Insufficient_energy_exception(energy_cost, greenhouse->get_current_energy());
        }

        execute_schedule_operation(type, *bed, equipment, equipment_index, effect, state());
        // Одноразовые операции списывают энергию при запуске. Постоянные устройства
        // расходуют её по игровому времени внутри Greenhouse::update().
        if (type == "Watering" || type == "Fertilizer") greenhouse->consume_energy(energy_cost);
        log(QString("Автооперация '%1' выполнена.").arg(name));
        if (state().model.act_log_) {
            state().model.act_log_->log_action("Автоматизация",
                state().model.current_operator_name_.toUtf8().toStdString(),
                "Выполнена операция: " + name.toUtf8().toStdString());
        }
        refresh_equipment_view();
        refresh_all_views();
    } catch (const Greenhouse_exception& error) {
        if (equipment) equipment->set_is_on(false);
        const QString reason = QString::fromUtf8(error.what());
        log(QString("Не удалось выполнить автооперацию '%1': %2").arg(name, reason));
        defer_failed_schedule_operation(*this, state(), name, reason, bed_index, equipment_index);
    }
}
