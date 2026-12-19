#include "Class/UI/Header/MainWindow_validation.h"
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
#include <QSaveFile>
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
#include <utility>
#include <string_view>

MainWindowCore::MainWindowCore(QWidget *parent)
    : QMainWindow(parent) {
    setWindowTitle("Симулятор управления теплицей");
    resize(1440, 920);
    setMinimumSize(1120, 720);
    setStyleSheet(R"(
        QMainWindow, QWidget { background: #f3f6f2; color: #24372d; font-family: "Segoe UI"; font-size: 10pt; }
        QMainWindow { background: #edf2ed; }
        QTabWidget::pane { border: 1px solid #d6e2d7; border-radius: 13px; background: #ffffff; top: -1px; }
        QTabBar::tab { background: #e5ece5; color: #52665a; padding: 11px 18px; margin-right: 4px; border-top-left-radius: 9px; border-top-right-radius: 9px; }
        QTabBar::tab:selected { background: #ffffff; color: #17613a; font-weight: 700; border-bottom: 3px solid #36a269; }
        QPushButton { background: #e4f2e8; color: #185b37; border: 1px solid #b9d8c2; border-radius: 9px; padding: 9px 14px; font-weight: 600; }
        QPushButton:hover { background: #d3ead9; border-color: #72b889; }
        QPushButton:pressed { background: #bfdfca; padding-top: 10px; padding-bottom: 8px; }
        QPushButton:disabled { background: #edf0ed; color: #9aa79d; border-color: #dce4dd; }
        QToolButton { background: #edf5ef; color: #285a3d; border: 1px solid #d1e2d4; border-radius: 8px; padding: 7px 10px; }
        QToolButton:hover { background: #dcefe1; }
        QListWidget, QTreeWidget, QTableWidget, QTextEdit, QPlainTextEdit { background: #ffffff; border: 1px solid #d6e2d7; border-radius: 10px; padding: 7px; selection-background-color: #d8efdf; selection-color: #174f32; alternate-background-color: #f7faf7; }
        QTableWidget::item { padding: 5px; border-bottom: 1px solid #edf2ed; }
        QTableWidget::item:hover { background: #eef6ef; }
        QTableWidget::item:selected { background: #d8efdf; color: #174f32; }
        QScrollBar:vertical { background: #eef3ee; width: 12px; margin: 2px; border-radius: 6px; }
        QScrollBar::handle:vertical { background: #b7cbbb; min-height: 28px; border-radius: 6px; }
        QScrollBar::handle:vertical:hover { background: #8eaf96; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }
        QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QDateEdit, QDateTimeEdit { background: #ffffff; border: 1px solid #cbd9ce; border-radius: 8px; padding: 7px 9px; selection-background-color: #cce8d3; }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QDateEdit:focus { border: 2px solid #69ad80; }
        QHeaderView::section { background: #eaf2eb; color: #365b43; border: none; border-bottom: 1px solid #d5e2d6; padding: 9px; font-weight: 700; }
        QGroupBox { background: #ffffff; border: 1px solid #d9e5da; border-radius: 11px; margin-top: 12px; padding: 12px 9px 9px 9px; font-weight: 700; color: #315a40; }
        QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 5px; }
        QMenu { background: #ffffff; border: 1px solid #d5e2d7; border-radius: 9px; padding: 5px; }
        QMenu::item { padding: 8px 24px; border-radius: 5px; }
        QMenu::item:selected { background: #e0f0e4; color: #185b37; }
        QToolTip { background: #263d30; color: #ffffff; border: 1px solid #496b55; padding: 6px 8px; border-radius: 6px; }
        QScrollArea { border: none; background: transparent; }
    )");

    // Журналы и данные сохраняются внутри папки исходного проекта.
    // Это не зависит от текущей рабочей папки Qt Creator.
#ifdef GREENHOUSE_PROJECT_DIR
    const QString project_root = QString::fromUtf8(GREENHOUSE_PROJECT_DIR);
#else
    const QString project_root = QCoreApplication::applicationDirPath();
#endif
    const QString log_dir = QDir(project_root).filePath("logs");
    if (!QDir().mkpath(log_dir)) {
        qWarning() << "Не удалось создать каталог журналов:" << log_dir;
    }
    const QString system_log_path = log_dir + "/system_log.txt";
    const QString actions_log_path = log_dir + "/actions_log.txt";
    state().model.sys_log_ = std::make_unique<System_logger>(system_log_path.toUtf8().toStdString());
    state().model.act_log_ = std::make_unique<Action_logger>(actions_log_path.toUtf8().toStdString());
    state().model.sys_log_->log("=== ЗАПУСК ПРОГРАММЫ ===");
    const QString project_data_dir = QDir(project_root).filePath("project_data");
    QDir().mkpath(project_data_dir);
    state().paths.greenhouse_registry_path_ = QDir(project_data_dir).filePath("greenhouses_registry.txt");
    state().paths.farm_data_directory_ = QDir(project_data_dir).filePath("farm_data");
    QDir().mkpath(state().paths.farm_data_directory_);
    const QString people_directory = QDir(project_data_dir).filePath("people");
    const QString plants_directory = QDir(project_data_dir).filePath("plants");
    QDir().mkpath(people_directory);
    QDir().mkpath(plants_directory);
    state().paths.farm_humans_path_ = QDir(people_directory).filePath("humans.txt");
    state().paths.farm_plants_path_ = QDir(plants_directory).filePath("plant_types.txt");
    if (const QString shipped_plants = QDir(project_root).filePath("project_data/plants/plant_types.txt");
        !QFileInfo::exists(state().paths.farm_plants_path_) && QFileInfo::exists(shipped_plants)) {
        QFile::copy(shipped_plants, state().paths.farm_plants_path_);
    }
    state().paths.farm_state_path_ = QDir(state().paths.farm_data_directory_).filePath("farm_state.txt");
    if (!QFileInfo::exists(state().paths.greenhouse_registry_path_)) {
        const QString legacy_registry = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
            .filePath("greenhouses_registry.txt");
        if (QFileInfo::exists(legacy_registry)) QFile::copy(legacy_registry, state().paths.greenhouse_registry_path_);
    }
    state().model.greenhouse_manager_.load_manifest(state().paths.greenhouse_registry_path_.toUtf8().toStdString());

    state().model.current_weather_ = std::make_unique<Clear>();

    setup_ui();
    // Загрузка исходных файлов и выбор оператора выполняются из main.cpp
    // до показа рабочего окна. До этого игровой таймер не запущен.
}

MainWindow::MainWindow(QWidget* parent) : MainWindowCore(parent) {
    set_recovery_callback([this]() {
        if (state().paths.current_save_folder_.isEmpty() || !begin_recovery()) return false;
        const bool restored = StartupController::load_source_folder(*this, state().paths.current_save_folder_);
        end_recovery();
        return restored;
    });
    // Connect derived-window slots only after MainWindowCore has built the widgets.
    connect_ui_signals();
}










void MainWindow::start_simulation_timer() {
    if (state().runtime.game_timer_) return;
    state().runtime.game_timer_ = make_parent_owned<QTimer>(this);
    connect(state().runtime.game_timer_, &QTimer::timeout, this, &MainWindow::on_game_tick);
    state().runtime.game_elapsed_timer_.start();
    state().runtime.game_timer_->start(1000);
}

MainWindowCore::~MainWindowCore() {
    if (state().model.sys_log_) state().model.sys_log_->log("=== ЗАВЕРШЕНИЕ ПРОГРАММЫ ===");
}

void MainWindow::closeEvent(QCloseEvent *event) {
    state().runtime.auto_save_manager_.stop();
    PersistenceController::save_current_data(*this, false);
    if (!state().model.greenhouse_manager_.save_manifest(state().paths.greenhouse_registry_path_.toUtf8().toStdString())) {
        QMessageBox::critical(this, "Ошибка сохранения каталога", "Не удалось сохранить список теплиц. Проверьте права доступа к системной папке.");
    }
    if (state().model.sys_log_) state().model.sys_log_->log("Пользователь закрыл окно программы.");
    event->accept();
}

void MainWindow::connect_ui_signals() {
    // Derived-class handlers are connected from MainWindow itself, where private slots are accessible.
    auto connect_button = [this](const char* name, auto slot) {
        if (auto* button = findChild<QPushButton*>(QString::fromLatin1(name))) {
            connect(button, &QPushButton::clicked, this, slot);
        } else {
            qWarning() << "Не найдена кнопка UI:" << name;
        }
    };
    connect_button("btn_load_all", [this]() { StartupController::on_load_all_clicked(*this); });
    connect_button("btn_create_greenhouse", [this]() { StartupController::on_create_greenhouse_clicked(*this); });
    connect_button("btn_switch_greenhouse", [this]() { StartupController::on_switch_greenhouse_clicked(*this); });
    connect_button("btn_switch_operator", [this]() { StaffController::on_switch_operator_clicked(*this); });
    connect_button("btn_export_storage", [this]() { PersistenceController::on_export_storage_clicked(*this, false); });
    connect_button("btn_export_crops", [this]() { PersistenceController::on_export_storage_clicked(*this, true); });
    connect_button("btn_add_equipment", [this]() { EquipmentController::on_add_equipment_clicked(*this); });
    connect_button("btn_repair_equipment", [this]() { EquipmentController::on_repair_equipment_clicked(*this); });
    connect_button("btn_add_human", [this]() { StaffController::on_add_human_clicked(*this); });
    connect_button("btn_add_schedule_operation", [this]() { PersistenceController::on_add_schedule_operation_clicked(*this); });

    if (state().widgets.tree_widget_) connect(state().widgets.tree_widget_, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int column) { PlantController::on_tree_item_clicked(*this, item, column); });
    if (state().widgets.beds_widget_) {
        connect(state().widgets.beds_widget_, &BedsWidget::add_bed_clicked, this, [this]() { PlantController::on_add_bed_clicked(*this); });
        connect(state().widgets.beds_widget_, &BedsWidget::remove_bed_clicked, this, [this]() { PlantController::on_remove_bed_clicked(*this); });
        connect(state().widgets.beds_widget_, &BedsWidget::plant_clicked, this, [this](int slot) { PlantController::on_plant_clicked(*this, slot); });
        connect(state().widgets.beds_widget_, &BedsWidget::collect_clicked, this, [this]() { PlantController::on_collect_to_storage_clicked(*this); });
        connect(state().widgets.beds_widget_, &BedsWidget::water_clicked, this, [this]() { PlantController::on_water_clicked(*this); });
        connect(state().widgets.beds_widget_, &BedsWidget::fertilize_clicked, this, [this]() { PlantController::on_fertilize_clicked(*this); });
        connect(state().widgets.beds_widget_, &BedsWidget::toggle_light_clicked, this, [this]() { PlantController::on_toggle_bed_light_clicked(*this); });
        connect(state().widgets.beds_widget_, &BedsWidget::remove_dead_clicked, this, [this]() { PlantController::on_remove_dead_clicked(*this); });
        connect(state().widgets.beds_widget_, &BedsWidget::change_agronomist_clicked, this, [this]() { PlantController::on_change_bed_agronomist_clicked(*this); });
        connect(state().widgets.beds_widget_, &BedsWidget::change_product_warehouse_clicked, this, [this]() {
            Bed* bed = state().model.current_selected_bed_;
            if (!bed) return;
            QStringList names{"Основной склад"};
            for (const auto& warehouse : state().model.additional_warehouses_) names << warehouse.name;
            bool accepted = false;
            const QString current = QString::fromStdString(bed->get_product_warehouse_name());
            const QString chosen = QInputDialog::getItem(this, "Склад грядки",
                "Куда отправлять урожай с этой грядки:", names,
                std::max<qsizetype>(0, names.indexOf(current)), false, &accepted);
            if (!accepted || chosen.isEmpty()) return;
            bed->set_product_warehouse_name(chosen.toUtf8().toStdString());
            PersistenceController::save_current_data(*this, false);
            log("Для грядки установлен склад урожая: " + chosen);
            refresh_all_views();
        });
        connect(state().widgets.beds_widget_, &BedsWidget::configure_bed_temperature_clicked, this, [this]() { PlantController::on_configure_bed_temperature_clicked(*this); });
    connect(state().widgets.beds_widget_, &BedsWidget::configure_bed_co2_clicked, this, [this]() { PlantController::on_configure_bed_co2_clicked(*this); });
    connect(state().widgets.beds_widget_, &BedsWidget::toggle_greenhouse_conditioner_clicked,
                this, [this]() { PlantController::on_apply_soil_conditioner_clicked(*this); });
        connect(state().widgets.beds_widget_, &BedsWidget::plant_context_action, this, [this](int index, const QString& action) { PlantController::on_plant_context_action(*this, index, action); });
    }
    if (state().widgets.bottom_panel_) connect(state().widgets.bottom_panel_, &BottomPanelWidget::speed_changed, this, &MainWindow::on_speed_changed);
}

