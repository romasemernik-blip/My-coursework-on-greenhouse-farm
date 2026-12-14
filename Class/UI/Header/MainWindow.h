#pragma once
#include <QMainWindow>
#include <QtGlobal>
#include <QTreeWidget>
#include <QTabWidget>
#include <QListWidget>
#include <QTableWidget>
#include <QLabel>
#include <memory>
#include <map>
#include <vector>
#include <functional>
#include <exception>
#include <string>

#include "Class/UI/Header/BedsWidget.h"
#include "Class/UI/Header/BottomPanelWidget.h"
#include "Class/UI/Header/EnvironmentIndicatorsWidget.h"
#include "Class/Manager/File_manager/Header/File_manager.h"
#include "Class/Base/Header/Greenhouse.h"
#include "Class/Base/Header/Storage.h"
#include "Class/Manager/Time_manager/Header/Time_manager.h"
#include "Class/Base/Header/Schedule.h"
#include "Class/Base/Header/Weather.h"
#include "Class/Base/Header/Human.h"
#include "Class/Logger/Header/System_logger.h"
#include "Class/Logger/Header/Action_logger.h"
#include "Class/Greenhouse/Header/Greenhouse_manager.h"
#include "Class/Manager/Persistence/Header/Auto_save_manager.h"

class QPushButton;
class QLineEdit;
class QDialog;
class QTimer;
class QCloseEvent;


struct MainWindowPathState {
    QString greenhouse_registry_path_;
    QString farm_data_directory_;
    QString farm_humans_path_;
    QString farm_plants_path_;
    QString farm_state_path_;
    QString current_save_folder_;
};

struct MainWindowWarehouse {
    QString name;
    Storage storage;
    QListWidget* list = nullptr;
    QLabel* capacity_label = nullptr;
};

struct MainWindowModelState {
    File_manager file_manager_;
    Greenhouse_manager greenhouse_manager_;
    Greenhouse* greenhouse_ = nullptr;
    Storage storage_;
    std::vector<MainWindowWarehouse> additional_warehouses_;
    Time_manager time_manager_;
    Schedule schedule_;
    Bed* current_selected_bed_ = nullptr;
    QString current_operator_name_;
    bool is_bed_light_on_ = false;
    std::unique_ptr<Weather> current_weather_;
    std::vector<std::unique_ptr<Human>> humans_;
    std::unique_ptr<System_logger> sys_log_;
    std::unique_ptr<Action_logger> act_log_;
};

struct MainWindowProcurementOrder {
    std::string resource;
    double amount = 0.0;
    std::string agronomist;
    std::string destination_warehouse = "Основной склад";
    double remaining_hours = 0.0;
    bool waiting_for_space = false;
    bool wait_message_logged = false;
};

struct MainWindowRuntimeState {
    double weather_timer_ = 0.0;
    std::map<std::string, std::vector<qint64>, std::less<>> agronomist_action_times_;
    std::map<std::string, qint64, std::less<>> agronomist_rest_until_;
    std::vector<MainWindowProcurementOrder> procurement_orders_;
    QTimer* game_timer_ = nullptr;
    Auto_save_manager auto_save_manager_;
};

// Разделение указателей представления на небольшие группы упрощает поддержку
// состояния окна. Публичный доступ к именам полей сохраняется через наследование.
struct MainWindowPrimaryWidgets {
    QTreeWidget* tree_widget_ = nullptr;
    QTabWidget* tab_widget_ = nullptr;
    QTabWidget* warehouses_tabs_ = nullptr;
    BedsWidget* beds_widget_ = nullptr;
    BottomPanelWidget* bottom_panel_ = nullptr;
    EnvironmentIndicatorsWidget* environment_indicators_ = nullptr;
    QLabel* operator_label_ = nullptr;
    QLabel* weather_visual_label_ = nullptr;
    QLabel* greenhouse_summary_label_ = nullptr;
    QWidget* greenhouse_area_map_ = nullptr;
};

struct MainWindowFilterWidgets {
    QLineEdit* storage_filter_ = nullptr;
    QLineEdit* orders_filter_ = nullptr;
    QLineEdit* equipment_filter_ = nullptr;
    QLineEdit* plant_filter_ = nullptr;
    QLineEdit* operators_filter_ = nullptr;
    QLineEdit* agronomists_filter_ = nullptr;
    QLineEdit* schedule_filter_ = nullptr;
};

struct MainWindowDataWidgets {
    QLabel* storage_capacity_label_ = nullptr;
    QListWidget* storage_list_widget_ = nullptr;
    QListWidget* equipment_list_widget_ = nullptr;
    QTableWidget* operators_table_widget_ = nullptr;
    QTableWidget* agronomists_table_widget_ = nullptr;
    QListWidget* procurement_list_widget_ = nullptr;
    QTableWidget* schedule_table_widget_ = nullptr;
    QListWidget* plant_catalog_widget_ = nullptr;
    QLabel* plant_details_label_ = nullptr;
    QLabel* plant_visual_label_ = nullptr;
    QPushButton* plant_collect_button_ = nullptr;
    QPushButton* plant_remove_button_ = nullptr;
};

