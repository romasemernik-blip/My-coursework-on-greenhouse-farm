#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/BedsWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QToolButton>
#include <QMenu>
#include <QAction>
#include <memory>
#include <QIcon>
#include <QDir>
#include <QScrollArea>
#include <QScrollBar>
#include <QFileInfo>
#include <cmath>
#include <algorithm>
#include <vector>
#include <QMetaObject>
#include <QMouseEvent>
#include <functional>

namespace {
class PlantSlotButton final : public QToolButton {
public:
    using QToolButton::QToolButton;
    std::function<void()> left_click_action;
protected:
    void mouseReleaseEvent(QMouseEvent* event) override {
        QToolButton::mouseReleaseEvent(event);
        if (event->button() == Qt::LeftButton && left_click_action) {
            left_click_action();
            event->accept();
        }
    }
 };

void apply_plant_state_style(PlantSlotButton& label, const Plant& plant,
                             bool is_light_on, QString& tooltip) {
    if (plant.get_is_dead()) {
        label.setText("УБРАТЬ");
        label.setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        label.setStyleSheet("QToolButton { background-color: #5b6470; color: white; border: 2px solid #991b1b; border-radius: 10px; font-weight: bold; }");
        tooltip += "\nРАСТЕНИЕ МЕРТВО\nЛКМ: убрать погибшее растение";
        return;
    }
    if (plant.get_is_mature()) {
        label.setText("ВЗРОСЛОЕ РАСТЕНИЕ");
        label.setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        label.setStyleSheet("QToolButton { background-color: #fff3bf; color: #713f12; border: 3px solid #d97706; border-radius: 10px; font-weight: bold; } QToolButton:hover { background-color: #fde68a; }");
        tooltip += "\nВЗРОСЛОЕ РАСТЕНИЕ\nЛКМ: собрать урожай";
        return;
    }
    label.setStyleSheet(is_light_on
        ? "QToolButton { background-color: #e8f5e9; color: #14532d; border: 2px solid #65a30d; border-radius: 10px; }"
        : "QToolButton { background-color: #f0fdf4; color: #166534; border: 2px solid #16a34a; border-radius: 10px; }");
    double hours_left = plant.get_hours_until_mature();
    if (is_light_on) hours_left /= 1.5;
    const auto days = static_cast<int>(hours_left / 24);
    const auto hours = static_cast<int>(std::fmod(hours_left, 24.0));
    const QString remaining = days > 0
        ? QString("%1 д. %2 ч.").arg(days).arg(hours)
        : QString("%1 ч.").arg(hours);
    label.setText(QString("До созревания\n%1").arg(remaining));
    label.setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    tooltip += days > 0
        ? QString("\nДо созревания: %1 д. %2 ч.").arg(days).arg(hours)
        : QString("\nДо созревания: %1 ч.").arg(hours);
}
}

