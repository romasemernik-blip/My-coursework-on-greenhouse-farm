#include "Class/UI/Header/MainWindow_ui_dependencies.h"
#include "Class/UI/Header/MainWindow_runtime_support.h"
#include "Class/UI/Header/Greenhouse_map_painter.h"
#include <QObject>
#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/MainWindow.h"
#include "Class/Manager/File_manager/Header/Storage_loader.h"
#include "Class/Manager/File_manager/Header/Human_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Weather/Header/Clear.h"
#include "Class/Inheritor/Weather/Header/Rain.h"
#include "Class/Inheritor/Weather/Header/Storm.h"
#include "Class/Inheritor/Weather/Header/Snow.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Air_conditioner.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_regulator.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_generator.h" 
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Solar_panel.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Soil_conditioner_equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Humidity_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Fertilizer_Equipment.h"
#include "Class/Inheritor/Operation/Header/Auto_Operation.h"
#include "Class/Inheritor/Human/Header/Agronomist.h"
#include "Class/Inheritor/Human/Header/Operator.h"
#include "Class/Manager/Authorization/Header/Authorization_manager.h"
#include "Class/Manager/Visual_loader/Header/Visual_asset_loader.h"
#include "Class/Manager/Planting/Header/Planting_service.h"
#include "Class/Manager/Equipment_service/Header/Equipment_repair_service.h"
#include "Class/Manager/Bed_care/Header/Bed_care_service.h"
#include "Class/Manager/Bed_management/Header/Bed_management_service.h"
#include "Class/Manager/Simulation/Header/Simulation_service.h"
#include "Class/Manager/Factory/Header/Equipment_factory.h"
#include "Class/Manager/Factory/Header/Human_factory.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QComboBox>
#include <QMap>
#include <QFileDialog>
#include <QMessageBox>
#include <QSplitter>
#include <QInputDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QDate>
#include <QFileInfo>
#include <QFile>
#include <QLabel>
#include <QPixmap>
#include <QMenu>
#include <QTableWidgetItem>
#include <QSize>
#include <QBrush>
#include <QIcon>
#include <QHeaderView>
#include <QScrollBar>
#include <QSizePolicy>
#include <QProgressBar>
#include <QFrame>
#include <QTimer>
#include <QCloseEvent>
#include <cmath>
#include <QDateTime>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDir>
#include <QDebug>
#include <QColor>
#include <QFont>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <array>
#include <random>
#include <stdexcept>
#include <QStringList>
#include <QTextStream>
#include "Class/UI/Controller/Header/PlantController.h"
#include "Class/UI/Controller/Header/EquipmentController.h"
#include "Class/UI/Controller/Header/StaffController.h"

namespace {
struct SelectedCatalogPlant {
    Bed* bed = nullptr;
    const Plant* plant = nullptr;
    int plant_index = -1;
};

SelectedCatalogPlant selected_catalog_plant(MainWindowState& state) {
    const auto* item = state.widgets.plant_catalog_widget_
        ? state.widgets.plant_catalog_widget_->currentItem() : nullptr;
    if (!state.model.greenhouse_ || !item) return {};
    const int bed_index = item->data(Qt::UserRole).toInt();
    const int plant_index = item->data(Qt::UserRole + 1).toInt();
    if (bed_index < 0 || plant_index < 0 ||
        static_cast<std::size_t>(bed_index) >= state.model.greenhouse_->get_bed_count()) return {};
    Bed* bed = state.model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
    if (!bed || static_cast<std::size_t>(plant_index) >= bed->get_plant_count()) return {};
    return {bed, bed->get_plant(static_cast<std::size_t>(plant_index)), plant_index};
}

class GreenhousePlacementMap final : public QWidget {
public:
    explicit GreenhousePlacementMap(const Greenhouse& greenhouse, QWidget* parent = nullptr, bool interactive = true)
        : QWidget(parent), greenhouse_(greenhouse), interactive_(interactive) {
        setMinimumSize(620, 340);
        setMouseTracking(true);
        setToolTip("Зажмите левую кнопку мыши в начальной точке, протяните до нужного размера и отпустите.");
    }
    void set_bed_size(double length, double width) { bed_length_ = length; bed_width_ = width; update(); }
    void set_highlighted_bed(int index) { highlighted_bed_ = index; update(); }
    void set_bed_selection_callback(std::function<void(int)> callback) { bed_selection_callback_ = std::move(callback); }
    void set_position_callback(std::function<void(double,double,double,double)> callback) { selected_callback_ = std::move(callback); }
    bool has_selection() const noexcept { return selected_x_ >= 0.0 && selected_y_ >= 0.0; }
    bool selection_valid() const { return has_selection() && placement_valid(selected_x_, selected_y_); }
    double selected_x() const noexcept { return selected_x_; }
    double selected_y() const noexcept { return selected_y_; }
    double selected_bed_length() const noexcept { return bed_length_; }
    double selected_bed_width() const noexcept { return bed_width_; }
    void clear_selection() {
        selected_x_ = -1.0;
        selected_y_ = -1.0;
        update();
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QRectF area = map_area();
        painter.fillRect(rect(), QColor("#f2f6f1"));
        greenhouse_map_painter::draw_floor(painter, area);
        const double scale = scale_factor();
        greenhouse_map_painter::draw_grid(painter, area, scale,
            greenhouse_.get_length(), greenhouse_.get_width());
        greenhouse_map_painter::draw_beds(painter, greenhouse_, area, scale,
            [this](std::size_t index, const Bed*) {
                return index == static_cast<std::size_t>(highlighted_bed_);
            });
        if (has_selection()) {
            const bool valid = placement_valid(selected_x_, selected_y_);
            QRectF r(area.left()+selected_x_*scale, area.top()+selected_y_*scale,
                     bed_length_*scale, bed_width_*scale);
            QLinearGradient preview_gradient(r.topLeft(), r.bottomRight());
            preview_gradient.setColorAt(0.0, valid ? QColor(76, 175, 112, 165) : QColor(220, 90, 85, 165));
            preview_gradient.setColorAt(1.0, valid ? QColor(34, 125, 75, 165) : QColor(165, 45, 45, 165));
            painter.setBrush(preview_gradient);
            painter.setPen(QPen(valid ? QColor("#176b35") : QColor("#a52222"), 2, Qt::DashLine));
            painter.drawRoundedRect(r, 6, 6);
            painter.setPen(valid ? QColor("#104d28") : QColor("#8b1d1d"));
            painter.drawText(r, Qt::AlignCenter, QString("%1 × %2")
                .arg(bed_length_,0,'f',1).arg(bed_width_,0,'f',1));
        }
        painter.setPen(QColor("#35483a"));
        if (!interactive_) {
            painter.drawText(QRectF(area.left(), area.bottom()+5, area.width(), 18), Qt::AlignCenter,
                             QString("%1 × %2 м").arg(greenhouse_.get_length()).arg(greenhouse_.get_width()));
        }
    }
    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton) return;
        const QRectF area = map_area();
        if (!interactive_) {
            if (area.contains(event->pos())) {
                select_bed_at(event->pos(), area);
                event->accept();
            }
            return;
        }
        if (!area.contains(event->pos())) return;
        begin_drag(event->pos(), area);
        event->accept();
    }
    void mouseMoveEvent(QMouseEvent* event) override {
        if (interactive_ && dragging_) update_drag_selection(event->pos());
    }
    void mouseReleaseEvent(QMouseEvent* event) override {
        if (!interactive_ || !dragging_ || event->button() != Qt::LeftButton) return;
        update_drag_selection(event->pos());
        dragging_ = false;
        releaseMouse();
        event->accept();
    }
