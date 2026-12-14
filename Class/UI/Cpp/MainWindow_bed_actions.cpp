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
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Fertilizer_Equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Soil_conditioner_equipment.h"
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
#include <QHeaderView>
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
#include <random>
#include <stdexcept>
#include <QStringList>
#include <QTextStream>
#include <QPainter>
#include <QMouseEvent>
#include <QSizeF>
#include <QList>
#include <QGroupBox>
#include <QFrame>
#include <QLinearGradient>


namespace {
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
    void clear_selection() { selected_x_ = selected_y_ = -1.0; update(); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QRectF area = map_area();
        painter.fillRect(rect(), QColor("#f2f6f1"));
        QLinearGradient floor_gradient(area.topLeft(), area.bottomRight());
        floor_gradient.setColorAt(0.0, QColor("#f0f7ed"));
        floor_gradient.setColorAt(1.0, QColor("#dcebdc"));
        painter.setPen(QPen(QColor("#78917d"), 2));
        painter.setBrush(floor_gradient);
        painter.drawRoundedRect(area, 10, 10);
        const double scale = scale_factor();
        painter.setPen(QPen(QColor("#d0dbd0"), 1, Qt::DotLine));
        for (std::size_t step = 1; static_cast<double>(step) * 0.5 < greenhouse_.get_length(); ++step) {
            const double x = static_cast<double>(step) * 0.5;
            painter.drawLine(QPointF(area.left() + x * scale, area.top()),
                             QPointF(area.left() + x * scale, area.bottom()));
        }
        for (std::size_t step = 1; static_cast<double>(step) * 0.5 < greenhouse_.get_width(); ++step) {
            const double y = static_cast<double>(step) * 0.5;
            painter.drawLine(QPointF(area.left(), area.top() + y * scale),
                             QPointF(area.right(), area.top() + y * scale));
        }
        for (std::size_t i=0; i<greenhouse_.get_bed_count(); ++i) {
            const Bed* bed = greenhouse_.get_bed(i);
            QRectF r(area.left()+bed->get_position_x()*scale, area.top()+bed->get_position_y()*scale,
                     bed->get_length()*scale, bed->get_width()*scale);
            QLinearGradient soil_gradient(r.topLeft(), r.bottomLeft());
            soil_gradient.setColorAt(0.0, QColor("#b8895c"));
            soil_gradient.setColorAt(1.0, QColor("#805b3d"));
            painter.setBrush(soil_gradient);
            painter.setPen(QPen(i == static_cast<std::size_t>(highlighted_bed_) ? QColor("#ffe66d") : QColor("#684a32"), i == static_cast<std::size_t>(highlighted_bed_) ? 4 : 2));
            painter.drawRoundedRect(r, 7, 7);
            painter.save();
            painter.setClipRect(r.adjusted(5, 5, -5, -5));
            painter.setPen(QPen(QColor(255, 235, 205, 55), 1));
            const int stripe_count = std::max(0, static_cast<int>((r.height() - 8.0) / 13.0) + 1);
            for (int stripe_index = 0; stripe_index < stripe_count; ++stripe_index) {
                const double stripe = r.top() + 8.0 + static_cast<double>(stripe_index) * 13.0;
                painter.drawLine(QPointF(r.left() + 4, stripe), QPointF(r.right() - 4, stripe));
            }
            painter.restore();
            painter.setPen(Qt::white);
            painter.drawText(r, Qt::AlignCenter, QString::number(static_cast<qulonglong>(i+1)));
        }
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
            if (!area.contains(event->pos())) return;
            const double scale = scale_factor();
            for (std::size_t i = 0; i < greenhouse_.get_bed_count(); ++i) {
                const Bed* bed = greenhouse_.get_bed(i);
                const QRectF bed_rect(area.left()+bed->get_position_x()*scale, area.top()+bed->get_position_y()*scale,
                    bed->get_length()*scale, bed->get_width()*scale);
                if (bed_rect.contains(event->pos())) {
                    highlighted_bed_ = static_cast<int>(i);
                    update();
                    if (bed_selection_callback_) bed_selection_callback_(highlighted_bed_);
                    event->accept();
                    return;
                }
            }
            return;
        }
        if (!area.contains(event->pos())) return;
        dragging_ = true;
        const double scale = scale_factor();
        anchor_x_ = std::round(((event->pos().x()-area.left())/scale)*2.0)/2.0;
        anchor_y_ = std::round(((event->pos().y()-area.top())/scale)*2.0)/2.0;
        update_drag_selection(event->pos());
        grabMouse();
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
        const double w = greenhouse_.get_length()*scale, h = greenhouse_.get_width()*scale;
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
    double bed_length_ = 2.0, bed_width_ = 1.0;
    double selected_x_ = -1.0, selected_y_ = -1.0;
    std::function<void(double,double,double,double)> selected_callback_;
    std::function<void(int)> bed_selection_callback_;
    int highlighted_bed_ = -1;
    double anchor_x_ = 0.0, anchor_y_ = 0.0;
    bool dragging_ = false;
    bool interactive_ = true;
};
}


