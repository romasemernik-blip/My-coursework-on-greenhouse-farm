#pragma once

#include <QMainWindow>
#include <QString>
#include <QTreeWidgetItem>
#include <QCloseEvent>

#include <functional>
#include <memory>
#include <exception>

#include "Class/Base/Header/Plant.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/UI/Header/MainWindow_state.h"
#include "Class/UI/Header/MainWindow_validation.h"

class QListWidget;
class QDialog;

class MainWindowCore : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindowCore(QWidget* parent = nullptr);
    ~MainWindowCore() override;

    void refresh_all_views();
    void refresh_plant_catalog_view();
    void refresh_tree();
    void refresh_storage_view();
    void refresh_equipment_view();
    void refresh_humans_view();
    void refresh_schedule_view();
    void handle_tree_item_clicked(QTreeWidgetItem* item, int column);
    void handle_plant_context_action(int plant_index, const QString& action);
    void handle_plant_lifecycle_action(int plant_index, Plant& plant, const QString& action);
    void handle_plant_care_action(Plant& plant, const QString& action);
    std::function<void()> build_schedule_action(const QString& type, const QString& name,
        int bed_index, int equipment_index, double effect, double energy_cost);
    void execute_schedule_action(const QString& type, const QString& name,
        int bed_index, int equipment_index, double effect, double energy_cost);
    void save_current_data(bool show_message);
    void load_farm_shared_state();
    void save_farm_shared_state() const;
    void schedule_auto_save();
    void create_resource_order();
    void save_schedule_operation(const ScheduleOperationConfig& operation);
    void show_selected_plant(int row);
    void collect_selected_plant();
    void remove_selected_plant();
    void create_warehouse();
    void setup_ui();
    void save_schedule_data() const;
    void restore_schedule_operation(const MainWindowScheduleRecord& record);
    void load_schedule_data();
    void refresh_weather_visual();
    bool restore_checkpoint_after_error();
    void handle_exception(const std::exception& error, const QString& action_name);
    void log(const QString& message);
    void log_business_action(const QString& action, const QString& role = QString());

    int agronomist_rest_seconds(const std::string& full_name) const;
    void register_agronomist_action(const std::string& full_name);
    bool is_agronomist_repairing(const std::string& full_name) const;
    bool ensure_bed_agronomist_available(Bed* bed);

    template <typename RefreshList>
    void delete_greenhouse_from_catalog(const QListWidget* list, RefreshList&& refresh_list);

    template <typename LoadFolder, typename SelectOperator>
    void select_greenhouse_from_catalog(const QListWidget* list, QDialog* dialog,
        LoadFolder&& load_folder, SelectOperator&& select_operator);

protected:
    MainWindowState& state() noexcept { return state_; }
    const MainWindowState& state() const noexcept { return state_; }

private:
    MainWindowState state_;
};

class MainWindow final : public MainWindowCore {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;

    bool initialize_startup();
    bool create_initial_farm_without_files();
    bool load_source_folder(const QString& directory);
    bool select_operator_dialog(bool is_startup);
    bool assign_agronomist_dialog(QString* selected_name);

public slots:
    void on_load_all_clicked();
    void on_create_greenhouse_clicked();
    void on_switch_greenhouse_clicked();
    void on_add_bed_clicked();
    void on_remove_bed_clicked();
    void on_tree_item_clicked(QTreeWidgetItem* item, int column);
    void on_plant_clicked(int slot_index = 0);
    void on_change_bed_agronomist_clicked();
    void on_water_clicked();
    void on_fertilize_clicked();
    void on_toggle_bed_light_clicked();
    void on_collect_to_storage_clicked();
    void on_remove_dead_clicked();
    void on_apply_soil_conditioner_clicked();
    void on_add_human_clicked();
    void on_edit_human_clicked(int human_index);
    void on_remove_human_clicked(int human_index);
    void on_add_equipment_clicked();
    void on_repair_equipment_clicked();
    void on_toggle_selected_equipment_clicked();
    void on_game_tick();
    void on_speed_changed(int index);
    void on_switch_operator_clicked();
    void on_plant_context_action(int plant_index, const QString& action);
    void on_export_storage_clicked();
    void on_add_schedule_operation_clicked();
    void recover_after_unhandled_error(const QString& message);
    void start_simulation_timer();

protected:
    void closeEvent(QCloseEvent* event) override;
    void connect_ui_signals();

private:
    std::function<bool()> recovery_callback_;
    bool recovery_in_progress_ = false;
};