private:
    void select_bed_at(const QPoint& point, const QRectF& area) {
        const double scale = scale_factor();
        for (std::size_t index = 0; index < greenhouse_.get_bed_count(); ++index) {
            const Bed* bed = greenhouse_.get_bed(index);
            if (!bed) continue;
            if (const QRectF bed_rect(area.left() + bed->get_position_x() * scale,
                    area.top() + bed->get_position_y() * scale,
                    bed->get_length() * scale, bed->get_width() * scale);
                !bed_rect.contains(point)) continue;
            highlighted_bed_ = static_cast<int>(index);
            update();
            if (bed_selection_callback_) bed_selection_callback_(highlighted_bed_);
            return;
        }
    }

    void begin_drag(const QPoint& point, const QRectF& area) {
        dragging_ = true;
        const double scale = scale_factor();
        anchor_x_ = std::round(((point.x() - area.left()) / scale) * 2.0) / 2.0;
        anchor_y_ = std::round(((point.y() - area.top()) / scale) * 2.0) / 2.0;
        update_drag_selection(point);
        grabMouse();
    }

    void update_drag_selection(const QPoint& point) {
        const QRectF area = map_area();
        const double scale = scale_factor();
        const double px = std::clamp((point.x()-area.left())/scale, 0.0, greenhouse_.get_length());
        const double py = std::clamp((point.y()-area.top())/scale, 0.0, greenhouse_.get_width());
        const double end_x = std::round(px*2.0)/2.0;
        const double end_y = std::round(py*2.0)/2.0;
        selected_x_ = std::min(anchor_x_, end_x);
        selected_y_ = std::min(anchor_y_, end_y);
        bed_length_ = std::clamp(std::abs(end_x-anchor_x_), 0.5, 8.0);
        bed_width_ = std::clamp(std::abs(end_y-anchor_y_), 0.5, 8.0);
        // Размеры и координаты привязаны к сетке 0,5 м.
        if (selected_x_ + bed_length_ > greenhouse_.get_length())
            selected_x_ = std::max(0.0, greenhouse_.get_length()-bed_length_);
        if (selected_y_ + bed_width_ > greenhouse_.get_width())
            selected_y_ = std::max(0.0, greenhouse_.get_width()-bed_width_);
        update();
        if (selected_callback_) selected_callback_(selected_x_, selected_y_, bed_length_, bed_width_);
    }
    QRectF map_area() const {
        const double margin = 28.0;
        const double available_w = std::max(100.0, width()-2*margin);
        const double available_h = std::max(100.0, height()-70.0);
        const double scale = std::min(available_w/greenhouse_.get_length(), available_h/greenhouse_.get_width());
        const double w = greenhouse_.get_length() * scale;
        const double h = greenhouse_.get_width() * scale;
        return QRectF((width()-w)/2.0, 30.0+(available_h-h)/2.0, w, h);
    }
    double scale_factor() const {
        const QRectF area = map_area();
        return area.width()/greenhouse_.get_length();
    }
    bool placement_valid(double x, double y) const {
        if (bed_length_ > 8.0 || bed_width_ > 8.0 || bed_length_ * bed_width_ > 64.0 || x < 0 || y < 0 || x+bed_length_ > greenhouse_.get_length()+1e-9 ||
            y+bed_width_ > greenhouse_.get_width()+1e-9) return false;
        for (std::size_t i=0; i<greenhouse_.get_bed_count(); ++i) {
            const Bed* bed = greenhouse_.get_bed(i);
            const bool separated = x+bed_length_ <= bed->get_position_x()+1e-9 ||
                bed->get_position_x()+bed->get_length() <= x+1e-9 ||
                y+bed_width_ <= bed->get_position_y()+1e-9 ||
                bed->get_position_y()+bed->get_width() <= y+1e-9;
            if (!separated) return false;
        }
        return true;
    }
    const Greenhouse& greenhouse_;
    double bed_length_ = 2.0;
    double bed_width_ = 1.0;
    double selected_x_ = -1.0;
    double selected_y_ = -1.0;
    std::function<void(double,double,double,double)> selected_callback_;
    std::function<void(int)> bed_selection_callback_;
    int highlighted_bed_ = -1;
    double anchor_x_ = 0.0;
    double anchor_y_ = 0.0;
    bool dragging_ = false;
    bool interactive_ = true;
};

struct SingleUseEquipmentSelection {
    Single_use_equipment* equipment = nullptr;
    bool cancelled = false;
};

SingleUseEquipmentSelection select_single_use_equipment(
        QWidget* parent, Greenhouse* greenhouse, const QString& equipment_type,
        const QString& dialog_title) {
    if (!greenhouse) return {};
    std::vector<Single_use_equipment*> devices;
    QStringList names;
    for (std::size_t index = 0; index < greenhouse->get_equipment_count(); ++index) {
        Equipment* equipment = greenhouse->get_equipment(index);
        if (!equipment || QString::fromStdString(equipment->get_type()) != equipment_type) {
            continue;
        }
        if (auto* device = dynamic_cast<Single_use_equipment*>(equipment)) {
            devices.push_back(device);
            names << QString::fromStdString(device->get_name());
        }
    }
    if (devices.empty()) return {};
    if (devices.size() == 1) return {devices.front(), false};

    bool accepted = false;
    const QString selected_name = QInputDialog::getItem(parent, dialog_title,
        "Какое оборудование использовать для выбранной грядки?", names, 0, false, &accepted);
    if (!accepted) return {nullptr, true};
    const int selected_index = names.indexOf(selected_name);
    if (selected_index < 0) return {nullptr, true};
    return {devices[static_cast<std::size_t>(selected_index)], false};
}