void MainWindow::on_tree_item_clicked(QTreeWidgetItem* item, int column) {
    if (item && item->data(0, Qt::UserRole + 10).toString() == "greenhouse" && state_.model.greenhouse_) {
        if (state_.widgets.tab_widget_) state_.widgets.tab_widget_->setCurrentIndex(0);
        return;
    }

    handle_tree_item_clicked(item, column);
}

void MainWindow::on_add_bed_clicked() {
    if (!state_.model.greenhouse_) return;
    const Greenhouse& greenhouse = *state_.model.greenhouse_;
    QDialog dialog(this);
    dialog.setWindowTitle("Нарисуйте новую грядку на плане теплицы");
    dialog.setMinimumSize(760, 600);
    auto* layout = make_parent_owned<QVBoxLayout>(&dialog);
    auto* map = make_parent_owned<GreenhousePlacementMap>(greenhouse, &dialog);
    layout->addWidget(map, 1);
    auto* position_label = make_parent_owned<QLabel>("— × —", &dialog);
    position_label->setAlignment(Qt::AlignCenter);
    position_label->setStyleSheet("font-size: 16pt; font-weight: 700; color: #24543a; padding: 3px;");
    layout->addWidget(position_label);
    map->set_position_callback([position_label](double, double, double length, double width) {
        position_label->setText(QString("%1 × %2")
            .arg(length,0,'f',1).arg(width,0,'f',1));
    });
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Создать грядку");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, map]() {
        if (!map->has_selection()) {
            QMessageBox::warning(&dialog, "Грядка не нарисована", "Нарисуйте грядку мышью на плане теплицы.");
            return;
        }
        if (!map->selection_valid()) {
            QMessageBox::warning(&dialog, "Недопустимый размер или положение",
                "Размер грядки не может превышать 8 × 8 м (64 м²). Также проверьте пересечения и границы теплицы.");
            return;
        }
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || !map->selection_valid()) return;
    QString agronomist_name;
    if (!assign_agronomist_dialog(&agronomist_name)) return;
    try {
        Bed_management_service bed_service;
        bed_service.create_bed(*state_.model.greenhouse_, map->selected_bed_length(), map->selected_bed_width(),
            agronomist_name.toUtf8().toStdString(), map->selected_x(), map->selected_y());
        log(QString("Добавлена грядка %1 × %2 м в точке (%3; %4).")
            .arg(map->selected_bed_length()).arg(map->selected_bed_width())
            .arg(map->selected_x()).arg(map->selected_y()));
        log_business_action(QString("Добавлена нарисованная грядка %1×%2 м; координаты (%3; %4); агроном: %5")
            .arg(map->selected_bed_length()).arg(map->selected_bed_width())
            .arg(map->selected_x()).arg(map->selected_y()).arg(agronomist_name));
        if (state_.model.act_log_) state_.model.act_log_->log_action("Оператор", state_.model.current_operator_name_.toUtf8().toStdString(), "Нарисовал грядку на интерактивном плане теплицы");
        refresh_all_views();
        save_current_data(false);
    } catch (const Greenhouse_full_exception& e) {
        handle_exception(e, "Добавление грядки (недостаточно площади)");
    } catch (const Greenhouse_exception& e) {
        handle_exception(e, "Добавление грядки (место занято или выход за границы)");
    }
}