BedsWidget::BedsWidget(QWidget *parent) : QWidget(parent) {
    auto* main_layout = make_parent_owned<QVBoxLayout>(this);

    info_label_ = make_parent_owned<QLabel>("Выберите грядку", this);
    info_label_->setStyleSheet("font-weight: bold; font-size: 14px; margin-bottom: 5px;");
    main_layout->addWidget(info_label_);

    grid_widget_ = make_parent_owned<QWidget>(this);
    grid_layout_ = make_parent_owned<QGridLayout>(grid_widget_);
    grid_widget_->setStyleSheet("background-color: #f0f0f0; border: 1px solid #ccc;");
    auto* grid_scroll = make_parent_owned<QScrollArea>(this);
    grid_scroll->setWidgetResizable(true);
    grid_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    grid_scroll->setWidget(grid_widget_);
    grid_scroll->setMinimumHeight(300);
    main_layout->addWidget(grid_scroll);

    auto* action_layout = make_parent_owned<QHBoxLayout>();
    add_button_ = make_parent_owned<QPushButton>("＋ Добавить грядку", this);
    add_button_->setEnabled(false);
    connect(add_button_, &QPushButton::clicked, this, &BedsWidget::add_bed_clicked);
    action_layout->addWidget(add_button_);

    auto make_menu_button = [this, action_layout](const QString& title) {
        auto* button = make_parent_owned<QToolButton>(this);
        button->setText(title);
        button->setPopupMode(QToolButton::InstantPopup);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setMinimumHeight(34);
        action_layout->addWidget(button);
        return button;
    };

    auto* bed_menu_button = make_menu_button("Грядка ▾");
    auto* plant_menu_button = make_menu_button("Растения ▾");
    auto* care_menu_button = make_menu_button("Уход ▾");

    auto* bed_menu = make_parent_owned<QMenu>(bed_menu_button);
    const QAction* remove_bed_action = bed_menu->addAction("Удалить выбранную грядку");
    const QAction* agronomist_action = bed_menu->addAction("Сменить ответственного агронома");
    bed_menu_button->setMenu(bed_menu);
    connect(remove_bed_action, &QAction::triggered, this, &BedsWidget::remove_bed_clicked);
    connect(agronomist_action, &QAction::triggered, this, &BedsWidget::change_agronomist_clicked);

    auto* plant_menu = make_parent_owned<QMenu>(plant_menu_button);
    const QAction* plant_action = plant_menu->addAction("Посадить растение");
    const QAction* collect_action = plant_menu->addAction("Собрать урожай");
    const QAction* remove_dead_action = plant_menu->addAction("Убрать погибшие растения");
    plant_menu_button->setMenu(plant_menu);
    connect(plant_action, &QAction::triggered, this, [this]() { emit plant_clicked(-1); });
    connect(collect_action, &QAction::triggered, this, &BedsWidget::collect_clicked);
    connect(remove_dead_action, &QAction::triggered, this, &BedsWidget::remove_dead_clicked);

    auto* care_menu = make_parent_owned<QMenu>(care_menu_button);
    const QAction* water_action = care_menu->addAction("Полить грядку");
    const QAction* fertilize_action = care_menu->addAction("Внести удобрение");
    const QAction* light_action = care_menu->addAction("Переключить освещение");
    care_menu_button->setMenu(care_menu);
    connect(water_action, &QAction::triggered, this, &BedsWidget::water_clicked);
    connect(fertilize_action, &QAction::triggered, this, &BedsWidget::fertilize_clicked);
    connect(light_action, &QAction::triggered, this, &BedsWidget::toggle_light_clicked);

    for (auto* button : {bed_menu_button, plant_menu_button, care_menu_button}) button->setEnabled(false);
    bed_action_button_ = bed_menu_button;
    plant_action_button_ = plant_menu_button;
    care_action_button_ = care_menu_button;
    main_layout->addLayout(action_layout);
}

void BedsWidget::set_visual_root(const QString& path) {
    visual_root_ = path;
    plant_visual_cache_.clear();
}

void BedsWidget::preload_plant_visuals(const QStringList& visual_ids) {
    plant_visual_cache_.clear();
    const QStringList stages = {"_begin.jpg", "_adult.jpg", "_died.jpg"};
    for (const QString& visual_id : visual_ids) {
        if (visual_id.isEmpty()) continue;
        bool complete = true;
        for (const QString& suffix : stages) {
            const QString key = visual_id + suffix;
            const QString path = QDir(QDir(visual_root_).filePath("plants/" + visual_id)).filePath(key);
            QPixmap image(path);
            if (image.isNull()) { complete = false; break; }
            plant_visual_cache_.insert(key, image);
        }
        if (!complete) {
            for (const QString& suffix : stages) plant_visual_cache_.remove(visual_id + suffix);
        }
    }
}

bool BedsWidget::has_plant_visuals(const QString& visual_id) const {
    return plant_visual_cache_.contains(visual_id + "_begin.jpg") &&
           plant_visual_cache_.contains(visual_id + "_adult.jpg") &&
           plant_visual_cache_.contains(visual_id + "_died.jpg");
}

void BedsWidget::set_greenhouse_available(bool available) {
    greenhouse_available_ = available;
    if (add_button_) add_button_->setEnabled(available);
}