struct MainWindowWidgetState : MainWindowPrimaryWidgets,
                               MainWindowFilterWidgets,
                               MainWindowDataWidgets {};

struct ScheduleOperationConfig {
    QString operation_type;
    QString operation_name;
    int bed_index = -1;
    int equipment_index = -1;
    double effect = 0.0;
    double interval = 24.0;
    double first_run_delay = 0.0;
    double energy_cost = 0.0;
    int priority = 0;
};

struct MainWindowScheduleRecord {
    std::string name;
    std::string type;
    int bed_index = -1;
    int equipment_index = -1;
    int priority = 0;
    int pending = 1;
    double effect = 0.0;
    double energy = 0.0;
    double interval = 24.0;
    double first_run_delay = 0.0;
    double elapsed = 0.0;
};

struct MainWindowState {
    MainWindowPathState paths;
    MainWindowModelState model;
    MainWindowRuntimeState runtime;
    MainWindowWidgetState widgets;
};

// Общий слой состояния и представления. Вынесен из окна, чтобы UI-класс
// не превышал лимит ответственности и количества методов.
class MainWindowCore : public QMainWindow {
public:
    explicit MainWindowCore(QWidget* parent = nullptr);
    ~MainWindowCore() override;

private:
    std::function<bool()> recovery_callback_;

protected:
    void setup_ui();
    void refresh_all_views();
    void refresh_plant_catalog_view();
    void refresh_tree();
    void refresh_storage_view();
    void refresh_equipment_view();
    void refresh_humans_view();
    void refresh_schedule_view();
    void refresh_weather_visual();
    void show_selected_plant(int row);
    void collect_selected_plant();
    void remove_selected_plant();
    void create_warehouse();
    void create_resource_order();
    template <typename RefreshList>
    void delete_greenhouse_from_catalog(const QListWidget* list, RefreshList&& refresh_list);
    template <typename LoadFolder, typename SelectOperator>
    void select_greenhouse_from_catalog(const QListWidget* list, QDialog* dialog,
        LoadFolder&& load_folder, SelectOperator&& select_operator);
    void save_schedule_operation(const ScheduleOperationConfig& operation);
    void handle_tree_item_clicked(QTreeWidgetItem* item, int column);
    void handle_plant_context_action(int plant_index, const QString& action);
    void handle_plant_lifecycle_action(int plant_index, Plant& plant, const QString& action);
    void handle_plant_care_action(Plant& plant, const QString& action);
    void handle_exception(const std::exception& e, const QString& action_name);
    virtual bool restore_checkpoint_after_error();
    void log(const QString& message);
    void log_business_action(const QString& action, const QString& role = QString());
    bool is_agronomist_repairing(const std::string& full_name) const;
    bool ensure_bed_agronomist_available(Bed* bed);
    void register_agronomist_action(const std::string& full_name);
    int agronomist_rest_seconds(const std::string& full_name) const;
    void save_schedule_data() const;
    void load_schedule_data();
    void restore_schedule_operation(const MainWindowScheduleRecord& record);
    void schedule_auto_save();
    void save_current_data(bool show_message);
    void load_farm_shared_state();
    void save_farm_shared_state() const;
    std::function<void()> build_schedule_action(const QString& type, const QString& name,
        int bed_index, int equipment_index, double effect, double energy_cost);
    void execute_schedule_action(const QString& type, const QString& name,
        int bed_index, int equipment_index, double effect, double energy_cost);

private:
    MainWindowState state_;
    friend class MainWindow;

};

// Окно отвечает за обработчики пользовательских событий и сценарии диалогов.
// Основная бизнес-логика вынесена в сервисы Planting_service и Equipment_repair_service.
class MainWindow : public MainWindowCore {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;
    bool initialize_startup();
    void recover_after_unhandled_error(const QString& message);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void on_game_tick();
    void on_speed_changed(int index);
    void on_load_all_clicked();
    void on_create_greenhouse_clicked();
    void on_switch_greenhouse_clicked();
    void on_switch_operator_clicked();
    void on_export_storage_clicked();
    void on_add_bed_clicked();
    void on_remove_bed_clicked();
    void on_plant_clicked(int slot_index = -1);
    void on_collect_to_storage_clicked();
    void on_water_clicked();
    void on_fertilize_clicked();
    void on_apply_soil_conditioner_clicked();
    void on_toggle_bed_light_clicked();
    void on_remove_dead_clicked();
    void on_change_bed_agronomist_clicked();
    void on_tree_item_clicked(QTreeWidgetItem* item, int column);
    void on_plant_context_action(int plant_index, const QString& action);
    void on_repair_equipment_clicked();
    void on_toggle_selected_equipment_clicked();
    void on_add_equipment_clicked();
    void on_add_human_clicked();
    void on_edit_human_clicked(int human_index);
    void on_remove_human_clicked(int human_index);
    void on_add_schedule_operation_clicked();

private:
    bool recovery_in_progress_ = false;
    void connect_ui_signals();
    bool assign_agronomist_dialog(QString* selected_name = nullptr);
    bool select_operator_dialog(bool is_startup);
    bool load_source_folder(const QString& dir);
    bool create_initial_farm_without_files();
    void start_simulation_timer();
};
