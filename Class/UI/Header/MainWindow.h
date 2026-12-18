#pragma once

#include <QMainWindow>
#include <QString>
#include <QTreeWidgetItem>
#include <QCloseEvent>

#include <functional>
#include <memory>
#include <exception>
#include <utility>

#include "Class/Base/Header/Plant.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/UI/Header/MainWindow_state.h"
#include "Class/UI/Header/MainWindow_validation.h"
#include "Class/UI/Controller/Header/StartupController.h"
#include "Class/UI/Controller/Header/StaffController.h"
#include "Class/UI/Controller/Header/EquipmentController.h"
#include "Class/UI/Controller/Header/PlantController.h"
#include "Class/UI/Controller/Header/PersistenceController.h"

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
    void refresh_weather_visual();
    void handle_tree_item_clicked(QTreeWidgetItem* item, int column);
    void handle_plant_context_action(int plant_index, const QString& action);
    void handle_plant_lifecycle_action(int plant_index, const Plant& plant, const QString& action);
    void handle_plant_care_action(Plant& plant, const QString& action);
    std::function<void()> build_schedule_action(const QString& type, const QString& name,
        int bed_index, int equipment_index, double effect, double energy_cost);
    void execute_schedule_action(const QString& type, const QString& name,
        int bed_index, int equipment_index, double effect, double energy_cost);
    void create_resource_order();
    void save_schedule_operation(const ScheduleOperationConfig& operation);
    void replace_schedule_operation(std::size_t index, const ScheduleOperationConfig& operation, double elapsed, bool first_pending);
    void create_warehouse();
    void setup_ui();
    void handle_exception(const std::exception& error, const QString& action_name);
    void log(const QString& message);
    void log_business_action(const QString& action, const QString& role = QString());


    template <typename RefreshList>
    void delete_greenhouse_from_catalog(const QListWidget* list, RefreshList&& refresh_list);
    template <typename LoadFolder, typename SelectOperator>
    void select_greenhouse_from_catalog(const QListWidget* list, QDialog* dialog,
        LoadFolder&& load_folder, SelectOperator&& select_operator);

protected:
    MainWindowState& state() noexcept { return state_; }
    const MainWindowState& state() const noexcept { return state_; }

    // Узкий интерфейс для сценариев запуска; сами данные остаются инкапсулированы.
    void set_recovery_callback(std::function<bool()> callback) {
        recovery_callback_ = std::move(callback);
    }
    bool begin_recovery() noexcept {
        if (recovery_in_progress_) return false;
        recovery_in_progress_ = true;
        return true;
    }
    void end_recovery() noexcept { recovery_in_progress_ = false; }

private:
    friend class StartupController;
    friend class StaffController;
    friend class EquipmentController;
    friend class PlantController;
    friend class PersistenceController;

    MainWindowState state_;
    std::function<bool()> recovery_callback_;
    bool recovery_in_progress_ = false;
};

class MainWindow final : public MainWindowCore {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;
public slots:
    void on_game_tick();
    void on_speed_changed(int index);

public:
    void start_simulation_timer();

private:
    void closeEvent(QCloseEvent* event) override;
    void connect_ui_signals();

};

#include "Class/UI/Header/MainWindow_greenhouse_actions.inl"