void BedsWidget::clear() {
    while (std::unique_ptr<QLayoutItem> child{grid_layout_->takeAt(0)}) {
        std::unique_ptr<QWidget> widget{child->widget()};
    }
}

void BedsWidget::set_action_controls_enabled(bool enabled) {
    for (auto* button : {bed_action_button_, plant_action_button_, care_action_button_}) {
        if (button != nullptr) button->setEnabled(enabled);
    }
}

void BedsWidget::update_bed_summary(const Bed& bed, int capacity) {
    info_label_->setText(QString("Грядка | Размер: %1×%2 м | Посадочные места: %3 / %4 | Занято: %5 / %6 м² | Влажность: %7% | pH: %8 | Свет: %9% | Агроном: %10")
        .arg(bed.get_length()).arg(bed.get_width())
        .arg(bed.get_plant_count()).arg(capacity)
        .arg(bed.get_occupied_plant_area(), 0, 'f', 2).arg(bed.get_area(), 0, 'f', 2)
        .arg(bed.get_moisture()).arg(bed.get_soil_ph())
        .arg(bed.get_light_intensity()).arg(QString::fromStdString(bed.get_agronomist_name())));

    if (const QMenu* care_menu = care_action_button_ ? care_action_button_->menu() : nullptr) {
        const auto actions = care_menu->actions();
        // Полив остаётся доступен, чтобы при 100% показать понятное сообщение о блокировке.
        if (actions.size() > 1) actions[1]->setEnabled(bed.get_soil_ph() < 14.0);
    }
}

void BedsWidget::add_empty_slot(int slot, int row, int column) {
    auto* empty_slot = make_parent_owned<QToolButton>(this);
    empty_slot->setFixedSize(154, 190);
    empty_slot->setText("＋");
    empty_slot->setToolTip(QString("Свободное место №%1. Нажмите, чтобы посадить культуру.").arg(slot + 1));
    empty_slot->setStyleSheet("QToolButton { background: #e8f5e9; color: #388e3c; border: 1px dashed #81c784; font-size: 22px; } QToolButton:hover { background: #c8e6c9; }");
    connect(empty_slot, &QToolButton::clicked, this, [this, slot]() { emit plant_clicked(slot); });
    grid_layout_->addWidget(empty_slot, row, column);
}

void BedsWidget::connect_plant_context_menu(const QToolButton* button, int plant_index) {
    connect(button, &QToolButton::customContextMenuRequested, this,
        [this, button, plant_index](const QPoint& point) {
            show_plant_context_menu(button, plant_index, point);
        });
}

void BedsWidget::show_plant_context_menu(const QToolButton* button, int plant_index,
                                         const QPoint& point) {
    QMenu menu(this);
    const QAction* info = menu.addAction("Характеристики");
    const QAction* requirements = menu.addAction("Настроить требования растения");
    const QAction* water = menu.addAction("Полить");
    const QAction* fertilize = menu.addAction("Удобрить");
    const QAction* collect = menu.addAction("Собрать в склад");
    const QAction* remove_rotten = menu.addAction("Убрать сгнившее растение");
    const QAction* chosen = menu.exec(button->mapToGlobal(point));

    QString action;
    if (chosen == requirements) action = "requirements";
    else if (chosen == info) action = "info";
    else if (chosen == water) action = "water";
    else if (chosen == fertilize) action = "fertilize";
    else if (chosen == collect) action = "collect";
    else if (chosen == remove_rotten) action = "remove_rotten";
    if (!action.isEmpty()) {
        QMetaObject::invokeMethod(this, [this, plant_index, action]() {
            emit plant_context_action(plant_index, action);
        }, Qt::QueuedConnection);
    }
}

