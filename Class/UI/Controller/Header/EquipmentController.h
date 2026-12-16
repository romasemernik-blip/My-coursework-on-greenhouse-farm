#pragma once

class MainWindowCore;
class QString;
class QTreeWidgetItem;

class EquipmentController final {
public:
    static void on_add_equipment_clicked(MainWindowCore& window);
    static void on_repair_equipment_clicked(MainWindowCore& window);
    static void on_toggle_selected_equipment_clicked(MainWindowCore& window);
};