// Извлечено из on_add_bed_clicked для снижения когнитивной сложности.
bool create_bed_dialog(QWidget* parent, const Greenhouse& greenhouse,
                       double& out_length, double& out_width,
                       double& out_x, double& out_y) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Добавление грядки");
    dialog.setMinimumSize(760, 600);
    dialog.setStyleSheet("QDialog{background:#f4f8f3;} QLabel{color:#294d37;} QDialogButtonBox QPushButton{background:#39764b;color:white;border:0;border-radius:8px;padding:8px 18px;font-weight:600;} QDialogButtonBox QPushButton:hover{background:#2f633e;}");
    auto* layout = make_parent_owned<QVBoxLayout>(&dialog);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);
    auto* hint = make_parent_owned<QLabel>("<b>Размещение грядки</b><br><span style='color:#617565'>Зажмите левую кнопку мыши и протяните прямоугольник по свободной площади теплицы.</span>", &dialog);
    hint->setTextFormat(Qt::RichText);
    hint->setWordWrap(true);
    hint->setStyleSheet("QLabel{background:#e8f2e9;border:1px solid #cbdccc;border-radius:10px;padding:11px 14px;color:#294d37;}");
    layout->addWidget(hint);
    auto* map_frame = make_parent_owned<QFrame>(&dialog);
    map_frame->setObjectName("bed_map_frame");
    map_frame->setStyleSheet("QFrame#bed_map_frame{background:#ffffff;border:1px solid #d5e2d6;border-radius:12px;padding:5px;}");
    auto* map_layout = make_parent_owned<QVBoxLayout>(map_frame);
    map_layout->setContentsMargins(5,5,5,5);
    auto* map = make_parent_owned<GreenhousePlacementMap>(greenhouse, map_frame);
    map_layout->addWidget(map);
    layout->addWidget(map_frame, 1);
    auto* position_label = make_parent_owned<QLabel>("Размер: — × — м", &dialog);
    position_label->setAlignment(Qt::AlignCenter);
    position_label->setStyleSheet("font-size: 13pt; font-weight: 700; color: #24543a; background:#ffffff; border:1px solid #d8e5d9; border-radius:9px; padding:8px;");
    layout->addWidget(position_label);
    map->set_position_callback([position_label](double, double, double length, double width) {
        position_label->setText(QString("Размер: %1 × %2 м")
            .arg(length,0,'f',1).arg(width,0,'f',1));
    });
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Создать грядку");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, map]() {
        if (!map->has_selection()) {
            QMessageBox::warning(&dialog, "Грядка не нарисована", "Нарисуйте грядку мышью на плане теплицы.");
            return;
        }
        if (!map->selection_valid()) {
            QMessageBox::warning(&dialog, "Недопустимый размер или положение",
                "Площадь грядки должна быть не более 64 м². Также проверьте пересечения и границы теплицы.");
            return;
        }
        dialog.accept();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || !map->selection_valid()) return false;
    out_length = map->selected_bed_length();
    out_width = map->selected_bed_width();
    out_x = map->selected_x();
    out_y = map->selected_y();
    return true;
}

// Извлечено из on_remove_bed_clicked для снижения когнитивной сложности.
int select_bed_for_removal(QWidget* parent, const Greenhouse& greenhouse) {
    QDialog selection_dialog(parent);
    selection_dialog.setWindowTitle("Удаление грядки");
    selection_dialog.setMinimumSize(760, 560);
    selection_dialog.setStyleSheet("QDialog{background:#f4f6f7;} QLabel{color:#34495e;} QDialogButtonBox QPushButton{background:#a64b45;color:white;border:0;border-radius:8px;padding:8px 18px;font-weight:600;} QDialogButtonBox QPushButton:hover{background:#873b36;} QDialogButtonBox QPushButton:disabled{background:#c9cdd0;color:#6b7280;}");
    auto* selection_layout = make_parent_owned<QVBoxLayout>(&selection_dialog);
    selection_layout->setContentsMargins(16,16,16,16);
    selection_layout->setSpacing(10);
    auto* hint = make_parent_owned<QLabel>("<b>Удаление грядки</b><br><span style='color:#6b625b'>Выберите грядку на плане. Свободные участки останутся нейтральными, выбранная грядка подсветится.</span>", &selection_dialog);
    hint->setTextFormat(Qt::RichText);
    hint->setWordWrap(true);
    hint->setStyleSheet("QLabel{background:#f8eee9;border:1px solid #ead4ca;border-radius:10px;padding:11px 14px;color:#70483d;}");
    selection_layout->addWidget(hint);
    auto* map_frame = make_parent_owned<QFrame>(&selection_dialog);
    map_frame->setStyleSheet("QFrame{background:#ffffff;border:1px solid #e3d8d2;border-radius:12px;padding:5px;}");
    auto* map_layout = make_parent_owned<QVBoxLayout>(map_frame);
    map_layout->setContentsMargins(5,5,5,5);
    auto* map = make_parent_owned<GreenhousePlacementMap>(greenhouse, map_frame, false);
    map_layout->addWidget(map);
    selection_layout->addWidget(map_frame, 1);
    auto* selected_label = make_parent_owned<QLabel>("Грядка не выбрана", &selection_dialog);
    selected_label->setAlignment(Qt::AlignCenter);
    selected_label->setStyleSheet("font-size:12pt;font-weight:700;color:#345a3d;padding:6px;");
    int selected_bed_index = -1;
    selection_layout->addWidget(selected_label);
    auto* buttons = make_parent_owned<QDialogButtonBox>(&selection_dialog);
    auto* delete_button = buttons->addButton("Удалить грядку", QDialogButtonBox::AcceptRole);
    delete_button->setEnabled(false);
    const auto* cancel_button = buttons->addButton(QDialogButtonBox::Cancel);
    selection_layout->addWidget(buttons);
    map->set_bed_selection_callback([&selected_bed_index, selected_label, map, delete_button](int index) {
        selected_bed_index = index;
        map->set_highlighted_bed(index);
        selected_label->setText(QString("Выбрана грядка №%1").arg(index + 1));
        delete_button->setEnabled(true);
    });
    QObject::connect(delete_button, &QPushButton::clicked, &selection_dialog, [&selection_dialog, &selected_bed_index]() {
        if (selected_bed_index >= 0) selection_dialog.accept();
    });
    QObject::connect(cancel_button, &QPushButton::clicked, &selection_dialog, &QDialog::reject);
    if (selection_dialog.exec() != QDialog::Accepted || selected_bed_index < 0) return -1;
    return selected_bed_index;
}

// Извлечено из on_remove_bed_clicked: проверка склада и переработка растений в компост.
bool recycle_bed_plants_to_compost(QWidget* parent, const Bed& bed, Storage& storage,
                                   std::size_t& out_plant_count, double& out_compost_amount) {
    constexpr double compost_per_plant_kg = 0.10;
    out_plant_count = bed.get_plant_count();
    out_compost_amount = static_cast<double>(out_plant_count) * compost_per_plant_kg;
    if (out_compost_amount > storage.get_free_space() + 1e-9) {
        QMessageBox::warning(parent, "Недостаточно места на складе",
            QString("Для переработки %1 растений потребуется %2 кг места.\nСвободно на основном складе: %3 кг.\n\nОсвободите склад и повторите удаление грядки.")
                .arg(out_plant_count).arg(out_compost_amount, 0, 'f', 2)
                .arg(storage.get_free_space(), 0, 'f', 2));
        return false;
    }
    if (out_compost_amount > 0.0)
        storage.add("Органическое удобрение (компост)", out_compost_amount);
    return true;
}

// Извлечено из on_remove_dead_clicked: выдача удобрения и пополнение дозатора
// за одно погибшее растение.
void yield_from_dead_plant(MainWindowState& state) {
    constexpr double fertilizer_yield = 0.25;
    if (state.model.storage_.get_free_space() >= fertilizer_yield)
        state.model.storage_.add("Удобрение", fertilizer_yield);
    if (!state.model.greenhouse_) return;
    for (std::size_t i = 0; i < state.model.greenhouse_->get_equipment_count(); ++i) {
        Equipment* equipment = state.model.greenhouse_->get_equipment(i);
        if (equipment && equipment->get_type() == "Fertilizer_equipment") {
            if (auto* fertilizer = dynamic_cast<Single_use_equipment*>(equipment))
                fertilizer->add_resource(fertilizer_yield);
            break;
        }
    }
}
}