void BedsWidget::add_plant_slot(const Plant& plant, int plant_index,
                                int row, int column, bool is_light_on) {
    auto* label = make_parent_owned<PlantSlotButton>(this);
    label->setFixedSize(154, 190);
    label->setCursor(Qt::PointingHandCursor);
    if (plant.get_is_dead()) {
        label->left_click_action = [this, plant_index]() {
            QMetaObject::invokeMethod(this, [this, plant_index]() {
                emit plant_context_action(plant_index, "remove_rotten");
            }, Qt::QueuedConnection);
        };
    } else if (plant.get_is_mature()) {
        label->left_click_action = [this, plant_index]() {
            QMetaObject::invokeMethod(this, [this, plant_index]() {
                emit plant_context_action(plant_index, "collect");
            }, Qt::QueuedConnection);
        };
    }
    label->setText(QString());
    label->setToolButtonStyle(Qt::ToolButtonIconOnly);
    QString suffix = "_begin.jpg";
    if (plant.get_is_dead()) suffix = "_died.jpg";
    else if (plant.get_is_mature()) suffix = "_adult.jpg";
    if (const QString key = QString::fromStdString(plant.get_visual_id()) + suffix;
        plant_visual_cache_.contains(key)) {
        const QPixmap visible = plant_visual_cache_.value(key).scaled(
            QSize(140, 140), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        label->setIcon(QIcon(visible));
        label->setIconSize(QSize(140, 140));
    }
    label->setContextMenuPolicy(Qt::CustomContextMenu);
    connect_plant_context_menu(label, plant_index);

    QString tooltip = QString("Тип: %1\nЗдоровье: %2%\nСтадия: %3\nПлощадь: %4 м²")
        .arg(QString::fromStdString(plant.get_type())).arg(plant.get_current_health())
        .arg(QString::fromStdString(growth_stage_to_string(plant.get_stage())))
        .arg(plant.get_occupied_area(), 0, 'f', 2);
    apply_plant_state_style(*label, plant, is_light_on, tooltip);
    label->setToolTip(tooltip);
    grid_layout_->addWidget(label, row, column);
}

void BedsWidget::populate_bed_slots(const Bed& bed, int capacity, bool is_light_on) {
    std::vector slot_plants(static_cast<std::size_t>(capacity), static_cast<const Plant*>(nullptr));
    std::vector slot_plant_indices(static_cast<std::size_t>(capacity), -1);
    for (std::size_t index = 0; index < bed.get_plant_count(); ++index) {
        const Plant* plant = bed.get_plant(index);
        if (plant == nullptr || capacity <= 0) continue;
        int slot = plant->get_bed_slot_index();
        if (slot < 0 || slot >= capacity || slot_plants[static_cast<std::size_t>(slot)] != nullptr) {
            slot = static_cast<int>(index);
        }
        if (slot >= 0 && slot < capacity && slot_plants[static_cast<std::size_t>(slot)] == nullptr) {
            slot_plants[static_cast<std::size_t>(slot)] = plant;
            slot_plant_indices[static_cast<std::size_t>(slot)] = static_cast<int>(index);
        }
    }
    for (int slot = 0; slot < capacity; ++slot) {
        const auto row = slot / 4;
        const auto row_start = row * 4;
        const auto row_count = std::min(4, capacity - row_start);
        const auto column = slot % 4 + (4 - row_count) / 2;
        const Plant* plant = slot_plants[static_cast<std::size_t>(slot)];
        if (plant == nullptr) add_empty_slot(slot, row, column);
        else add_plant_slot(*plant, slot_plant_indices[static_cast<std::size_t>(slot)], row, column, is_light_on);
    }
}

void BedsWidget::set_bed(const Bed* bed, bool is_light_on, double current_time_hours) {
    Q_UNUSED(current_time_hours)
    clear();
    if (add_button_ != nullptr) add_button_->setEnabled(greenhouse_available_);
    if (bed == nullptr) {
        info_label_->setText(greenhouse_available_
            ? "Теплица выбрана. Выберите грядку или добавьте новую."
            : "Сначала загрузите теплицу.");
        set_action_controls_enabled(false);
        return;
    }
    set_action_controls_enabled(true);
    constexpr double plant_cell_area = 0.25;
    const auto capacity = static_cast<int>(std::floor((bed->get_area() + 1e-9) / plant_cell_area));
    update_bed_summary(*bed, capacity);
    populate_bed_slots(*bed, capacity, is_light_on);
}
