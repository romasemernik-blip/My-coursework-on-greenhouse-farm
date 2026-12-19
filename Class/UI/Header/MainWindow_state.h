#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QString>
#include <QTimer>
#include <QLabel>
#include <QListWidget>
#include <QTabWidget>
#include <QTableWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QTreeWidget>

#include <memory>
#include <string>
#include <vector>
#include <map>
#include <functional>

#include "Class/Base/Header/Bed.h"
#include "Class/Base/Header/Greenhouse.h"
#include "Class/Base/Header/Human.h"
#include "Class/Base/Header/Schedule.h"
#include "Class/Base/Header/Storage.h"
#include "Class/Base/Header/Weather.h"
#include "Class/Greenhouse/Header/Greenhouse_manager.h"
#include "Class/Logger/Header/Action_logger.h"
#include "Class/Logger/Header/System_logger.h"
#include "Class/Manager/File_manager/Header/File_manager.h"
#include "Class/Manager/Persistence/Header/Auto_save_manager.h"
#include "Class/Manager/Time_manager/Header/Time_manager.h"
#include "Class/UI/Header/BedsWidget.h"
#include "Class/UI/Header/BottomPanelWidget.h"
#include "Class/UI/Header/EnvironmentIndicatorsWidget.h"


struct MainWindowWarehouse {
    QString name;
    Storage storage;
    QLabel* capacity_label = nullptr;
    QListWidget* list = nullptr;
};

struct MainWindowProcurementOrder {
    std::string resource;
    std::string agronomist;
    std::string destination_warehouse;
    double amount = 0.0;
    double remaining_hours = 0.0;
    bool waiting_for_space = false;
    bool wait_message_logged = false;
};

struct ScheduleOperationConfig {
    QString operation_type;
    QString operation_name;
    int bed_index = -1;
    int equipment_index = -1;
    double effect = 0.0;
    double interval = 0.0;
    double first_run_delay = 0.0;
    double energy_cost = 0.0;
    int priority = 0;
};

struct MainWindowScheduleRecord {
    std::string name;
    std::string type;
    int bed_index = -1;
    int equipment_index = -1;
    double effect = 0.0;
    double energy = 0.0;
    double interval = 0.0;
    double first_run_delay = 0.0;
    int priority = 0;
    double elapsed = 0.0;
    int pending = 0;
    bool enabled = true;
};

struct MainWindowModelState {
    Greenhouse* greenhouse_ = nullptr;
    File_manager file_manager_;
    std::vector<std::unique_ptr<Human>> humans_;
    Greenhouse_manager greenhouse_manager_;
    Storage storage_;
    Time_manager time_manager_;
    Schedule schedule_;
    std::unique_ptr<System_logger> sys_log_;
    std::unique_ptr<Action_logger> act_log_;
    std::unique_ptr<Weather> current_weather_;
    Bed* current_selected_bed_ = nullptr;
    QString current_operator_name_;
    std::vector<MainWindowWarehouse> additional_warehouses_;
    bool is_bed_light_on_ = false;
};

struct MainWindowPathState {
    QString current_save_folder_;
    QString farm_data_directory_;
    QString farm_humans_path_;
    QString farm_plants_path_;
    QString farm_state_path_;
    QString greenhouse_registry_path_;
};

struct MainWindowCoreWidgets {
    QTabWidget* tab_widget_ = nullptr;
    QTreeWidget* tree_widget_ = nullptr;
    BedsWidget* beds_widget_ = nullptr;
    BottomPanelWidget* bottom_panel_ = nullptr;
    EnvironmentIndicatorsWidget* environment_indicators_ = nullptr;
    QWidget* greenhouse_area_map_ = nullptr;
    QLabel* operator_label_ = nullptr;
    QLabel* greenhouse_summary_label_ = nullptr;
    QLabel* storage_capacity_label_ = nullptr;
};

struct MainWindowPlantWidgets {
    QLabel* plant_visual_label_ = nullptr;
    QLabel* plant_details_label_ = nullptr;
    QPushButton* plant_collect_button_ = nullptr;
    QPushButton* plant_remove_button_ = nullptr;
    QLabel* weather_visual_label_ = nullptr;
    QListWidget* plant_catalog_widget_ = nullptr;
    QLineEdit* plant_filter_ = nullptr;
};

struct MainWindowInventoryWidgets {
    QListWidget* equipment_list_widget_ = nullptr;
    QLineEdit* equipment_filter_ = nullptr;
    QListWidget* storage_list_widget_ = nullptr;
    QLineEdit* storage_filter_ = nullptr;
    QTabWidget* warehouses_tabs_ = nullptr;
};

struct MainWindowStaffWidgets {
    QTableWidget* operators_table_widget_ = nullptr;
    QLineEdit* operators_filter_ = nullptr;
    QTableWidget* agronomists_table_widget_ = nullptr;
    QLineEdit* agronomists_filter_ = nullptr;
};

struct MainWindowScheduleWidgets {
    QTableWidget* schedule_table_widget_ = nullptr;
    QLineEdit* schedule_filter_ = nullptr;
    QListWidget* procurement_list_widget_ = nullptr;
    QLineEdit* orders_filter_ = nullptr;
};

struct MainWindowWidgetState : MainWindowCoreWidgets,
                               MainWindowPlantWidgets,
                               MainWindowInventoryWidgets,
                               MainWindowStaffWidgets,
                               MainWindowScheduleWidgets {};

struct MainWindowRuntimeState {
    Auto_save_manager auto_save_manager_;
    QTimer* game_timer_ = nullptr;
    QElapsedTimer game_elapsed_timer_;
    double weather_timer_ = 0.0;
    std::vector<MainWindowProcurementOrder> procurement_orders_;
    // Время действий и отдыха хранится в игровых часах, как рост, доставка и ремонт.
    std::map<std::string, double, std::less<>> agronomist_fatigue_points_;
    std::map<std::string, double, std::less<>> agronomist_rest_until_;
    std::map<int, double> passive_equipment_off_at_;
};

struct MainWindowState {
    MainWindowModelState model;
    MainWindowPathState paths;
    MainWindowWidgetState widgets;
    MainWindowRuntimeState runtime;
};
