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

void MainWindowCore::show_selected_plant(int row) {
    if (state_.model.greenhouse_ == nullptr || row < 0) return;
    const QListWidgetItem* item = state_.widgets.plant_catalog_widget_->item(row);
    if (item == nullptr) return;
    const int bed_index = item->data(Qt::UserRole).toInt();
    const int plant_index = item->data(Qt::UserRole + 1).toInt();
    if (bed_index < 0 || plant_index < 0 ||
        static_cast<std::size_t>(bed_index) >= state_.model.greenhouse_->get_bed_count()) return;
    const Bed* bed = state_.model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
    const Plant* plant = bed != nullptr && static_cast<std::size_t>(plant_index) < bed->get_plant_count()
        ? bed->get_plant(static_cast<std::size_t>(plant_index)) : nullptr;
    if (plant == nullptr) return;

    QString plant_state;
    if (plant->get_is_dead()) {
        plant_state = "Сгнило";
    } else if (plant->get_is_mature()) {
        plant_state = "Взрослое растение — можно собрать";
    } else {
        plant_state = QString::fromStdString(growth_stage_to_string(plant->get_stage()));
    }
    const QString culture_name = QString::fromStdString(plant->get_type()).toHtmlEscaped();
    const QString stage_name = QString::fromStdString(growth_stage_to_string(plant->get_stage())).toHtmlEscaped();
    QString state_color = "#477da5";
    if (plant->get_is_dead()) {
        state_color = "#a64b45";
    } else if (plant->get_is_mature()) {
        state_color = "#347b4b";
    }
    const QString progress = QString::number(
        std::clamp(plant->get_stage_progress() * 100.0, 0.0, 100.0), 'f', 1);
    state_.widgets.plant_details_label_->setText(QString(
        "<div style='font-size:19px;font-weight:700;color:#203b2a'>%1</div>"
        "<div style='margin:5px 0 12px;color:%2;font-weight:700'>● %3</div>"
        "<table width='100%' cellspacing='7'>"
        "<tr><td><b>Здоровье</b><br><span style='font-size:16px'>%4%</span></td><td><b>Высота</b><br><span style='font-size:16px'>%5 см</span></td><td><b>Прогресс стадии</b><br><span style='font-size:16px'>%6%</span></td></tr>"
        "<tr><td colspan='3'><div style='height:8px;background:#dce8dc;border-radius:4px'><div style='height:8px;width:%6%;background:#5b9b68;border-radius:4px'></div></div></td></tr>"
        "<tr><td><b>Стадия</b><br>%7</td><td><b>До созревания</b><br>%8 ч</td><td><b>Требование к воде</b><br>%9%</td></tr>"
        "</table><hr style='border:0;border-top:1px solid #dce8dc'>"
        "<b>Оптимальные условия выращивания</b><br>"
        "Температура: %10 °C&nbsp;&nbsp; · &nbsp;&nbsp;Влажность: %11%<br>"
        "Кислотность почвы (pH): %12&nbsp;&nbsp; · &nbsp;&nbsp;CO₂: %13 ppm<br>"
        "Скорость роста: %14<br>Занимаемая площадь: %15 м²")
        .arg(culture_name, state_color, plant_state)
        .arg(plant->get_current_health(), 0, 'f', 1)
        .arg(plant->get_height(), 0, 'f', 1).arg(progress).arg(stage_name)
        .arg(plant->get_hours_until_mature(), 0, 'f', 1)
        .arg(plant->get_water_requirement(), 0, 'f', 1)
        .arg(plant->get_optimal_temperature(), 0, 'f', 1)
        .arg(plant->get_optimal_humidity(), 0, 'f', 1)
        .arg(plant->get_optimal_ph(), 0, 'f', 1)
        .arg(plant->get_optimal_co2(), 0, 'f', 0)
        .arg(plant->get_culture_growth_speed(), 0, 'f', 2)
        .arg(plant->get_occupied_area(), 0, 'f', 2));

    if (state_.widgets.plant_collect_button_ != nullptr) {
        state_.widgets.plant_collect_button_->setEnabled(plant->get_is_mature() && !plant->get_is_dead());
    }
    if (state_.widgets.plant_remove_button_ != nullptr) {
        state_.widgets.plant_remove_button_->setEnabled(plant->get_is_dead());
    }
    const QString visual_id = QString::fromStdString(plant->get_visual_id());
    QString suffix = "_begin.jpg";
    if (plant->get_is_dead()) {
        suffix = "_died.jpg";
    } else if (plant->get_is_mature()) {
        suffix = "_adult.jpg";
    }
    QString image_path = QDir(state_.paths.current_save_folder_).filePath(
        "visuals/plants/" + visual_id + "/" + visual_id + suffix);
    if (!QFileInfo::exists(image_path)) {
        image_path = QDir(QCoreApplication::applicationDirPath()).filePath(
            "visuals/plants/" + visual_id + "/" + visual_id + suffix);
    }
    const QPixmap pixmap(image_path);
    if (!pixmap.isNull()) {
        state_.widgets.plant_visual_label_->setPixmap(
            pixmap.scaled(640, 480, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    } else {
        state_.widgets.plant_visual_label_->setPixmap(QPixmap());
        state_.widgets.plant_visual_label_->setText("Изображение растения не найдено");
    }
}

void MainWindowCore::collect_selected_plant() {
    const QListWidgetItem* item = state_.widgets.plant_catalog_widget_
        ? state_.widgets.plant_catalog_widget_->currentItem() : nullptr;
    if (state_.model.greenhouse_ == nullptr || item == nullptr) return;
    const int bed_index = item->data(Qt::UserRole).toInt();
    const int plant_index = item->data(Qt::UserRole + 1).toInt();
    if (bed_index < 0 || plant_index < 0 ||
        static_cast<std::size_t>(bed_index) >= state_.model.greenhouse_->get_bed_count()) return;
    Bed* bed = state_.model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
    const Plant* plant = bed != nullptr && static_cast<std::size_t>(plant_index) < bed->get_plant_count()
        ? bed->get_plant(static_cast<std::size_t>(plant_index)) : nullptr;
    if (plant == nullptr || !plant->get_is_mature() || plant->get_is_dead()) return;
    if (bed->get_agronomist_name().empty()) {
        QMessageBox::warning(this, "Не назначен агроном", "Назначьте агронома этой грядке перед сбором урожая.");
        return;
    }
    if (is_agronomist_repairing(bed->get_agronomist_name())) {
        QMessageBox::warning(this, "Агроном занят", "Ответственный агроном сейчас ремонтирует оборудование.");
        return;
    }
    const QString type = QString::fromStdString(plant->get_type());
    try {
        Bed_care_service{}.collect_plant(*bed, static_cast<std::size_t>(plant_index),
            state_.model.storage_, 1.5, [](Plant*) {
                // The owning view refreshes after the batch operation.
            });
        log(QString("Собрано растение «%1» из вкладки «Растения».").arg(type));
        log_business_action(QString("Сбор растения «%1» из карточки культуры").arg(type), "Агроном");
        refresh_all_views();
        save_current_data(false);
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Сбор растения");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Сбор растения: ошибка пути");
    }
}

void MainWindowCore::remove_selected_plant() {
    const QListWidgetItem* item = state_.widgets.plant_catalog_widget_
        ? state_.widgets.plant_catalog_widget_->currentItem() : nullptr;
    if (state_.model.greenhouse_ == nullptr || item == nullptr) return;
    const int bed_index = item->data(Qt::UserRole).toInt();
    const int plant_index = item->data(Qt::UserRole + 1).toInt();
    if (bed_index < 0 || plant_index < 0 ||
        static_cast<std::size_t>(bed_index) >= state_.model.greenhouse_->get_bed_count()) return;
    Bed* bed = state_.model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
    const Plant* plant = bed != nullptr && static_cast<std::size_t>(plant_index) < bed->get_plant_count()
        ? bed->get_plant(static_cast<std::size_t>(plant_index)) : nullptr;
    if (plant == nullptr || !plant->get_is_dead()) return;
    const QString type = QString::fromStdString(plant->get_type());
    bed->remove_plant(static_cast<std::size_t>(plant_index));
    log(QString("Сгнившее растение «%1» удалено из вкладки «Растения».").arg(type));
    log_business_action(QString("Удаление сгнившего растения «%1» из карточки культуры").arg(type));
    refresh_all_views();
    save_current_data(false);
}

void MainWindowCore::create_warehouse() {
    const Human* current = nullptr;
    for (const auto& person : state_.model.humans_) {
        if (person && QString::fromStdString(person->get_full_name()) == state_.model.current_operator_name_) {
            current = person.get();
            break;
        }
    }
    const auto* op = dynamic_cast<const Operator*>(current);
    if (op == nullptr || op->get_access_level() < 5) {
        Warehouse_permission_exception error;
        handle_exception(error, "Создание склада");
        return;
    }

    bool ok = false;
    const QString name = QInputDialog::getText(this, "Новый склад", "Название склада:",
        QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    const double capacity = QInputDialog::getDouble(this, "Новый склад", "Вместимость (кг):",
        500.0, 1.0, 1000000.0, 1, &ok);
    if (!ok) return;

    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/warehouses";
    QDir().mkpath(directory);
    QString safe_name = name;
    safe_name.replace(QRegularExpression("[^\\p{L}\\p{N}_-]"), "_");
    const QString path = QDir(directory).filePath(safe_name + ".txt");
    if (QFileInfo::exists(path)) {
        QMessageBox::warning(this, "Склад уже существует", "Склад с таким именем уже создан.");
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Ошибка склада", "Не удалось создать файл склада.");
        return;
    }
    QTextStream output(&file);
    output << "name=" << name << "\ncapacity=" << capacity << "\n";
    file.close();
    log(QString("Администратор создал склад «%1» вместимостью %2 кг. Файл: %3")
        .arg(name).arg(capacity).arg(path));
    QMessageBox::information(this, "Склад создан",
        "Создан отдельный файл склада. Текущий склад теплицы не изменён.");
}

void MainWindowCore::setup_ui() {
    auto* main_splitter = make_parent_owned<QSplitter>(Qt::Horizontal, this);
    auto* left_panel = make_parent_owned<QWidget>(this);
    auto* left_layout = make_parent_owned<QVBoxLayout>(left_panel);

    auto* btn_load_all = make_parent_owned<QPushButton>("Загрузить новую теплицу", this);
    btn_load_all->setObjectName("btn_load_all");
    left_layout->addWidget(btn_load_all);
    auto* btn_create_greenhouse = make_parent_owned<QPushButton>("＋ Создать новую теплицу", this);
    btn_create_greenhouse->setObjectName("btn_create_greenhouse");
    left_layout->addWidget(btn_create_greenhouse);
    auto* btn_switch_greenhouse = make_parent_owned<QPushButton>("Выбрать теплицу", this);
    btn_switch_greenhouse->setObjectName("btn_switch_greenhouse");
    left_layout->addWidget(btn_switch_greenhouse);

    state_.widgets.operator_label_ = make_parent_owned<QLabel>("Текущий оператор: Не выбран", this);
    state_.widgets.operator_label_->setStyleSheet("font-weight: bold; color: #2c3e50;");
    auto* btn_switch_operator = make_parent_owned<QPushButton>("Сменить оператора", this);
    btn_switch_operator->setObjectName("btn_switch_operator");
    left_layout->addWidget(state_.widgets.operator_label_);
    state_.widgets.weather_visual_label_ = make_parent_owned<QLabel>("Погода не определена", this);
    state_.widgets.weather_visual_label_->setMinimumHeight(72);
    state_.widgets.weather_visual_label_->setAlignment(Qt::AlignCenter);
    state_.widgets.weather_visual_label_->setScaledContents(false);
    left_layout->addWidget(state_.widgets.weather_visual_label_);
    left_layout->addWidget(btn_switch_operator);

    state_.widgets.tree_widget_ = make_parent_owned<QTreeWidget>(this);
    state_.widgets.tree_widget_->setObjectName("tree_widget");
    state_.widgets.tree_widget_->setHeaderLabel("Структура теплицы");
    left_layout->addWidget(state_.widgets.tree_widget_, 1);

    // Компактная панель времени и журнала теперь находится слева, под деревом.
    state_.widgets.bottom_panel_ = make_parent_owned<BottomPanelWidget>(this);
    state_.widgets.bottom_panel_->setMinimumHeight(145);
    state_.widgets.bottom_panel_->setMaximumHeight(190);
    left_layout->addWidget(state_.widgets.bottom_panel_, 0);

    state_.widgets.environment_indicators_ = make_parent_owned<EnvironmentIndicatorsWidget>(this);
    auto* right_panel = make_parent_owned<QWidget>(this);
    auto* right_layout = make_parent_owned<QVBoxLayout>(right_panel);
    right_layout->setContentsMargins(0,0,0,0);
    right_layout->addWidget(state_.widgets.environment_indicators_);
    state_.widgets.tab_widget_ = make_parent_owned<QTabWidget>(this);
    right_layout->addWidget(state_.widgets.tab_widget_,1);

    state_.widgets.beds_widget_ = make_parent_owned<BedsWidget>(this);
    state_.widgets.tab_widget_->addTab(state_.widgets.beds_widget_, "Грядки");

    auto* plant_tab = make_parent_owned<QWidget>(this);
    auto* plant_tab_layout = make_parent_owned<QHBoxLayout>(plant_tab);
    state_.widgets.plant_catalog_widget_ = make_parent_owned<QListWidget>(plant_tab);
    state_.widgets.plant_catalog_widget_->setMinimumWidth(220);
    state_.widgets.plant_catalog_widget_->setAlternatingRowColors(true);
    state_.widgets.plant_catalog_widget_->setSpacing(4);
    auto* plant_info_panel = make_parent_owned<QWidget>(plant_tab);
    auto* plant_info_layout = make_parent_owned<QVBoxLayout>(plant_info_panel);
    state_.widgets.plant_visual_label_ = make_parent_owned<QLabel>("Выберите растение", plant_info_panel);
    state_.widgets.plant_visual_label_->setAlignment(Qt::AlignCenter);
    state_.widgets.plant_visual_label_->setMinimumSize(380, 300);
    state_.widgets.plant_visual_label_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    state_.widgets.plant_visual_label_->setStyleSheet("QLabel { background: #edf5ed; border: 1px solid #c8d9c8; border-radius: 14px; padding: 10px; color: #456; }");
    state_.widgets.plant_visual_label_->setScaledContents(false);
    state_.widgets.plant_details_label_ = make_parent_owned<QLabel>("<h2>Карточка растения</h2><p>Выберите растение в списке, чтобы увидеть его состояние, параметры и рекомендации.</p>", plant_info_panel);
    state_.widgets.plant_details_label_->setWordWrap(true);
    state_.widgets.plant_details_label_->setTextFormat(Qt::RichText);
    state_.widgets.plant_details_label_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    state_.widgets.plant_details_label_->setStyleSheet("QLabel { background: #f7faf7; border: 1px solid #dce8dc; border-radius: 12px; padding: 14px; color: #24352b; }");
    auto* plant_actions = make_parent_owned<QHBoxLayout>();
    state_.widgets.plant_collect_button_ = make_parent_owned<QPushButton>("Собрать урожай", plant_info_panel);
    state_.widgets.plant_remove_button_ = make_parent_owned<QPushButton>("Убрать погибшее", plant_info_panel);
    state_.widgets.plant_collect_button_->setEnabled(false);
    state_.widgets.plant_remove_button_->setEnabled(false);
    state_.widgets.plant_collect_button_->setStyleSheet("QPushButton { background: #347b4b; color: white; padding: 9px 16px; border-radius: 8px; font-weight: 600; } QPushButton:disabled { background: #aab8ad; }");
    state_.widgets.plant_remove_button_->setStyleSheet("QPushButton { background: #a64b45; color: white; padding: 9px 16px; border-radius: 8px; font-weight: 600; } QPushButton:disabled { background: #c6b1af; }");
    plant_actions->addWidget(state_.widgets.plant_collect_button_);
    plant_actions->addWidget(state_.widgets.plant_remove_button_);
    plant_actions->addStretch(1);
    plant_info_layout->addWidget(state_.widgets.plant_visual_label_, 3);
    plant_info_layout->addWidget(state_.widgets.plant_details_label_, 2);
    plant_info_layout->addLayout(plant_actions);
    plant_tab_layout->addWidget(state_.widgets.plant_catalog_widget_, 1);
    plant_tab_layout->addWidget(plant_info_panel, 3);
    state_.widgets.tab_widget_->addTab(plant_tab, "Растения");
    connect(state_.widgets.plant_catalog_widget_, &QListWidget::currentRowChanged,
            this, &MainWindowCore::show_selected_plant);

    connect(state_.widgets.plant_collect_button_, &QPushButton::clicked,
            this, &MainWindowCore::collect_selected_plant);
    connect(state_.widgets.plant_remove_button_, &QPushButton::clicked,
            this, &MainWindowCore::remove_selected_plant);

    auto* storage_tab = make_parent_owned<QWidget>();
    auto* storage_layout = make_parent_owned<QVBoxLayout>(storage_tab);
    state_.widgets.storage_capacity_label_ = make_parent_owned<QLabel>("Склад: 0 / 0 кг", this);
    state_.widgets.storage_list_widget_ = make_parent_owned<QListWidget>(this);
    auto* btn_export_storage = make_parent_owned<QPushButton>("Экспорт склада", this);
    btn_export_storage->setObjectName("btn_export_storage");
    auto* btn_add_warehouse = make_parent_owned<QPushButton>("＋ Добавить новый склад (администратор)", this);
    btn_add_warehouse->setObjectName("btn_add_warehouse");
    storage_layout->addWidget(state_.widgets.storage_capacity_label_);
    storage_layout->addWidget(state_.widgets.storage_list_widget_);
    storage_layout->addWidget(btn_export_storage);
    storage_layout->addWidget(btn_add_warehouse);
    connect(btn_add_warehouse, &QPushButton::clicked,
            this, &MainWindowCore::create_warehouse);
    state_.widgets.tab_widget_->addTab(storage_tab, "Склад");

    auto* equip_tab = make_parent_owned<QWidget>();
    auto* equip_layout = make_parent_owned<QVBoxLayout>(equip_tab);
    state_.widgets.equipment_list_widget_ = make_parent_owned<QListWidget>(this);
    auto* equip_btns = make_parent_owned<QHBoxLayout>();
    auto* btn_add_lamp = make_parent_owned<QPushButton>("Добавить оборудование", this);
    btn_add_lamp->setObjectName("btn_add_equipment");
    auto* btn_repair_all = make_parent_owned<QPushButton>("Начать ремонт выбранного", this);
    btn_repair_all->setObjectName("btn_repair_equipment");
    equip_btns->addWidget(btn_add_lamp);
    equip_btns->addWidget(btn_repair_all);
    equip_layout->addWidget(state_.widgets.equipment_list_widget_);
    equip_layout->addLayout(equip_btns);
    state_.widgets.tab_widget_->addTab(equip_tab, "Оборудование");

    auto* humans_tab = make_parent_owned<QWidget>();
    auto* humans_layout = make_parent_owned<QVBoxLayout>(humans_tab);
    state_.widgets.humans_list_widget_ = make_parent_owned<QListWidget>(this);
    auto* btn_hire = make_parent_owned<QPushButton>("Нанять сотрудника", this);
    btn_hire->setObjectName("btn_add_human");
    humans_layout->addWidget(state_.widgets.humans_list_widget_);
    humans_layout->addWidget(btn_hire);
    state_.widgets.tab_widget_->addTab(humans_tab, "Персонал");

    auto* schedule_tab = make_parent_owned<QWidget>();
    auto* sched_layout = make_parent_owned<QVBoxLayout>(schedule_tab);
    state_.widgets.schedule_table_widget_ = make_parent_owned<QTableWidget>(this);
    state_.widgets.schedule_table_widget_->setColumnCount(8);
    state_.widgets.schedule_table_widget_->setHorizontalHeaderLabels({"Название", "Тип", "Грядка", "Оборудование", "Первый запуск, ч", "Период, ч", "Приоритет", "Состояние"});
    state_.widgets.schedule_table_widget_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    state_.widgets.schedule_table_widget_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    auto* btn_add_task = make_parent_owned<QPushButton>("Создать автооперацию", this);
    btn_add_task->setObjectName("btn_add_schedule_operation");
    sched_layout->addWidget(state_.widgets.schedule_table_widget_);
    sched_layout->addWidget(btn_add_task);
    state_.widgets.tab_widget_->addTab(schedule_tab, "Расписание");

    main_splitter->addWidget(left_panel);
    main_splitter->addWidget(right_panel);
    main_splitter->setStretchFactor(0, 0);
    main_splitter->setStretchFactor(1, 1);
    main_splitter->setSizes({310, 990});
    setCentralWidget(main_splitter);
}

