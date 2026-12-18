#pragma once

#include "Class/UI/Header/MainWindow_state.h"

class MainWindowCore;
class QString;
class QTreeWidgetItem;

class PersistenceController final {
public:
    static void save_current_data(MainWindowCore& window, bool show_message);
    static void load_farm_shared_state(MainWindowCore& window);
    static void save_farm_shared_state(const MainWindowCore& window);
    static void schedule_auto_save(MainWindowCore& window);
    static void save_schedule_data(const MainWindowCore& window);
    static void restore_schedule_operation(MainWindowCore& window, const MainWindowScheduleRecord& record);
    static void load_schedule_data(MainWindowCore& window);
    static void on_export_storage_clicked(MainWindowCore& window, bool crops_only);
    static void on_add_schedule_operation_clicked(MainWindowCore& window);
    static void on_edit_schedule_operation_clicked(MainWindowCore& window, std::size_t operation_index);
};
