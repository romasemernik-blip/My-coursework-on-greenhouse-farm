#pragma once

class MainWindowCore;
class QString;
class QTreeWidgetItem;

class PlantController final {
public:
    static void show_selected_plant(MainWindowCore& window, int row);
    static void collect_selected_plant(MainWindowCore& window);
    static void remove_selected_plant(MainWindowCore& window);
    static void on_tree_item_clicked(MainWindowCore& window, QTreeWidgetItem* item, int column);
    static void on_add_bed_clicked(MainWindowCore& window);
    static void on_remove_bed_clicked(MainWindowCore& window);
    static void on_plant_clicked(MainWindowCore& window, int slot_index);
    static void on_change_bed_agronomist_clicked(MainWindowCore& window);
    static void on_water_clicked(MainWindowCore& window);
    static void on_fertilize_clicked(MainWindowCore& window);
    static void on_toggle_bed_light_clicked(MainWindowCore& window);
    static void on_collect_to_storage_clicked(MainWindowCore& window);
    static void on_remove_dead_clicked(MainWindowCore& window);
    static void on_apply_soil_conditioner_clicked(MainWindowCore& window);
    static void on_configure_bed_temperature_clicked(MainWindowCore& window);
    static void on_configure_bed_co2_clicked(MainWindowCore& window);
    static void on_plant_context_action(MainWindowCore& window, int plant_index, const QString& action);
};