void PlantController::show_selected_plant(MainWindowCore& window, int row) {
    if (window.state().model.greenhouse_ == nullptr || row < 0) return;
    const QListWidgetItem* item = window.state().widgets.plant_catalog_widget_->item(row);
    if (item == nullptr) return;
    const int bed_index = item->data(Qt::UserRole).toInt();
    const int plant_index = item->data(Qt::UserRole + 1).toInt();
    if (bed_index < 0 || plant_index < 0 ||
        static_cast<std::size_t>(bed_index) >= window.state().model.greenhouse_->get_bed_count()) return;
    const Bed* bed = window.state().model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
    const Plant* plant = bed != nullptr && static_cast<std::size_t>(plant_index) < bed->get_plant_count()
        ? bed->get_plant(static_cast<std::size_t>(plant_index)) : nullptr;
    if (plant == nullptr) return;

    QString plant_state;
    if (plant->get_is_dead()) {
        plant_state = "Сгнило";
    } else if (plant->get_is_mature()) {
        plant_state = "Взрослое растение — можно собрать";
    } else {
        plant_state = QString::fromStdString(growth_stage_to_string(plant->get_stage()));
    }
    const QString culture_name = QString::fromStdString(plant->get_type()).toHtmlEscaped();
    const QString stage_name = QString::fromStdString(growth_stage_to_string(plant->get_stage())).toHtmlEscaped();
    QString state_color = "#477da5";
    if (plant->get_is_dead()) {
        state_color = "#a64b45";
    } else if (plant->get_is_mature()) {
        state_color = "#347b4b";
    }
    const QString progress = QString::number(
        std::clamp(plant->get_stage_progress() * 100.0, 0.0, 100.0), 'f', 1);
    window.state().widgets.plant_details_label_->setText(QString(
        "<div style='font-size:19px;font-weight:700;color:#203b2a'>%1</div>"
        "<div style='margin:5px 0 12px;color:%2;font-weight:700'>● %3</div>"
        "<table width='100%' cellspacing='7'>"
        "<tr><td><b>Здоровье</b><br><span style='font-size:16px'>%4%</span></td><td><b>Высота</b><br><span style='font-size:16px'>%5 см</span></td><td><b>Прогресс стадии</b><br><span style='font-size:16px'>%6%</span></td></tr>"
        "<tr><td colspan='3'><div style='height:8px;background:#dce8dc;border-radius:4px'><div style='height:8px;width:%6%;background:#5b9b68;border-radius:4px'></div></div></td></tr>"
        "<tr><td><b>Стадия</b><br>%7</td><td><b>До созревания</b><br>%8 ч</td><td><b>Требование к воде</b><br>%9%</td></tr>"
        "</table><hr style='border:0;border-top:1px solid #dce8dc'>"
        "<b>Оптимальные условия выращивания</b><br>"
        "Температура: %10 °C&nbsp;&nbsp; · &nbsp;&nbsp;Влажность: %11%<br>"
        "Освещённость: %12%<br>Кислотность почвы (pH): %13&nbsp;&nbsp; · &nbsp;&nbsp;CO₂: %14 ppm<br>"
        "Скорость роста: %15<br>Занимаемая площадь: %16 м²")
        .arg(culture_name, state_color, plant_state)
        .arg(plant->get_current_health(), 0, 'f', 1)
        .arg(plant->get_height(), 0, 'f', 1).arg(progress).arg(stage_name)
        .arg(plant->get_hours_until_mature(), 0, 'f', 1)
        .arg(plant->get_water_requirement(), 0, 'f', 1)
        .arg(plant->get_optimal_temperature(), 0, 'f', 1)
        .arg(plant->get_optimal_humidity(), 0, 'f', 1)
        .arg(plant->get_optimal_light_intensity(), 0, 'f', 1)
        .arg(plant->get_optimal_ph(), 0, 'f', 1)
        .arg(plant->get_optimal_co2(), 0, 'f', 0)
        .arg(plant->get_culture_growth_speed(), 0, 'f', 2)
        .arg(plant->get_occupied_area(), 0, 'f', 2));

    if (window.state().widgets.plant_collect_button_ != nullptr) {
        window.state().widgets.plant_collect_button_->setEnabled(plant->get_is_mature() && !plant->get_is_dead());
    }
    if (window.state().widgets.plant_remove_button_ != nullptr) {
        window.state().widgets.plant_remove_button_->setEnabled(plant->get_is_dead());
    }
    const QString visual_id = QString::fromStdString(plant->get_visual_id());
    QString suffix = "_begin.jpg";
    if (plant->get_is_dead()) {
        suffix = "_died.jpg";
    } else if (plant->get_is_mature()) {
        suffix = "_adult.jpg";
    }
    QString image_path = QDir(window.state().paths.current_save_folder_).filePath(
        "visuals/plants/" + visual_id + "/" + visual_id + suffix);
    if (!QFileInfo::exists(image_path)) {
        image_path = QDir(QCoreApplication::applicationDirPath()).filePath(
            "visuals/plants/" + visual_id + "/" + visual_id + suffix);
    }
    const QPixmap pixmap(image_path);
    if (!pixmap.isNull()) {
        window.state().widgets.plant_visual_label_->setPixmap(
            pixmap.scaled(640, 480, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    } else {
        window.state().widgets.plant_visual_label_->setPixmap(QPixmap());
        window.state().widgets.plant_visual_label_->setText("Изображение растения не найдено");
    }
}

void PlantController::collect_selected_plant(MainWindowCore& window) {
    const SelectedCatalogPlant selected = selected_catalog_plant(window.state());
    Bed* bed = selected.bed;
    const Plant* plant = selected.plant;
    const int plant_index = selected.plant_index;
    if (!bed || !plant) return;
    if (plant == nullptr || !plant->get_is_mature() || plant->get_is_dead()) return;
    if (bed->get_agronomist_name().empty()) {
        QMessageBox::warning(&window, "Не назначен агроном", "Назначьте агронома этой грядке перед сбором урожая.");
        return;
    }
    if (!MainWindowRuntimeSupport::ensure_bed_agronomist_available(window, window.state(), bed)) return;
    const QString type = QString::fromStdString(plant->get_type());
    try {
        Storage* destination = &window.state().model.storage_;
        if (const QString warehouse_name = QString::fromStdString(bed->get_product_warehouse_name());
            warehouse_name != "Основной склад") {
            const auto found = std::find_if(window.state().model.additional_warehouses_.begin(),
                window.state().model.additional_warehouses_.end(),
                [&warehouse_name](const MainWindowWarehouse& item) { return item.name == warehouse_name; });
            if (found != window.state().model.additional_warehouses_.end()) destination = &found->storage;
        }
        Bed_care_service{}.collect_plant(*bed, static_cast<std::size_t>(plant_index),
            *destination, 1.5, [](Plant*) {
                // The owning view refreshes after the batch operation.
            });
        window.log(QString("Собрано растение «%1» из вкладки «Растения».").arg(type));
        window.log_business_action(QString("Сбор растения «%1» из карточки культуры").arg(type), "Агроном");
        MainWindowRuntimeSupport::register_agronomist_action(window, window.state(), bed->get_agronomist_name());
        window.refresh_all_views();
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_exception& error) {
        window.handle_exception(error, "Сбор растения");
    } catch (const std::filesystem::filesystem_error& error) {
        window.handle_exception(error, "Сбор растения: ошибка пути");
    }
}

void PlantController::remove_selected_plant(MainWindowCore& window) {
    const SelectedCatalogPlant selected = selected_catalog_plant(window.state());
    Bed* bed = selected.bed;
    const Plant* plant = selected.plant;
    const int plant_index = selected.plant_index;
    if (!bed || !plant) return;
    if (plant == nullptr || !plant->get_is_dead()) return;
    if (!MainWindowRuntimeSupport::ensure_bed_agronomist_available(window, window.state(), bed)) return;
    const QString type = QString::fromStdString(plant->get_type());
    bed->remove_plant(static_cast<std::size_t>(plant_index));
    window.log(QString("Сгнившее растение «%1» удалено из вкладки «Растения».").arg(type));
    window.log_business_action(QString("Удаление сгнившего растения «%1» из карточки культуры").arg(type));
    MainWindowRuntimeSupport::register_agronomist_action(window, window.state(), bed->get_agronomist_name());
    window.refresh_all_views();
    PersistenceController::save_current_data(window, false);
}

void PlantController::on_tree_item_clicked(MainWindowCore& window, QTreeWidgetItem* item, int column) {
    if (item && item->data(0, Qt::UserRole + 10).toString() == "greenhouse" && window.state().model.greenhouse_) {
        if (window.state().widgets.tab_widget_) window.state().widgets.tab_widget_->setCurrentIndex(0);
        return;
    }

    window.handle_tree_item_clicked(item, column);
}

void PlantController::on_add_bed_clicked(MainWindowCore& window) {
    if (!window.state().model.greenhouse_) return;
    const Greenhouse& greenhouse = *window.state().model.greenhouse_;
    double length = 0.0;
    double width = 0.0;
    double x = 0.0;
    double y = 0.0;
    if (!create_bed_dialog(&window, greenhouse, length, width, x, y)) return;
    QString agronomist_name;
    if (!StaffController::assign_agronomist_dialog(window, &agronomist_name)) return;
    try {
        Bed_management_service bed_service;
        bed_service.create_bed(*window.state().model.greenhouse_, length, width,
            agronomist_name.toUtf8().toStdString(), x, y);
        window.log(QString("Добавлена грядка %1 × %2 м в точке (%3; %4).")
            .arg(length).arg(width).arg(x).arg(y));
        window.log_business_action(QString("Добавлена нарисованная грядка %1×%2 м; координаты (%3; %4); агроном: %5")
            .arg(length).arg(width).arg(x).arg(y).arg(agronomist_name));
        if (window.state().model.act_log_) window.state().model.act_log_->log_action("Оператор", window.state().model.current_operator_name_.toUtf8().toStdString(), "Нарисовал грядку на интерактивном плане теплицы");
        window.refresh_all_views();
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_full_exception& e) {
        window.handle_exception(e, "Добавление грядки (недостаточно площади)");
    } catch (const Greenhouse_exception& e) {
        window.handle_exception(e, "Добавление грядки (место занято или выход за границы)");
    }
}

void PlantController::on_remove_bed_clicked(MainWindowCore& window) {
    if (!window.state().model.greenhouse_ || window.state().model.greenhouse_->get_bed_count() == 0) {
        QMessageBox::information(&window, "Удаление грядки", "В теплице пока нет грядок.");
        return;
    }
    const int selected_bed_index = select_bed_for_removal(&window, *window.state().model.greenhouse_);
    if (selected_bed_index < 0) return;
    if (!MainWindowRuntimeSupport::confirm_greenhouse_owner(window, window.state(),
            QString("удаление грядки №%1").arg(selected_bed_index + 1))) return;
    try {
        Bed_management_service bed_service;
        const auto index_to_remove = static_cast<std::size_t>(selected_bed_index);
        const auto* bed_to_remove = window.state().model.greenhouse_->get_bed(index_to_remove);
        if (!bed_to_remove) return;

        // Растительная масса перерабатывается в компост: 0,10 кг на каждое растение.
        // Сначала проверяем вместимость и добавляем ресурс, и только затем удаляем грядку,
        // чтобы при переполненном складе растения не потерялись.
        std::size_t plant_count = 0;
        double compost_amount = 0.0;
        if (!recycle_bed_plants_to_compost(&window, *bed_to_remove, window.state().model.storage_,
                                           plant_count, compost_amount)) return;

        auto removed_bed = bed_service.remove_bed(*window.state().model.greenhouse_, index_to_remove);
        window.state().model.current_selected_bed_ = nullptr;
        window.log(QString("Грядка удалена. %1 растений переработано в %2 кг органического удобрения.")
            .arg(plant_count).arg(compost_amount, 0, 'f', 2));
        window.log_business_action(QString("Удалена грядка; %1 растений переработано в %2 кг компоста")
            .arg(plant_count).arg(compost_amount, 0, 'f', 2));
        window.refresh_all_views();
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_exception& e) {
        window.handle_exception(e, "Удаление грядки");
    }
}

void PlantController::on_plant_clicked(MainWindowCore& window, int slot_index) {
    const Bed* selected_bed = window.state().model.current_selected_bed_;
    if (!selected_bed) return;
    Planting_service planting_service;
    constexpr double plant_cell_area = Planting_service::plant_footprint_area;
    const auto total_slots = static_cast<int>(std::floor((selected_bed->get_area() + 1e-9) / plant_cell_area));
    const auto occupied_slots = static_cast<int>(selected_bed->get_plant_count());
    const int max_count = std::max(0, total_slots - occupied_slots);
    if (max_count <= 0) {
        QMessageBox::warning(&window, "Нет свободного места", QString("Свободная площадь: %1 м². Для одного растения требуется %2 м².")
            .arg(selected_bed->get_free_plant_area(), 0, 'f', 2).arg(plant_cell_area, 0, 'f', 2));
        return;
    }
    const auto& types = window.state().model.file_manager_.get_plant_types();
    QStringList items;
    QMap<QString, const Plant_type_data*> available_types;
    for (const auto& type : types) {
        const QString visual_id = QString::fromStdString(type.get_visual_id());
        if (window.state().widgets.beds_widget_ && window.state().widgets.beds_widget_->has_plant_visuals(visual_id)) {
            const QString display = QString::fromStdString(type.get_type_name());
            items << display;
            available_types.insert(display, &type);
        }
    }
    if (items.isEmpty()) {
        QMessageBox::warning(&window, "Нет доступных культур", "Для посадки добавьте все три изображения культуры в папку visuals/plants/<visual_id>.");
        return;
    }

    QDialog dialog(&window);
    dialog.setWindowTitle("Посадка культуры");
    dialog.setMinimumWidth(420);
    auto* form = make_parent_owned<QFormLayout>(&dialog);
    auto* crop_box = make_parent_owned<QComboBox>(&dialog);
    crop_box->addItems(items);
    auto* count_spin = make_parent_owned<QSpinBox>(&dialog);
    count_spin->setRange(1, max_count);
    count_spin->setValue(std::min(4, max_count));
    auto* agronomist_box = make_parent_owned<QComboBox>(&dialog);
    for (const auto& person : window.state().model.humans_) {
        if (person && person->get_role() == "Agronomist" && !MainWindowRuntimeSupport::is_agronomist_repairing(window.state(), person->get_full_name()))
            agronomist_box->addItem(QString::fromStdString(person->get_full_name()));
    }
    if (!selected_bed->get_agronomist_name().empty())
        agronomist_box->setCurrentText(QString::fromStdString(selected_bed->get_agronomist_name()));
    auto* capacity_label = make_parent_owned<QLabel>(&dialog);
    capacity_label->setText(QString("Максимум: %1 растений | Размер одного растения: %2 м² | Свободно: %3 м²")
        .arg(max_count).arg(plant_cell_area, 0, 'f', 2).arg(selected_bed->get_free_plant_area(), 0, 'f', 2));
    form->addRow("Культура:", crop_box);
    form->addRow("Количество:", count_spin);
    form->addRow("Ответственный агроном:", agronomist_box);
    form->addRow("Вместимость:", capacity_label);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (agronomist_box->count() == 0) {
        QMessageBox::warning(&window, "Нет агрономов", "Сначала наймите агронома.");
        return;
    }
    if (dialog.exec() != QDialog::Accepted) return;
    const auto* selected_data = available_types.value(crop_box->currentText(), nullptr);
    if (!selected_data) return;
    const int count = count_spin->value();
    if (!selected_bed->can_fit_plants(static_cast<std::size_t>(count), plant_cell_area)) {
        QMessageBox::warning(&window, "Недостаточно места", QString("Можно посадить не более %1 растений.").arg(max_count));
        return;
    }
    try {
        const auto planted = planting_service.plant(*window.state().model.current_selected_bed_, *selected_data,
            static_cast<std::size_t>(count), agronomist_box->currentText().toUtf8().toStdString(),
            slot_index < 0 ? 0u : static_cast<std::size_t>(slot_index));
        window.log(QString("Посажено %1 растений культуры «%2». Агроном: %3.").arg(count).arg(crop_box->currentText()).arg(agronomist_box->currentText()));
        window.log_business_action(QString("Посадка: %1 растений культуры «%2», агроном: %3").arg(count).arg(crop_box->currentText()).arg(agronomist_box->currentText()), "Агроном");
        MainWindowRuntimeSupport::register_agronomist_action(window, window.state(), agronomist_box->currentText().toUtf8().toStdString());
        window.refresh_all_views();
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_exception& e) { window.handle_exception(e, "Посадка растений"); }
}

void PlantController::on_change_bed_agronomist_clicked(MainWindowCore& window) {
    if (!window.state().model.current_selected_bed_) return;
    QStringList names;
    for (const auto& person : window.state().model.humans_) {
        if (person && person->get_role() == "Agronomist" &&
            !MainWindowRuntimeSupport::is_agronomist_repairing(window.state(), person->get_full_name()))
            names << QString::fromStdString(person->get_full_name());
    }
    names.removeDuplicates();
    if (names.isEmpty()) {
        QMessageBox::warning(&window, "Нет доступных агрономов", "Наймите агронома или дождитесь, пока текущие сотрудники завершат задачу либо отдых.");
        return;
    }
    bool ok = false;
    const QString current = QString::fromStdString(window.state().model.current_selected_bed_->get_agronomist_name());
    const QString selected = QInputDialog::getItem(&window, "Ответственный агроном",
        "Выберите агронома для грядки:", names, std::max(0, static_cast<int>(names.indexOf(current))), false, &ok);
    if (!ok || selected.isEmpty()) return;
    window.state().model.current_selected_bed_->set_agronomist_name(selected.toUtf8().toStdString());
    window.log("Для грядки назначен агроном: " + selected);
    window.log_business_action("Назначен агроном грядки: " + selected, "Администратор");
    window.refresh_all_views();
    PersistenceController::save_current_data(window, false);
}

void PlantController::on_water_clicked(MainWindowCore& window) {
    if (!window.state().model.current_selected_bed_) return;
    if (window.state().model.current_selected_bed_->get_moisture() >= 100.0) {
        QMessageBox::information(&window, "Полив заблокирован", "Эта функция заблокирована, т.к. несет вред растениям.");
        return;
    }
    if (!MainWindowRuntimeSupport::ensure_bed_agronomist_available(window, window.state(), window.state().model.current_selected_bed_)) return;
    if (window.state().model.current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(&window, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }
    const auto equipment_selection = select_single_use_equipment(
        &window, window.state().model.greenhouse_, "Watering_equipment", "Выбор системы полива");
    if (equipment_selection.cancelled) return;
    Single_use_equipment* selected_equipment = equipment_selection.equipment;
    if (!selected_equipment) {
        QMessageBox::warning(&window, "Нет системы полива", "Для полива необходимо выбрать систему полива со склада оборудования.");
        return;
    }
    try {
        if (selected_equipment->get_is_broken() || selected_equipment->get_repair_in_progress())
            throw Invalid_argument_exception("watering_equipment", "Выбранная система полива неисправна или находится на ремонте.");
        const double equipment_required = selected_equipment->get_resource_consumption();
        if (selected_equipment->get_resource_left() + 1e-9 < equipment_required) {
            const double refill = equipment_required - selected_equipment->get_resource_left();
            if (window.state().model.storage_.get_amount("Вода") + 1e-9 < refill)
                throw Invalid_argument_exception("watering_resource", "В системе полива мало воды. Закажите воду и пополните склад.");
            selected_equipment->add_resource(refill);
            window.state().model.storage_.remove("Вода", refill);
        }
        selected_equipment->turn_on();
        Bed_care_service{}.water_bed(*window.state().model.current_selected_bed_, equipment_required);
        selected_equipment->use(selected_equipment->get_resource_consumption());
        window.log("Грядка полита.");
        window.log_business_action("Полив грядки; агроном: " + QString::fromStdString(window.state().model.current_selected_bed_->get_agronomist_name()), "Агроном");
        MainWindowRuntimeSupport::register_agronomist_action(window, window.state(), window.state().model.current_selected_bed_->get_agronomist_name());
        window.refresh_all_views();
    } catch (const Greenhouse_exception& e) {
        if (selected_equipment) selected_equipment->turn_off();
        window.handle_exception(e, "Полив (влажность > 100% или проблема оборудования)");
    }
}

void PlantController::on_fertilize_clicked(MainWindowCore& window) {
    if (!window.state().model.current_selected_bed_) return;
    if (!MainWindowRuntimeSupport::ensure_bed_agronomist_available(window, window.state(), window.state().model.current_selected_bed_)) return;
    if (window.state().model.current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(&window, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }
    const auto equipment_selection = select_single_use_equipment(
        &window, window.state().model.greenhouse_, "Fertilizer_equipment", "Выбор дозатора удобрений");
    if (equipment_selection.cancelled) return;
    Single_use_equipment* selected_equipment = equipment_selection.equipment;
    bool dose_ok = false;
    const double fertilizer_per_plant_kg = QInputDialog::getDouble(&window,
        "Разовая доза удобрения", "Количество удобрения на одно растение (кг):",
        0.10, 0.01, 100.0, 2, &dose_ok);
    if (!dose_ok) return;
    if (!selected_equipment) {
        QMessageBox::warning(&window, "Нет дозатора", "Для внесения удобрения необходимо выбрать дозатор со склада оборудования.");
        return;
    }
    std::size_t fertilizable_plants = 0;
    for (std::size_t i = 0; i < window.state().model.current_selected_bed_->get_plant_count(); ++i) {
        const Plant* plant = window.state().model.current_selected_bed_->get_plant(i);
        if (plant && !plant->get_is_dead() && !plant->get_is_mature()) ++fertilizable_plants;
    }
    if (fertilizable_plants == 0) {
        QMessageBox::information(&window, "Удобрение не требуется", "На грядке нет живых растений, которым нужна подкормка.");
        return;
    }
    const double warehouse_fertilizer_required = fertilizer_per_plant_kg * static_cast<double>(fertilizable_plants);
    try {
        if (selected_equipment->get_resource_left() +
            window.state().model.storage_.get_amount("Удобрение") + 1e-9 < warehouse_fertilizer_required) {
            throw Invalid_argument_exception("fertilizer_stock",
                QString("Недостаточно удобрения для всей грядки. Нужно %1 кг, всего доступно %2 кг.")
                    .arg(warehouse_fertilizer_required,0,'f',2)
                    .arg(selected_equipment->get_resource_left() + window.state().model.storage_.get_amount("Удобрение"),0,'f',2).toStdString());
        }
        if (selected_equipment && (selected_equipment->get_is_broken() || selected_equipment->get_repair_in_progress()))
            throw Invalid_argument_exception("fertilizer_equipment", "Выбранный дозатор неисправен или находится на ремонте.");
        const double equipment_required = fertilizer_per_plant_kg * static_cast<double>(fertilizable_plants);
        if (selected_equipment->get_resource_left() + 1e-9 < equipment_required) {
            const double refill = equipment_required - selected_equipment->get_resource_left();
            selected_equipment->add_resource(refill);
            window.state().model.storage_.remove("Удобрение", refill);
        }
        selected_equipment->turn_on();
        selected_equipment->use(equipment_required);
        for (std::size_t plant_index = 0; plant_index < window.state().model.current_selected_bed_->get_plant_count(); ++plant_index) {
            Plant* plant = window.state().model.current_selected_bed_->get_plant(plant_index);
            if (plant && !plant->get_is_dead() && !plant->get_is_mature())
                plant->accelerate_growth(fertilizer_per_plant_kg); // 1 кг удобрения = 1 час ускорения.
        }
        window.log(QString("Грядка удобрена: %1 растений, по %2 кг. Ускорение роста: %2 ч на растение. Со склада списано %3 кг.")
            .arg(fertilizable_plants).arg(fertilizer_per_plant_kg,0,'f',2).arg(warehouse_fertilizer_required,0,'f',2));
        window.log_business_action(QString("Удобрение грядки; растений: %1; расход со склада: %2 кг; агроном: ").arg(fertilizable_plants).arg(warehouse_fertilizer_required) + QString::fromStdString(window.state().model.current_selected_bed_->get_agronomist_name()), "Агроном");
        MainWindowRuntimeSupport::register_agronomist_action(window, window.state(), window.state().model.current_selected_bed_->get_agronomist_name());
        window.refresh_all_views();
    } catch (const Greenhouse_exception& e) {
        if (selected_equipment) selected_equipment->turn_off();
        window.handle_exception(e, "Удобрение (pH вышел за пределы или проблема оборудования)");
    }
}

void PlantController::on_configure_bed_temperature_clicked(MainWindowCore& window) {
    Bed* bed = window.state().model.current_selected_bed_;
    Greenhouse* greenhouse = window.state().model.greenhouse_;
    if (!bed || !greenhouse) return;
    if (bed->get_agronomist_name().empty()) {
        QMessageBox::warning(&window, "Не назначен агроном", "Сначала назначьте агронома этой грядке.");
        return;
    }
    if (!MainWindowRuntimeSupport::ensure_bed_agronomist_available(window, window.state(), bed)) return;
    Air_conditioner* conditioner = nullptr;
    for (std::size_t i = 0; i < greenhouse->get_equipment_count(); ++i) {
        auto* candidate = dynamic_cast<Air_conditioner*>(greenhouse->get_equipment(i));
        if (candidate && !candidate->get_is_broken() && !candidate->get_repair_in_progress()) {
            conditioner = candidate;
            break;
        }
    }
    if (!conditioner) {
        QMessageBox::warning(&window, "Нет кондиционера",
            "Для изменения температуры установите исправный кондиционер в разделе оборудования.");
        return;
    }
    bool ok = false;
    const double target = QInputDialog::getDouble(&window, "Температура грядки",
        "Задайте оптимальную температуру для выбранной грядки:",
        bed->get_target_temperature(), 5.0, 40.0, 1, &ok);
    if (!ok) return;
    try {
        bed->set_target_temperature(target);
        conditioner->set_target_temperature(target);
        conditioner->turn_on();
        MainWindowRuntimeSupport::register_agronomist_action(window, window.state(), bed->get_agronomist_name());
        window.log(QString("Для грядки задана температура %1 °C. Кондиционер включён.")
            .arg(target, 0, 'f', 1));
        window.log_business_action(QString("Настроена температура грядки: %1 °C").arg(target, 0, 'f', 1), "Агроном");
        window.refresh_all_views();
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_exception& error) {
        window.handle_exception(error, "Настройка температуры грядки");
    }
}

void PlantController::on_configure_bed_co2_clicked(MainWindowCore& window) {
    Bed* bed = window.state().model.current_selected_bed_;
    Greenhouse* greenhouse = window.state().model.greenhouse_;
    if (!bed || !greenhouse) return;
    if (bed->get_agronomist_name().empty()) {
        QMessageBox::warning(&window, "Не назначен агроном", "Сначала назначьте агронома этой грядке.");
        return;
    }
    if (!MainWindowRuntimeSupport::ensure_bed_agronomist_available(window, window.state(), bed)) return;
    CO2_regulator* regulator = nullptr;
    CO2_generator* generator = nullptr;
    for (std::size_t i = 0; i < greenhouse->get_equipment_count(); ++i) {
        Equipment* equipment = greenhouse->get_equipment(i);
        if (auto* candidate = dynamic_cast<CO2_regulator*>(equipment);
            candidate && !candidate->get_is_broken() && !candidate->get_repair_in_progress()) regulator = candidate;
        if (auto* candidate = dynamic_cast<CO2_generator*>(equipment);
            candidate && !candidate->get_is_broken() && !candidate->get_repair_in_progress()) generator = candidate;
    }
    if (!regulator || !generator) {
        QMessageBox::warning(&window, "Оборудование CO₂ не установлено",
            "Для регулирования CO₂ необходимы исправные генератор и регулятор CO₂. Установите оба устройства.");
        return;
    }
    bool ok = false;
    const double target = QInputDialog::getDouble(&window, "Уровень CO₂ грядки",
        "Задайте целевую концентрацию CO₂:",
        bed->get_target_co2(), 300.0, 2000.0, 0, &ok);
    if (!ok) return;
    try {
        bed->set_target_co2(target);
        regulator->set_target_co2(target);
        generator->turn_on();
        regulator->turn_on();
        MainWindowRuntimeSupport::register_agronomist_action(window, window.state(), bed->get_agronomist_name());
        window.log(QString("Для грядки задан уровень CO₂ %1 ppm. Регулятор включён.")
            .arg(target, 0, 'f', 0));
        window.log_business_action(QString("Настроен уровень CO₂ грядки: %1 ppm").arg(target, 0, 'f', 0), "Агроном");
        window.refresh_all_views();
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_exception& error) {
        window.handle_exception(error, "Настройка CO₂ грядки");
    }
}

void PlantController::on_toggle_bed_light_clicked(MainWindowCore& window) {
    Bed* bed = window.state().model.current_selected_bed_;
    Greenhouse* greenhouse = window.state().model.greenhouse_;
    if (!bed || !greenhouse) return;

    Lighting* lamp = nullptr;
    for (std::size_t index = 0; index < greenhouse->get_equipment_count(); ++index) {
        auto* candidate = dynamic_cast<Lighting*>(greenhouse->get_equipment(index));
        if (candidate) { lamp = candidate; break; }
    }
    if (!lamp) {
        QMessageBox::warning(&window, "Нет лампы",
            "Для изменения освещённости установите осветительную лампу в разделе оборудования.");
        return;
    }
    if (lamp->get_is_broken() || lamp->get_repair_in_progress()) {
        QMessageBox::warning(&window, "Лампа недоступна",
            "Лампа неисправна или находится на ремонте.");
        return;
    }

    try {
        const bool turn_on = !lamp->get_is_on();
        if (turn_on) {
            lamp->turn_on();
            // Локальная освещённость грядки усредняется с освещённостью теплицы от лампы.
            bed->set_light_intensity((bed->get_light_intensity() + lamp->get_brightness()) / 2.0);
        } else {
            lamp->turn_off();
        }
        bed->set_lighting_on(turn_on);
        window.state().model.is_bed_light_on_ = turn_on;
        window.log_business_action(QString("Освещение теплицы: %1").arg(turn_on ? "ВКЛ" : "ВЫКЛ"), "Агроном");
        window.log(QString("Освещение теплицы %1. Текущая освещённость грядки: %2%.")
            .arg(turn_on ? "включено" : "выключено")
            .arg(bed->get_light_intensity(), 0, 'f', 1));
        window.refresh_all_views();
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_exception& error) {
        window.handle_exception(error, "Управление освещением");
    }
}

void PlantController::on_collect_to_storage_clicked(MainWindowCore& window) {
    if (!window.state().model.current_selected_bed_) return;
    if (!MainWindowRuntimeSupport::ensure_bed_agronomist_available(window, window.state(), window.state().model.current_selected_bed_)) return;
    if (window.state().model.current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(&window, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }

    try {
        const QString selected_warehouse = QString::fromStdString(
            window.state().model.current_selected_bed_->get_product_warehouse_name());
        Storage* destination = &window.state().model.storage_;
        if (selected_warehouse != "Основной склад") {
            const auto found = std::find_if(window.state().model.additional_warehouses_.begin(),
                window.state().model.additional_warehouses_.end(),
                [&selected_warehouse](const MainWindowWarehouse& item) { return item.name == selected_warehouse; });
            if (found != window.state().model.additional_warehouses_.end()) destination = &found->storage;
        }
        const auto harvested = Bed_care_service{}.collect_mature(*window.state().model.current_selected_bed_, *destination, 1.5,
            [](Plant*) { /* No per-plant callback is needed; the owning view refreshes after the batch operation. */ });
        if (harvested == 0) {
            window.log("Нет созревших растений.");
            return;
        }
        window.log(QString("Собрано растений: %1. Урожай помещён на склад «%2»." )
            .arg(harvested).arg(selected_warehouse));
        window.log_business_action(QString("Сбор урожая: %1 растений со грядки; склад: %2")
            .arg(harvested).arg(selected_warehouse), "Агроном");
        MainWindowRuntimeSupport::register_agronomist_action(window, window.state(), window.state().model.current_selected_bed_->get_agronomist_name());
        window.refresh_all_views();
        PersistenceController::save_current_data(window, false);
    } catch (const Storage_overflow_exception& e) {
        window.handle_exception(e, "Сбор урожая (склад переполнен)");
    }
}

void PlantController::on_remove_dead_clicked(MainWindowCore& window) {
    if (!window.state().model.current_selected_bed_) return;
    if (!MainWindowRuntimeSupport::ensure_bed_agronomist_available(window, window.state(), window.state().model.current_selected_bed_)) return;
    try {
        const auto removed = static_cast<int>(Bed_care_service{}.remove_dead(*window.state().model.current_selected_bed_,
            [&window](Plant*) { yield_from_dead_plant(window.state()); }));
        if (removed > 0) {
            window.log(QString("Собрано погибших растений: %1. Получено удобрения: %2 ед.").arg(removed).arg(removed * 0.25, 0, 'f', 2));
            window.log_business_action(QString("Удаление погибших растений: %1; получено удобрения: %2 ед.").arg(removed).arg(removed * 0.25, 0, 'f', 2), "Агроном");
            MainWindowRuntimeSupport::register_agronomist_action(window, window.state(), window.state().model.current_selected_bed_->get_agronomist_name());
            window.refresh_all_views();
        }
    } catch (const Greenhouse_exception& e) {
        window.handle_exception(e, "Удаление мертвых растений");
    }
}

void PlantController::on_apply_soil_conditioner_clicked(MainWindowCore& window) {
    Bed* bed = window.state().model.current_selected_bed_;
    if (!bed) return;
    if (!MainWindowRuntimeSupport::ensure_bed_agronomist_available(window, window.state(), bed)) return;
    if (bed->get_agronomist_name().empty()) {
        QMessageBox::warning(&window, "Не назначен агроном", "Сначала назначьте агронома этой грядке.");
        return;
    }
    std::vector<Soil_conditioner_equipment*> devices;
    QStringList names;
    for (std::size_t i = 0; window.state().model.greenhouse_ && i < window.state().model.greenhouse_->get_equipment_count(); ++i) {
        Equipment* equipment = window.state().model.greenhouse_->get_equipment(i);
        if (auto* device = dynamic_cast<Soil_conditioner_equipment*>(equipment)) {
            devices.push_back(device);
            names << QString::fromStdString(device->get_name());
        }
    }
    if (devices.empty()) {
        QMessageBox::information(&window, "Дозатор не установлен", "Добавьте одноразовый регулятор кислотности на вкладке «Оборудование».");
        return;
    }
    std::size_t chosen_index = 0;
    if (devices.size() > 1) {
        bool accepted = false;
        const QString chosen = QInputDialog::getItem(&window, "Выбор дозатора раствора pH",
            "Какой дозатор использовать?", names, 0, false, &accepted);
        if (!accepted) return;
        const int index = names.indexOf(chosen);
        if (index < 0) return;
        chosen_index = static_cast<std::size_t>(index);
    }
    auto* device = devices[chosen_index];
    const double dose = device->get_resource_consumption();
    try {
        if (device->get_resource_left() + 1e-9 < dose) {
            const double refill = dose - device->get_resource_left();
            if (window.state().model.storage_.get_amount("Раствор pH") + 1e-9 < refill)
                throw Invalid_argument_exception("soil_solution", "Недостаточно раствора pH в дозаторе и на складе. Закажите раствор.");
            device->add_resource(refill);
            window.state().model.storage_.remove("Раствор pH", refill);
        }
        device->turn_on();
        device->apply_to_bed(*bed, dose);
        window.log(QString("Кислотность грядки обработана разовой дозой %1 кг. Новый pH: %2.")
            .arg(dose, 0, 'f', 2).arg(bed->get_soil_ph(), 0, 'f', 2));
        window.log_business_action("Разовая обработка кислотности грядки; агроном: " + QString::fromStdString(bed->get_agronomist_name()), "Агроном");
        MainWindowRuntimeSupport::register_agronomist_action(window, window.state(), bed->get_agronomist_name());
        window.refresh_all_views();
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_exception& error) {
        device->turn_off();
        window.handle_exception(error, "Разовая обработка кислотности");
    }
}

void PlantController::on_plant_context_action(MainWindowCore& window, int plant_index, const QString& action) {
    window.handle_plant_context_action(plant_index, action);
}