void MainWindow::on_remove_bed_clicked() {
    if (!state_.model.greenhouse_ || state_.model.greenhouse_->get_bed_count() == 0) {
        QMessageBox::information(this, "Удаление грядки", "В теплице пока нет грядок.");
        return;
    }
    QDialog selection_dialog(this);
    selection_dialog.setWindowTitle("Выберите грядку на плане для удаления");
    selection_dialog.setMinimumSize(760, 560);
    auto* selection_layout = make_parent_owned<QVBoxLayout>(&selection_dialog);
    auto* map = make_parent_owned<GreenhousePlacementMap>(*state_.model.greenhouse_, &selection_dialog, false);
    auto* selected_label = make_parent_owned<QLabel>("Щёлкните по грядке на плане теплицы", &selection_dialog);
    selected_label->setAlignment(Qt::AlignCenter);
    selected_label->setStyleSheet("font-size:12pt;font-weight:700;color:#345a3d;padding:6px;");
    int selected_bed_index = -1;
    selection_layout->addWidget(map, 1);
    selection_layout->addWidget(selected_label);
    auto* buttons = make_parent_owned<QDialogButtonBox>(&selection_dialog);
    auto* delete_button = buttons->addButton("Удалить выбранную", QDialogButtonBox::AcceptRole);
    delete_button->setEnabled(false);
    const auto* cancel_button = buttons->addButton(QDialogButtonBox::Cancel);
    selection_layout->addWidget(buttons);
    map->set_bed_selection_callback([&selected_bed_index, selected_label, map, delete_button](int index) {
        selected_bed_index = index;
        map->set_highlighted_bed(index);
        selected_label->setText(QString("Выбрана грядка №%1").arg(index + 1));
        delete_button->setEnabled(true);
    });
    connect(delete_button, &QPushButton::clicked, &selection_dialog, [&selection_dialog, &selected_bed_index]() {
        if (selected_bed_index >= 0) selection_dialog.accept();
    });
    connect(cancel_button, &QPushButton::clicked, &selection_dialog, &QDialog::reject);
    if (selection_dialog.exec() != QDialog::Accepted || selected_bed_index < 0) return;
    try {
        Bed_management_service bed_service;
        const std::size_t index_to_remove = static_cast<std::size_t>(selected_bed_index);
        const Bed* bed_to_remove = state_.model.greenhouse_->get_bed(index_to_remove);
        if (!bed_to_remove) return;

        // Растительная масса перерабатывается в компост: 0,10 кг на каждое растение.
        // Сначала проверяем вместимость и добавляем ресурс, и только затем удаляем грядку,
        // чтобы при переполненном складе растения не потерялись.
        constexpr double compost_per_plant_kg = 0.10;
        const std::size_t plant_count = bed_to_remove->get_plant_count();
        const double compost_amount = static_cast<double>(plant_count) * compost_per_plant_kg;
        if (compost_amount > state_.model.storage_.get_free_space() + 1e-9) {
            QMessageBox::warning(this, "Недостаточно места на складе",
                QString("Для переработки %1 растений потребуется %2 кг места.\nСвободно на основном складе: %3 кг.\n\nОсвободите склад и повторите удаление грядки.")
                    .arg(plant_count).arg(compost_amount, 0, 'f', 2)
                    .arg(state_.model.storage_.get_free_space(), 0, 'f', 2));
            return;
        }
        if (compost_amount > 0.0)
            state_.model.storage_.add("Органическое удобрение (компост)", compost_amount);

        auto removed_bed = bed_service.remove_bed(*state_.model.greenhouse_, index_to_remove);
        state_.model.current_selected_bed_ = nullptr;
        log(QString("Грядка удалена. %1 растений переработано в %2 кг органического удобрения.")
            .arg(plant_count).arg(compost_amount, 0, 'f', 2));
        log_business_action(QString("Удалена грядка; %1 растений переработано в %2 кг компоста")
            .arg(plant_count).arg(compost_amount, 0, 'f', 2));
        refresh_all_views();
        save_current_data(false);
    } catch (const Greenhouse_exception& e) {
        handle_exception(e, "Удаление грядки");
    }
}

