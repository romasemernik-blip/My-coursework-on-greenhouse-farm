#pragma once
#include <QWidget>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QString>
#include <QStringList>
#include <QHash>
#include <QPixmap>
#include "Class/Base/Header/Bed.h"

class BedsWidget : public QWidget {
    Q_OBJECT
public:
    explicit BedsWidget(QWidget *parent = nullptr);

    // Метод для обновления интерфейса при выборе грядки
    void set_bed(const Bed* bed, bool is_light_on, double current_time_hours);
    void clear();
    void set_visual_root(const QString& path);
    void preload_plant_visuals(const QStringList& visual_ids);
    bool has_plant_visuals(const QString& visual_id) const;
    void set_greenhouse_available(bool available);

signals:
    // Сигналы для MainWindow
    void add_bed_clicked();
    void remove_bed_clicked();
    void plant_clicked(int slot_index);
    void collect_clicked();
    void water_clicked();
    void fertilize_clicked();
    void toggle_light_clicked();
    void remove_dead_clicked();
    void change_agronomist_clicked();\n    void change_product_warehouse_clicked();
    void toggle_greenhouse_conditioner_clicked();
    void configure_bed_temperature_clicked();
    void configure_bed_co2_clicked();
    void plant_context_action(int plant_index, const QString& action);

private:
    void set_action_controls_enabled(bool enabled);
    void update_bed_summary(const Bed& bed, int capacity);
    void populate_bed_slots(const Bed& bed, int capacity, bool is_light_on);
    void add_empty_slot(int slot, int row, int column);
    void add_plant_slot(const Plant& plant, int plant_index, int row, int column, bool is_light_on);
    void connect_plant_context_menu(const QToolButton* button, int plant_index);
    void show_plant_context_menu(const QToolButton* button, int plant_index, const QPoint& point);

    QLabel* info_label_;
    QWidget* grid_widget_;
    QGridLayout* grid_layout_;
    QString visual_root_;
    QHash<QString, QPixmap> plant_visual_cache_;
    QPushButton* add_button_ = nullptr;
    QToolButton* bed_action_button_ = nullptr;
    QToolButton* plant_action_button_ = nullptr;
    QToolButton* care_action_button_ = nullptr;
    QToolButton* equipment_action_button_ = nullptr;
    bool greenhouse_available_ = false;
};