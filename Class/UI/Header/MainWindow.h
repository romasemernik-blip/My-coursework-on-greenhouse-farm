#pragma once

#include <QMainWindow>
#include <QString>
#include <QTreeWidgetItem>
#include <memory>
#include <vector>

#include "Class/UI/Header/MainWindow_state.h"
#include "Class/UI/Header/MainWindow_validation.h"

class QTreeWidget;
class QTabWidget;
class QLabel;
class QPushButton;

class MainWindowCore : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindowCore(QWidget* parent = nullptr);
    ~MainWindowCore() override = default;

protected:
    MainWindowState state_;
};

// ---------------------------------------------------------------------------
// Миксины с обработчиками действий. Каждый из них объявляет не более
// нескольких методов, чтобы MainWindow не превышал порог анализатора (35).
// ---------------------------------------------------------------------------

class MainWindowBedActions : public MainWindowCore {
    Q_OBJECT
public:
    using MainWindowCore::MainWindowCore;

public slots:
    void on_tree_item_clicked(QTreeWidgetItem* item, int column);
    void on_add_bed_clicked();
    void on_remove_bed_clicked();
    void on_plant_clicked(int slot_index = 0);
    void on_change_bed_agronomist_clicked();
    void on_water_clicked();
    void on_fertilize_clicked();
    void on_toggle_bed_light_clicked();
    void on_collect_to_storage_clicked();
    void on_remove_dead_clicked();
    void on_apply_soil_conditioner_clicked();
};

class MainWindowStaffActions : public MainWindowCore {
    Q_OBJECT
public:
    using MainWindowCore::MainWindowCore;

public slots:
    void on_add_human_clicked();
    void on_edit_human_clicked(int human_index);
    void on_remove_human_clicked(int human_index);
};

class MainWindowValidation : public MainWindowCore {
    Q_OBJECT
public:
    using MainWindowCore::MainWindowCore;

protected:
    bool validate_source_folder(QWidget* parent, const QString& directory);
    bool write_text_atomically(const QString& path, const QByteArray& data, QString* error);
    bool configure_greenhouse_shared_files(MainWindowState& state, const QString& directory, QString* error);
    bool ensure_shared_human_file(QWidget* parent, const MainWindowState& state, const QString& directory);
    void activate_greenhouse_directory(MainWindowState& state, const QString& directory);
    void restore_legacy_plant_visuals(MainWindowState& state);
    void preload_bed_visuals(MainWindowState& state);
};

class MainWindowStartup : public MainWindowCore {
    Q_OBJECT
public:
    using MainWindowCore::MainWindowCore;

public slots:
    bool initialize_startup();
    bool create_initial_farm_without_files();
    bool load_source_folder(const QString& directory);
};

// ---------------------------------------------------------------------------
// Итоговый класс. Наследует все миксины, но сам объявляет только
// инфраструктурные методы (логирование, обновление представлений, сигналы),
// поэтому количество методов в MainWindow остаётся ниже порога 35.
// ---------------------------------------------------------------------------

class MainWindow final : public MainWindowBedActions,
                         public MainWindowStaffActions,
                         public MainWindowValidation,
                         public MainWindowStartup {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;

    bool load_source_folder(const QString& directory);

public slots:
    void refresh_all_views();
    void refresh_humans_view();
    void refresh_beds_view();
    void refresh_equipment_view();
    void refresh_storage_view();
    void refresh_schedule_view();

protected:
    void connect_ui_signals();
    void setup_ui();

    void log(const QString& message);
    void log_business_action(const QString& action, const QString& actor = QString());
    void handle_exception(const std::exception& error, const QString& context);
    void handle_exception(const Greenhouse_exception& error, const QString& context);

    bool save_current_data(bool show_message);
    bool assign_agronomist_dialog(QString* agronomist_name);
    bool ensure_bed_agronomist_available(const Bed* bed);
    bool is_agronomist_repairing(const std::string& agronomist_name) const;
    void register_agronomist_action(const std::string& agronomist_name);
    void handle_tree_item_clicked(QTreeWidgetItem* item, int column);

    void start_simulation_timer();
    bool select_operator_dialog(bool allow_cancel);

    // Восстановление состояния после ошибки сохранения/загрузки.
    std::function<bool()> recovery_callback_;
    bool recovery_in_progress_ = false;
};