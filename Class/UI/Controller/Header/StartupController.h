#pragma once

class MainWindowCore;
class MainWindow;
class QString;
class QTreeWidgetItem;

class StartupController final {
public:
    static bool initialize_startup(MainWindow& window);
    static bool create_initial_farm_without_files(MainWindowCore& window);
    static bool load_source_folder(MainWindowCore& window, const QString& dir);
    static void recover_after_unhandled_error(MainWindowCore& window, const QString& message);
    static void on_load_all_clicked(MainWindowCore& window);
    static void on_create_greenhouse_clicked(MainWindowCore& window);
    static void on_switch_greenhouse_clicked(MainWindowCore& window);
};
