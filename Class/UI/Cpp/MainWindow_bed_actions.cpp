#include "Class/UI/Header/MainWindow_ui_dependencies.h"
#include "Class/UI/Header/MainWindow_runtime_support.h"
#include "Class/UI/Header/Greenhouse_map_painter.h"

#include <QObject>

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
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, map]() {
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
    selection_dialog.setWindowTitle("Выберите грядку на плане для удаления");
    selection_dialog.setMinimumSize(760, 560);
    auto* selection_layout = make_parent_owned<QVBoxLayout>(&selection_dialog);
    auto* map = make_parent_owned<GreenhousePlacementMap>(greenhouse, &selection_dialog, false);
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