void MainWindow::on_plant_clicked(int slot_index) {
    if (!state_.model.current_selected_bed_) return;
    Planting_service planting_service;
    constexpr double plant_cell_area = Planting_service::plant_footprint_area;
    const auto total_slots = static_cast<int>(std::floor((state_.model.current_selected_bed_->get_area() + 1e-9) / plant_cell_area));
    const auto occupied_slots = static_cast<int>(state_.model.current_selected_bed_->get_plant_count());
    const int max_count = std::max(0, total_slots - occupied_slots);
    Q_UNUSED(slot_index) // Любое свободное место на грядке доступно для посадки.
    if (max_count <= 0) {
        QMessageBox::warning(this, "Нет свободного места", QString("Свободная площадь: %1 м². Для одного растения требуется %2 м².")
            .arg(state_.model.current_selected_bed_->get_free_plant_area(), 0, 'f', 2).arg(plant_cell_area, 0, 'f', 2));
        return;
    }
    const auto& types = state_.model.file_manager_.get_plant_types();
    QStringList items;
    QMap<QString, const Plant_type_data*> available_types;
    for (const auto& type : types) {
        const QString visual_id = QString::fromStdString(type.get_visual_id());
        if (state_.widgets.beds_widget_ && state_.widgets.beds_widget_->has_plant_visuals(visual_id)) {
            const QString display = QString::fromStdString(type.get_type_name());
            items << display;
            available_types.insert(display, &type);
        }
    }
    if (items.isEmpty()) {
        QMessageBox::warning(this, "Нет доступных культур", "Для посадки добавьте все три изображения культуры в папку visuals/plants/<visual_id>.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Посадка культуры");
    dialog.setMinimumWidth(420);
    auto* form = make_parent_owned<QFormLayout>(&dialog);
    auto* crop_box = make_parent_owned<QComboBox>(&dialog);
    crop_box->addItems(items);
    auto* count_spin = make_parent_owned<QSpinBox>(&dialog);
    count_spin->setRange(1, max_count);
    count_spin->setValue(std::min(4, max_count));
    auto* agronomist_box = make_parent_owned<QComboBox>(&dialog);
    for (const auto& person : state_.model.humans_) {
        if (person && person->get_role() == "Agronomist" && !is_agronomist_repairing(person->get_full_name()))
            agronomist_box->addItem(QString::fromStdString(person->get_full_name()));
    }
    if (!state_.model.current_selected_bed_->get_agronomist_name().empty())
        agronomist_box->setCurrentText(QString::fromStdString(state_.model.current_selected_bed_->get_agronomist_name()));
    auto* capacity_label = make_parent_owned<QLabel>(&dialog);
    auto update_capacity = [=]() {
        capacity_label->setText(QString("Максимум: %1 растений | Размер одного растения: %2 м² | Свободно: %3 м²")
            .arg(max_count).arg(plant_cell_area, 0, 'f', 2).arg(state_.model.current_selected_bed_->get_free_plant_area(), 0, 'f', 2));
    };
    update_capacity();
    form->addRow("Культура:", crop_box);
    form->addRow("Количество:", count_spin);
    form->addRow("Ответственный агроном:", agronomist_box);
    form->addRow("Вместимость:", capacity_label);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (agronomist_box->count() == 0) {
        QMessageBox::warning(this, "Нет агрономов", "Сначала наймите агронома.");
        return;
    }
    if (dialog.exec() != QDialog::Accepted) return;
    const auto* selected_data = available_types.value(crop_box->currentText(), nullptr);
    if (!selected_data) return;
    const int count = count_spin->value();
    if (!state_.model.current_selected_bed_->can_fit_plants(static_cast<std::size_t>(count), plant_cell_area)) {
        QMessageBox::warning(this, "Недостаточно места", QString("Можно посадить не более %1 растений.").arg(max_count));
        return;
    }
    try {
        const auto planted = planting_service.plant(*state_.model.current_selected_bed_, *selected_data,
            static_cast<std::size_t>(count), agronomist_box->currentText().toUtf8().toStdString(),
            slot_index < 0 ? 0u : static_cast<std::size_t>(slot_index));
        log(QString("Посажено %1 растений культуры «%2». Агроном: %3.").arg(count).arg(crop_box->currentText()).arg(agronomist_box->currentText()));
        log_business_action(QString("Посадка: %1 растений культуры «%2», агроном: %3").arg(count).arg(crop_box->currentText()).arg(agronomist_box->currentText()), "Агроном");
        register_agronomist_action(agronomist_box->currentText().toUtf8().toStdString());
        refresh_all_views();
        save_current_data(false);
    } catch (const Greenhouse_exception& e) { handle_exception(e, "Посадка растений"); }
}

void MainWindow::on_change_bed_agronomist_clicked() {
    if (!state_.model.current_selected_bed_) return;
    QStringList names;
    for (const auto& person : state_.model.humans_) {
        if (person && person->get_role() == "Agronomist" &&
            !is_agronomist_repairing(person->get_full_name()))
            names << QString::fromStdString(person->get_full_name());
    }
    names.removeDuplicates();
    if (names.isEmpty()) {
        QMessageBox::warning(this, "Нет доступных агрономов", "Наймите агронома или дождитесь, пока текущие сотрудники завершат задачу либо отдых.");
        return;
    }
    bool ok = false;
    const QString current = QString::fromStdString(state_.model.current_selected_bed_->get_agronomist_name());
    const QString selected = QInputDialog::getItem(this, "Ответственный агроном",
        "Выберите агронома для грядки:", names, std::max(0, static_cast<int>(names.indexOf(current))), false, &ok);
    if (!ok || selected.isEmpty()) return;
    state_.model.current_selected_bed_->set_agronomist_name(selected.toUtf8().toStdString());
    log("Для грядки назначен агроном: " + selected);
    log_business_action("Назначен агроном грядки: " + selected, "Администратор");
    refresh_all_views();
    save_current_data(false);
}

void MainWindow::on_water_clicked() {
    if (!state_.model.current_selected_bed_) return;
    if (state_.model.current_selected_bed_->get_moisture() >= 100.0) {
        QMessageBox::information(this, "Полив заблокирован", "Эта функция заблокирована, т.к. несет вред растениям.");
        return;
    }
    if (!ensure_bed_agronomist_available(state_.model.current_selected_bed_)) return;
    if (state_.model.current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(this, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }
    Single_use_equipment* selected_equipment = nullptr;
    QStringList equipment_names;
    std::vector<Single_use_equipment*> watering_devices;
    for (std::size_t i = 0; state_.model.greenhouse_ && i < state_.model.greenhouse_->get_equipment_count(); ++i) {
        Equipment* equipment = state_.model.greenhouse_->get_equipment(i);
        if (equipment && equipment->get_type() == "Watering_equipment") {
            if (auto* device = dynamic_cast<Single_use_equipment*>(equipment)) {
                watering_devices.push_back(device);
                equipment_names << QString::fromStdString(device->get_name());
            }
        }
    }
    if (watering_devices.size() > 1) {
        bool chosen = false;
        const QString name = QInputDialog::getItem(this, "Выбор системы полива",
            "Какое оборудование использовать для выбранной грядки?", equipment_names, 0, false, &chosen);
        if (!chosen) return;
        const int index = equipment_names.indexOf(name);
        if (index >= 0) selected_equipment = watering_devices[static_cast<std::size_t>(index)];
    } else if (!watering_devices.empty()) selected_equipment = watering_devices.front();
    try {
        if (selected_equipment && (selected_equipment->get_is_broken() || selected_equipment->get_repair_in_progress()))
            throw Invalid_argument_exception("watering_equipment", "Выбранная система полива неисправна или находится на ремонте.");
        if (selected_equipment && selected_equipment->get_resource_left() + 1e-9 < selected_equipment->get_resource_consumption()) {
            const double refill = selected_equipment->get_resource_consumption() - selected_equipment->get_resource_left();
            if (state_.model.storage_.get_amount("Вода") + 1e-9 < refill)
                throw Invalid_argument_exception("watering_resource", "В системе полива мало воды. Закажите воду и пополните склад.");
            selected_equipment->add_resource(refill);
            state_.model.storage_.remove("Вода", refill);
        }
        if (selected_equipment) selected_equipment->turn_on();
        Bed_care_service{}.water_bed(*state_.model.current_selected_bed_, 15.0);
        if (selected_equipment) {
            selected_equipment->use(selected_equipment->get_resource_consumption());
            selected_equipment->apply_wear(static_cast<double>(std::max<std::size_t>(1, state_.model.current_selected_bed_->get_plant_count())) - 1.0);
        }
        log("Грядка полита.");
        log_business_action("Полив грядки; агроном: " + QString::fromStdString(state_.model.current_selected_bed_->get_agronomist_name()), "Агроном");
        register_agronomist_action(state_.model.current_selected_bed_->get_agronomist_name());
        refresh_all_views();
    } catch (const Greenhouse_exception& e) {
        if (selected_equipment) selected_equipment->turn_off();
        handle_exception(e, "Полив (влажность > 100% или проблема оборудования)");
    }
}

void MainWindow::on_fertilize_clicked() {
    if (!state_.model.current_selected_bed_) return;
    if (!ensure_bed_agronomist_available(state_.model.current_selected_bed_)) return;
    if (state_.model.current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(this, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }
    Single_use_equipment* selected_equipment = nullptr;
    QStringList equipment_names;
    std::vector<Single_use_equipment*> fertilizer_devices;
    for (std::size_t i = 0; state_.model.greenhouse_ && i < state_.model.greenhouse_->get_equipment_count(); ++i) {
        Equipment* equipment = state_.model.greenhouse_->get_equipment(i);
        if (equipment && equipment->get_type() == "Fertilizer_equipment") {
            if (auto* device = dynamic_cast<Single_use_equipment*>(equipment)) {
                fertilizer_devices.push_back(device);
                equipment_names << QString::fromStdString(device->get_name());
            }
        }
    }
    if (fertilizer_devices.size() > 1) {
        bool chosen = false;
        const QString name = QInputDialog::getItem(this, "Выбор дозатора удобрений",
            "Какое оборудование использовать для выбранной грядки?", equipment_names, 0, false, &chosen);
        if (!chosen) return;
        const int index = equipment_names.indexOf(name);
        if (index >= 0) selected_equipment = fertilizer_devices[static_cast<std::size_t>(index)];
    } else if (!fertilizer_devices.empty()) selected_equipment = fertilizer_devices.front();
    constexpr double fertilizer_per_plant_kg = 0.10;
    std::size_t fertilizable_plants = 0;
    for (std::size_t i = 0; i < state_.model.current_selected_bed_->get_plant_count(); ++i) {
        const Plant* plant = state_.model.current_selected_bed_->get_plant(i);
        if (plant && !plant->get_is_dead() && !plant->get_is_mature()) ++fertilizable_plants;
    }
    if (fertilizable_plants == 0) {
        QMessageBox::information(this, "Удобрение не требуется", "На грядке нет живых растений, которым нужна подкормка.");
        return;
    }
    const double warehouse_fertilizer_required = fertilizer_per_plant_kg * static_cast<double>(fertilizable_plants);
    try {
        if (state_.model.storage_.get_amount("Удобрение") + 1e-9 < warehouse_fertilizer_required) {
            throw Invalid_argument_exception("fertilizer_stock",
                QString("На складе недостаточно удобрения. Нужно %1 кг, в наличии %2 кг.")
                    .arg(warehouse_fertilizer_required,0,'f',2)
                    .arg(state_.model.storage_.get_amount("Удобрение"),0,'f',2).toStdString());
        }
        if (selected_equipment && (selected_equipment->get_is_broken() || selected_equipment->get_repair_in_progress()))
            throw Invalid_argument_exception("fertilizer_equipment", "Выбранный дозатор неисправен или находится на ремонте.");
        if (selected_equipment && selected_equipment->get_resource_left() + 1e-9 < selected_equipment->get_resource_consumption()) {
            const double refill = selected_equipment->get_resource_consumption() - selected_equipment->get_resource_left();
            if (state_.model.storage_.get_amount("Концентрат для дозатора") + 1e-9 < refill)
                throw Invalid_argument_exception("fertilizer_resource", "В дозаторе мало концентрата. Закажите концентрат и пополните склад.");
            selected_equipment->add_resource(refill);
            state_.model.storage_.remove("Концентрат для дозатора", refill);
        }
        if (selected_equipment) selected_equipment->turn_on();
        Bed_care_service{}.fertilize_bed(*state_.model.current_selected_bed_, 0.5);
        state_.model.storage_.remove("Удобрение", warehouse_fertilizer_required);
        if (selected_equipment) {
            selected_equipment->use(selected_equipment->get_resource_consumption());
            selected_equipment->apply_wear(static_cast<double>(std::max<std::size_t>(1, state_.model.current_selected_bed_->get_plant_count())) - 1.0);
        }
        log(QString("Грядка удобрена: %1 растений, по %2 кг. Со склада списано %3 кг.")
            .arg(fertilizable_plants).arg(fertilizer_per_plant_kg,0,'f',2).arg(warehouse_fertilizer_required,0,'f',2));
        log_business_action(QString("Удобрение грядки; растений: %1; расход со склада: %2 кг; агроном: ").arg(fertilizable_plants).arg(warehouse_fertilizer_required) + QString::fromStdString(state_.model.current_selected_bed_->get_agronomist_name()), "Агроном");
        register_agronomist_action(state_.model.current_selected_bed_->get_agronomist_name());
        refresh_all_views();
    } catch (const Greenhouse_exception& e) {
        if (selected_equipment) selected_equipment->turn_off();
        handle_exception(e, "Удобрение (pH вышел за пределы или проблема оборудования)");
    }
}

void MainWindow::on_toggle_bed_light_clicked() {
    if (!state_.model.current_selected_bed_) return;
    state_.model.is_bed_light_on_ = !state_.model.current_selected_bed_->get_lighting_on();
    state_.model.current_selected_bed_->set_lighting_on(state_.model.is_bed_light_on_);
    if (state_.model.is_bed_light_on_) {
        bool ok = false;
        const double intensity = QInputDialog::getDouble(this, "Освещённость грядки",
            "Интенсивность освещения (%):", state_.model.current_selected_bed_->get_light_intensity(), 0.0, 100.0, 1, &ok);
        if (!ok) { state_.model.is_bed_light_on_ = false; return; }
        state_.model.current_selected_bed_->set_light_intensity(intensity);
    }
    log_business_action(QString("Освещение грядки: %1; интенсивность: %2%").arg(state_.model.is_bed_light_on_ ? "ВКЛ" : "ВЫКЛ").arg(state_.model.is_bed_light_on_ ? state_.model.current_selected_bed_->get_light_intensity() : 0.0));
    log(QString("Свет на грядке: %1; интенсивность: %2%")
        .arg(state_.model.is_bed_light_on_ ? "ВКЛ" : "ВЫКЛ").arg(state_.model.is_bed_light_on_ ? state_.model.current_selected_bed_->get_light_intensity() : 0.0));
    refresh_all_views();
}

void MainWindow::on_collect_to_storage_clicked() {
    if (!state_.model.current_selected_bed_) return;
    if (!ensure_bed_agronomist_available(state_.model.current_selected_bed_)) return;
    if (state_.model.current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(this, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }

    try {
        const auto harvested = Bed_care_service{}.collect_mature(*state_.model.current_selected_bed_, state_.model.storage_, 1.5,
            [](Plant*) { /* No per-plant callback is needed; the owning view refreshes after the batch operation. */ });
        if (harvested == 0) {
            log("Нет созревших растений.");
            return;
        }
        log(QString("Собрано растений: %1.").arg(harvested));
        log_business_action(QString("Сбор урожая: %1 растений со грядки").arg(harvested), "Агроном");
        register_agronomist_action(state_.model.current_selected_bed_->get_agronomist_name());
        refresh_all_views();
    } catch (const Storage_overflow_exception& e) {
        handle_exception(e, "Сбор урожая (склад переполнен)");
    }
}

void MainWindow::on_remove_dead_clicked() {
    if (!state_.model.current_selected_bed_) return;
    if (!ensure_bed_agronomist_available(state_.model.current_selected_bed_)) return;
    try {
        const auto removed = static_cast<int>(Bed_care_service{}.remove_dead(*state_.model.current_selected_bed_,
            [this](Plant*) {
                constexpr double fertilizer_yield = 0.25;
                if (state_.model.storage_.get_free_space() >= fertilizer_yield) state_.model.storage_.add("Удобрение", fertilizer_yield);
                for (std::size_t i = 0; i < state_.model.greenhouse_->get_equipment_count(); ++i) {
                    Equipment* equipment = state_.model.greenhouse_->get_equipment(i);
                    if (equipment && equipment->get_type() == "Fertilizer_equipment") {
                        if (auto* fertilizer = dynamic_cast<Single_use_equipment*>(equipment))
                            fertilizer->add_resource(fertilizer_yield);
                        break;
                    }
                }
            }));
        if (removed > 0) {
            log(QString("Собрано погибших растений: %1. Получено удобрения: %2 ед.").arg(removed).arg(removed * 0.25, 0, 'f', 2));
            log_business_action(QString("Удаление погибших растений: %1; получено удобрения: %2 ед.").arg(removed).arg(removed * 0.25, 0, 'f', 2), "Агроном");
            register_agronomist_action(state_.model.current_selected_bed_->get_agronomist_name());
            refresh_all_views();
        }
    } catch (const Greenhouse_exception& e) {
        handle_exception(e, "Удаление мертвых растений");
    }
}



void MainWindow::on_apply_soil_conditioner_clicked() {
    Bed* bed = state_.model.current_selected_bed_;
    if (!bed) return;
    if (!ensure_bed_agronomist_available(bed)) return;
    if (bed->get_agronomist_name().empty()) {
        QMessageBox::warning(this, "Не назначен агроном", "Сначала назначьте агронома этой грядке.");
        return;
    }
    std::vector<Soil_conditioner_equipment*> devices;
    QStringList names;
    for (std::size_t i = 0; state_.model.greenhouse_ && i < state_.model.greenhouse_->get_equipment_count(); ++i) {
        Equipment* equipment = state_.model.greenhouse_->get_equipment(i);
        if (auto* device = dynamic_cast<Soil_conditioner_equipment*>(equipment)) {
            devices.push_back(device);
            names << QString::fromStdString(device->get_name());
        }
    }
    if (devices.empty()) {
        QMessageBox::information(this, "Дозатор не установлен", "Добавьте одноразовый регулятор кислотности на вкладке «Оборудование».");
        return;
    }
    std::size_t chosen_index = 0;
    if (devices.size() > 1) {
        bool accepted = false;
        const QString chosen = QInputDialog::getItem(this, "Выбор дозатора раствора pH",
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
            if (state_.model.storage_.get_amount("Раствор pH") + 1e-9 < refill)
                throw Invalid_argument_exception("soil_solution", "Недостаточно раствора pH в дозаторе и на складе. Закажите раствор.");
            device->add_resource(refill);
            state_.model.storage_.remove("Раствор pH", refill);
        }
        device->turn_on();
        device->apply_to_bed(*bed, dose);
        log(QString("Кислотность грядки обработана разовой дозой %1 кг. Новый pH: %2.")
            .arg(dose, 0, 'f', 2).arg(bed->get_soil_ph(), 0, 'f', 2));
        log_business_action("Разовая обработка кислотности грядки; агроном: " + QString::fromStdString(bed->get_agronomist_name()), "Агроном");
        register_agronomist_action(bed->get_agronomist_name());
        refresh_all_views();
        save_current_data(false);
    } catch (const Greenhouse_exception& error) {
        device->turn_off();
        handle_exception(error, "Разовая обработка кислотности");
    }
}
