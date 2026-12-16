#pragma once

class MainWindowCore;
class QString;
class QTreeWidgetItem;

class StaffController final {
public:
    static bool select_operator_dialog(MainWindowCore& window, bool is_startup);
    static bool assign_agronomist_dialog(MainWindowCore& window, QString* selected_name);
    static void on_switch_operator_clicked(MainWindowCore& window);
    static void on_add_human_clicked(MainWindowCore& window);
    static void on_edit_human_clicked(MainWindowCore& window, int human_index);
    static void on_remove_human_clicked(MainWindowCore& window, int human_index);
};
