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
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Humidity_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Solar_panel.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Fertilizer_Equipment.h"
#include "Class/Inheritor/Equipment/Header/Single_use_Equipment.h"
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
#include <QFrame>
#include <QPainter>
#include <QLinearGradient>
#include <QPixmap>
#include <QMenu>
#include <QMetaObject>
#include <QCursor>
#include <QMouseEvent>
#include <functional>
#include <utility>
#include <QTableWidgetItem>
#include <QListView>
#include <QSize>
#include <QHeaderView>
#include <QScrollBar>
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


namespace {
class GreenhouseOverviewMap final : public QWidget {
public:
    explicit GreenhouseOverviewMap(std::function<const Greenhouse*()> greenhouse_getter,
                                   std::function<const Bed*()> selected_bed_getter,
                                   std::function<void(int, bool)> bed_action, QWidget* parent = nullptr)
        : QWidget(parent), greenhouse_getter_(std::move(greenhouse_getter)),
          selected_bed_getter_(std::move(selected_bed_getter)), bed_action_(std::move(bed_action)) {
        setMinimumSize(420, 260);
        setToolTip("ЛКМ по грядке — выбрать её. ПКМ по грядке — сменить ответственного агронома.");
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.fillRect(rect(), QColor("#f2f6f1"));
        const Greenhouse* greenhouse = greenhouse_getter_ ? greenhouse_getter_() : nullptr;
        if (!greenhouse) {
            painter.setPen(QColor("#536b59"));
            painter.drawText(rect(), Qt::AlignCenter, "Площадь теплицы будет показана после выбора теплицы");
            return;
        }
        const double margin = 28.0;
        const double available_w = std::max(100.0, width()-2*margin);
        const double available_h = std::max(100.0, height()-70.0);
        const double scale = std::min(available_w/greenhouse->get_length(), available_h/greenhouse->get_width());
        const double w = greenhouse->get_length() * scale;
        const double h = greenhouse->get_width() * scale;
        const QRectF area((width()-w)/2.0, 30.0+(available_h-h)/2.0, w, h);
        QLinearGradient floor_gradient(area.topLeft(), area.bottomRight());
        floor_gradient.setColorAt(0.0, QColor("#f0f7ed"));
        floor_gradient.setColorAt(1.0, QColor("#dcebdc"));
        painter.setPen(QPen(QColor("#78917d"), 2));
        painter.setBrush(floor_gradient);
        painter.drawRoundedRect(area, 10, 10);
        painter.setPen(QPen(QColor("#d0dbd0"), 1, Qt::DotLine));
        for (std::size_t step = 1; static_cast<double>(step) * 0.5 < greenhouse->get_length(); ++step) {
            const double x = static_cast<double>(step) * 0.5;
            painter.drawLine(QPointF(area.left() + x * scale, area.top()),
                             QPointF(area.left() + x * scale, area.bottom()));
        }
        for (std::size_t step = 1; static_cast<double>(step) * 0.5 < greenhouse->get_width(); ++step) {
            const double y = static_cast<double>(step) * 0.5;
            painter.drawLine(QPointF(area.left(), area.top() + y * scale),
                             QPointF(area.right(), area.top() + y * scale));
        }
        const Bed* selected = selected_bed_getter_ ? selected_bed_getter_() : nullptr;
        for (std::size_t i=0; i<greenhouse->get_bed_count(); ++i) {
            const Bed* bed = greenhouse->get_bed(i);
            if (!bed) continue;
            QRectF r(area.left()+bed->get_position_x()*scale, area.top()+bed->get_position_y()*scale,
                     bed->get_length()*scale, bed->get_width()*scale);
            QLinearGradient soil_gradient(r.topLeft(), r.bottomLeft());
            soil_gradient.setColorAt(0.0, QColor("#b8895c"));
            soil_gradient.setColorAt(1.0, QColor("#805b3d"));
            painter.setBrush(soil_gradient);
            const bool is_selected = bed == selected;
            painter.setPen(QPen(is_selected ? QColor("#ffe66d") : QColor("#684a32"), is_selected ? 4 : 2));
            painter.drawRoundedRect(r, 7, 7);
            painter.save();
            painter.setClipRect(r.adjusted(5,5,-5,-5));
            painter.setPen(QPen(QColor(255,235,205,55), 1));
            const int stripe_count = std::max(0, static_cast<int>((r.height() - 8.0) / 13.0) + 1);
            for (int stripe_index = 0; stripe_index < stripe_count; ++stripe_index) {
                const double stripe = r.top() + 8.0 + static_cast<double>(stripe_index) * 13.0;
                painter.drawLine(QPointF(r.left() + 4, stripe), QPointF(r.right() - 4, stripe));
            }
            painter.restore();
            painter.setPen(Qt::white);
            painter.drawText(r, Qt::AlignCenter, QString::number(static_cast<qulonglong>(i+1)));
        }
        painter.setPen(QColor("#35483a"));
        painter.drawText(QRectF(area.left(), area.bottom()+5, area.width(), 18), Qt::AlignCenter,
                         QString("%1 × %2 м").arg(greenhouse->get_length()).arg(greenhouse->get_width()));
    }
    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton && event->button() != Qt::RightButton) {
            QWidget::mousePressEvent(event);
            return;
        }
        const Greenhouse* greenhouse = greenhouse_getter_ ? greenhouse_getter_() : nullptr;
        if (!greenhouse) { QWidget::mousePressEvent(event); return; }
        const double margin = 28.0;
        const double available_w = std::max(100.0, width() - 2 * margin);
        const double available_h = std::max(100.0, height() - 70.0);
        const double scale = std::min(available_w / greenhouse->get_length(), available_h / greenhouse->get_width());
        const double w = greenhouse->get_length() * scale;
        const double h = greenhouse->get_width() * scale;
        const QRectF area((width() - w) / 2.0, 30.0 + (available_h - h) / 2.0, w, h);
        const QPointF point = event->position();
        for (std::size_t i = 0; i < greenhouse->get_bed_count(); ++i) {
            const Bed* bed = greenhouse->get_bed(i);
            if (!bed) continue;
            if (const QRectF bed_rect(area.left() + bed->get_position_x() * scale,
                    area.top() + bed->get_position_y() * scale,
                    bed->get_length() * scale, bed->get_width() * scale);
                bed_rect.contains(point)) {
                if (bed_action_) bed_action_(static_cast<int>(i), event->button() == Qt::RightButton);
                update();
                event->accept();
                return;
            }
        }
        QWidget::mousePressEvent(event);
    }
private:
    std::function<const Greenhouse*()> greenhouse_getter_;
    std::function<const Bed*()> selected_bed_getter_;
    std::function<void(int, bool)> bed_action_;
};
}

void MainWindowCore::show_selected_plant(int row) {
    if (state_.model.greenhouse_ == nullptr || row < 0) return;
    const QListWidgetItem* item = state_.widgets.plant_catalog_widget_->item(row);
    if (item == nullptr) return;
    const int bed_index = item->data(Qt::UserRole).toInt();
    const int plant_index = item->data(Qt::UserRole + 1).toInt();
    if (bed_index < 0 || plant_index < 0 ||
        static_cast<std::size_t>(bed_index) >= state_.model.greenhouse_->get_bed_count()) return;
    const Bed* bed = state_.model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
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
    state_.widgets.plant_details_label_->setText(QString(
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

    if (state_.widgets.plant_collect_button_ != nullptr) {
        state_.widgets.plant_collect_button_->setEnabled(plant->get_is_mature() && !plant->get_is_dead());
    }
    if (state_.widgets.plant_remove_button_ != nullptr) {
        state_.widgets.plant_remove_button_->setEnabled(plant->get_is_dead());
    }
    const QString visual_id = QString::fromStdString(plant->get_visual_id());
    QString suffix = "_begin.jpg";
    if (plant->get_is_dead()) {
        suffix = "_died.jpg";
    } else if (plant->get_is_mature()) {
        suffix = "_adult.jpg";
    }
    QString image_path = QDir(state_.paths.current_save_folder_).filePath(
        "visuals/plants/" + visual_id + "/" + visual_id + suffix);
    if (!QFileInfo::exists(image_path)) {
        image_path = QDir(QCoreApplication::applicationDirPath()).filePath(
            "visuals/plants/" + visual_id + "/" + visual_id + suffix);
    }
    const QPixmap pixmap(image_path);
    if (!pixmap.isNull()) {
        state_.widgets.plant_visual_label_->setPixmap(
            pixmap.scaled(640, 480, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    } else {
        state_.widgets.plant_visual_label_->setPixmap(QPixmap());
        state_.widgets.plant_visual_label_->setText("Изображение растения не найдено");
    }
}

void MainWindowCore::collect_selected_plant() {
    const QListWidgetItem* item = state_.widgets.plant_catalog_widget_
        ? state_.widgets.plant_catalog_widget_->currentItem() : nullptr;
    if (state_.model.greenhouse_ == nullptr || item == nullptr) return;
    const int bed_index = item->data(Qt::UserRole).toInt();
    const int plant_index = item->data(Qt::UserRole + 1).toInt();
    if (bed_index < 0 || plant_index < 0 ||
        static_cast<std::size_t>(bed_index) >= state_.model.greenhouse_->get_bed_count()) return;
    Bed* bed = state_.model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
    const Plant* plant = bed != nullptr && static_cast<std::size_t>(plant_index) < bed->get_plant_count()
        ? bed->get_plant(static_cast<std::size_t>(plant_index)) : nullptr;
    if (plant == nullptr || !plant->get_is_mature() || plant->get_is_dead()) return;
    if (bed->get_agronomist_name().empty()) {
        QMessageBox::warning(this, "Не назначен агроном", "Назначьте агронома этой грядке перед сбором урожая.");
        return;
    }
    if (!ensure_bed_agronomist_available(bed)) return;
    const QString type = QString::fromStdString(plant->get_type());
    try {
        Bed_care_service{}.collect_plant(*bed, static_cast<std::size_t>(plant_index),
            state_.model.storage_, 1.5, [](Plant*) {
                // The owning view refreshes after the batch operation.
            });
        log(QString("Собрано растение «%1» из вкладки «Растения».").arg(type));
        log_business_action(QString("Сбор растения «%1» из карточки культуры").arg(type), "Агроном");
        register_agronomist_action(bed->get_agronomist_name());
        refresh_all_views();
        save_current_data(false);
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Сбор растения");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Сбор растения: ошибка пути");
    }
}

void MainWindowCore::remove_selected_plant() {
    const QListWidgetItem* item = state_.widgets.plant_catalog_widget_
        ? state_.widgets.plant_catalog_widget_->currentItem() : nullptr;
    if (state_.model.greenhouse_ == nullptr || item == nullptr) return;
    const int bed_index = item->data(Qt::UserRole).toInt();
    const int plant_index = item->data(Qt::UserRole + 1).toInt();
    if (bed_index < 0 || plant_index < 0 ||
        static_cast<std::size_t>(bed_index) >= state_.model.greenhouse_->get_bed_count()) return;
    Bed* bed = state_.model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
    const Plant* plant = bed != nullptr && static_cast<std::size_t>(plant_index) < bed->get_plant_count()
        ? bed->get_plant(static_cast<std::size_t>(plant_index)) : nullptr;
    if (plant == nullptr || !plant->get_is_dead()) return;
    if (!ensure_bed_agronomist_available(bed)) return;
    const QString type = QString::fromStdString(plant->get_type());
    bed->remove_plant(static_cast<std::size_t>(plant_index));
    log(QString("Сгнившее растение «%1» удалено из вкладки «Растения».").arg(type));
    log_business_action(QString("Удаление сгнившего растения «%1» из карточки культуры").arg(type));
    register_agronomist_action(bed->get_agronomist_name());
    refresh_all_views();
    save_current_data(false);
}

void MainWindowCore::create_warehouse() {
    const Human* current = nullptr;
    for (const auto& person : state_.model.humans_) {
        if (person && QString::fromStdString(person->get_full_name()) == state_.model.current_operator_name_) {
            current = person.get();
            break;
        }
    }
    if (const auto* op = dynamic_cast<const Operator*>(current);
        op == nullptr || op->get_access_level() < 5) {
        Warehouse_permission_exception error;
        handle_exception(error, "Создание склада");
        return;
    }

    QDialog warehouse_dialog(this);
    warehouse_dialog.setWindowTitle("Добавить склад");
    warehouse_dialog.setMinimumWidth(390);
    auto* warehouse_form = make_parent_owned<QFormLayout>(&warehouse_dialog);
    auto* warehouse_name = make_parent_owned<QLineEdit>(&warehouse_dialog);
    warehouse_name->setPlaceholderText("Например, Склад удобрений");
    auto* warehouse_capacity = make_parent_owned<QDoubleSpinBox>(&warehouse_dialog);
    warehouse_capacity->setRange(1.0, 1000000.0);
    warehouse_capacity->setDecimals(1);
    warehouse_capacity->setValue(500.0);
    warehouse_capacity->setSuffix(" кг");
    warehouse_form->addRow("Название склада:", warehouse_name);
    warehouse_form->addRow("Вместимость:", warehouse_capacity);
    auto* warehouse_buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &warehouse_dialog);
    warehouse_form->addRow(warehouse_buttons);
    connect(warehouse_buttons, &QDialogButtonBox::accepted, &warehouse_dialog, &QDialog::accept);
    connect(warehouse_buttons, &QDialogButtonBox::rejected, &warehouse_dialog, &QDialog::reject);
    if (warehouse_dialog.exec() != QDialog::Accepted) return;
    const QString name = warehouse_name->text().trimmed();
    const double capacity = warehouse_capacity->value();
    if (name.isEmpty()) {
        QMessageBox::warning(this, "Не указано название", "Введите название нового склада.");
        return;
    }
    for (const auto& warehouse : state_.model.additional_warehouses_) {
        if (warehouse.name.compare(name, Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(this, "Склад уже существует", "Склад с таким названием уже добавлен во вкладки.");
            return;
        }
    }
    if (name.compare("Основной склад", Qt::CaseInsensitive) == 0) {
        QMessageBox::warning(this, "Недопустимое название", "Это название зарезервировано для основного склада.");
        return;
    }
    MainWindowWarehouse warehouse;
    warehouse.name = name;
    warehouse.storage = Storage(capacity);
    auto* page = make_parent_owned<QWidget>(state_.widgets.warehouses_tabs_);
    auto* layout = make_parent_owned<QVBoxLayout>(page);
    warehouse.capacity_label = make_parent_owned<QLabel>(QString("%1: 0 / %2 кг").arg(name).arg(capacity, 0, 'f', 1), page);
    auto* filter = make_parent_owned<QLineEdit>(page);
    filter->setPlaceholderText("Поиск ресурса на этом складе…");
    warehouse.list = make_parent_owned<QListWidget>(page);
    layout->addWidget(warehouse.capacity_label);
    layout->addWidget(filter);
    layout->addWidget(warehouse.list, 1);
    connect(filter, &QLineEdit::textChanged, page, [list = warehouse.list](const QString& value) {
        for (int i = 0; i < list->count(); ++i)
            list->item(i)->setHidden(!list->item(i)->text().contains(value.trimmed(), Qt::CaseInsensitive));
    });
    state_.widgets.warehouses_tabs_->addTab(page, name);
    state_.widgets.warehouses_tabs_->setCurrentWidget(page);
    state_.model.additional_warehouses_.push_back(std::move(warehouse));
    save_current_data(false);
    log(QString("Создан склад «%1» вместимостью %2 кг и добавлен отдельной вкладкой.").arg(name).arg(capacity));
}

namespace {
void show_equipment_details(QWidget* parent, const MainWindowState& state, const QListWidgetItem* item) {
        if (!item || !state.model.greenhouse_) return;
        const std::size_t index = static_cast<std::size_t>(item->data(Qt::UserRole + 3).toULongLong());
        if (index >= state.model.greenhouse_->get_equipment_count()) return;
        const Equipment* equipment = state.model.greenhouse_->get_equipment(index);
        if (!equipment) return;
        const int durability = std::clamp(static_cast<int>(std::lround(100.0 - equipment->get_wear_level())), 0, 100);
        QString status = equipment->get_is_on() ? QString("Включено") : QString("Выключено");
        if (equipment->get_type() == "Humidity_sensor") status = "Пассивное измерение";
        else if (equipment->get_type() == "Soil_conditioner_equipment") status = "Одноразовая обработка";
        if (equipment->get_is_broken()) status = "Неисправно";
        if (equipment->get_repair_in_progress()) status = "На ремонте";
        const QString raw_type = QString::fromStdString(equipment->get_type());
        const QMap<QString, QString> type_labels{
            {"Lighting", "Осветительная лампа"}, {"Ventilation_equipment", "Вентиляция"},
            {"Sensor", "Датчик контроля среды"}, {"Light_sensor", "Датчик освещённости"},
            {"CO2_sensor", "Датчик CO₂"}, {"Humidity_sensor", "Пассивный датчик влажности почвы"}, {"Solar_panel", "Солнечная панель"},
            {"Watering_equipment", "Система полива"}, {"Fertilizer_equipment", "Система удобрений"},
            {"Soil_conditioner_equipment", "Регулятор кислотности"}};
        const QString localized_type = type_labels.value(raw_type, raw_type);
        QString extra;
        if (const auto* panel = dynamic_cast<const Solar_panel*>(equipment))
            extra += QString("<tr><td>Выработка</td><td><b>%1 ед. энергии/ч</b></td></tr>").arg(panel->get_generation_rate(), 0, 'f', 1);
        if (const auto* light_sensor = dynamic_cast<const Light_sensor*>(equipment))
            extra += QString("<tr><td>Последнее измерение</td><td><b>%1%</b></td></tr>").arg(light_sensor->get_last_value(), 0, 'f', 1);
        if (const auto* co2_sensor = dynamic_cast<const CO2_sensor*>(equipment))
            extra += QString("<tr><td>Последнее измерение</td><td><b>%1 ppm</b></td></tr>").arg(co2_sensor->get_last_value(), 0, 'f', 0);
        if (const auto* humidity_sensor = dynamic_cast<const Humidity_sensor*>(equipment)) {
            extra += QString("<tr><td>Средняя влажность почвы</td><td><b>%1%</b></td></tr>").arg(humidity_sensor->get_last_value(), 0, 'f', 1);
            if (humidity_sensor->is_too_humid_for_dry_crops()) {
                extra += "<tr><td colspan='2'><b style='color:#a34a32'>Влажность выше ориентира для засухоустойчивых культур (45%)</b></td></tr>";
            } else {
                extra += "<tr><td colspan='2'>Влажность в пределах ориентира для засухоустойчивых культур (до 45%)</td></tr>";
            }
        }
        if (const auto* single_use = dynamic_cast<const Single_use_equipment*>(equipment)) {
            extra += QString("<tr><td>Остаток ресурса</td><td><b>%1</b></td></tr>").arg(single_use->get_resource_left(), 0, 'f', 2);
            extra += QString("<tr><td>Расход за операцию</td><td><b>%1</b></td></tr>").arg(single_use->get_resource_consumption(), 0, 'f', 2);
        }
        extra += QString("<tr><td>Запчасти для ремонта</td><td><b>%1 кг</b></td></tr>").arg(equipment->get_required_spare_parts(), 0, 'f', 2);
        if (equipment->get_repair_in_progress())
            extra += QString("<tr><td>Осталось ремонта</td><td><b>%1 ч</b></td></tr>").arg(equipment->get_repair_hours_left(), 0, 'f', 1);
        const QString html = QString(
            "<div style='min-width:380px;color:#26382c'><h2 style='color:#285b35'>%1</h2>"
            "<table width='100%' cellspacing='7'>"
            "<tr><td>Тип</td><td><b>%2</b></td></tr><tr><td>Состояние</td><td><b>%3</b></td></tr>"
            "<tr><td>Прочность</td><td><b>%4%</b></td></tr><tr><td>Износ</td><td><b>%5%</b></td></tr>"
            "<tr><td>Потребление энергии</td><td><b>%6 ед./ч</b></td></tr>%7</table></div>")
            .arg(QString::fromStdString(equipment->get_name()).toHtmlEscaped())
            .arg(localized_type.toHtmlEscaped()).arg(status).arg(durability)
            .arg(equipment->get_wear_level(), 0, 'f', 1)
            .arg(equipment->get_energy_requirement(), 0, 'f', 2).arg(extra);
        QMessageBox details(parent);
        details.setWindowTitle("Характеристики оборудования");
        details.setTextFormat(Qt::RichText);
        details.setText(html);
        details.setIcon(QMessageBox::NoIcon);
        details.exec();
    
}
}

void MainWindowCore::setup_ui() {
    auto* main_splitter = make_parent_owned<QSplitter>(Qt::Horizontal, this);
    auto* left_panel = make_parent_owned<QWidget>(this);
    auto* left_layout = make_parent_owned<QVBoxLayout>(left_panel);

    auto* btn_load_all = make_parent_owned<QPushButton>("Загрузить новую теплицу", this);
    btn_load_all->setObjectName("btn_load_all");
    auto* btn_create_greenhouse = make_parent_owned<QPushButton>("＋ Создать новую теплицу", this);
    btn_create_greenhouse->setObjectName("btn_create_greenhouse");
    auto* btn_switch_greenhouse = make_parent_owned<QPushButton>("Выбрать теплицу", this);
    btn_switch_greenhouse->setObjectName("btn_switch_greenhouse");

    state_.widgets.operator_label_ = make_parent_owned<QLabel>("Текущий оператор: Не выбран", this);
    state_.widgets.operator_label_->setStyleSheet("font-weight: bold; color: #2c3e50;");
    auto* btn_switch_operator = make_parent_owned<QPushButton>("Сменить оператора", this);
    btn_switch_operator->setObjectName("btn_switch_operator");
    left_layout->addWidget(state_.widgets.operator_label_);
    state_.widgets.weather_visual_label_ = make_parent_owned<QLabel>("Погода не определена", this);
    state_.widgets.weather_visual_label_->setMinimumHeight(72);
    state_.widgets.weather_visual_label_->setAlignment(Qt::AlignCenter);
    state_.widgets.weather_visual_label_->setScaledContents(false);
    left_layout->addWidget(state_.widgets.weather_visual_label_);
    left_layout->addWidget(btn_switch_operator);
    auto* btn_edit_operator_profile = make_parent_owned<QPushButton>("Изменить профиль оператора", this);
    btn_edit_operator_profile->setObjectName("btn_edit_operator_profile");
    left_layout->addWidget(btn_edit_operator_profile);
    connect(btn_edit_operator_profile, &QPushButton::clicked, this, [this]() {
        for (std::size_t i = 0; i < state_.model.humans_.size(); ++i) {
            const Human* person = state_.model.humans_[i].get();
            if (person && person->get_role() == "Operator" &&
                QString::fromStdString(person->get_full_name()) == state_.model.current_operator_name_) {
                QMetaObject::invokeMethod(this, "on_edit_human_clicked", Qt::DirectConnection,
                    Q_ARG(int, static_cast<int>(i)));
                return;
            }
        }
        QMessageBox::information(this, "Профиль оператора", "Сначала выполните вход под учётной записью оператора.");
    });

    // Сначала создаём дерево структуры и только после этого добавляем его
    // в layout. Обращение к tree_widget_ до make_parent_owned приводило
    // к разыменованию nullptr и аварийному завершению при запуске.
    // Дерево отображается в общей левой панели приложения.
    state_.widgets.tree_widget_ = make_parent_owned<QTreeWidget>(this);
    state_.widgets.tree_widget_->setObjectName("tree_widget");
    state_.widgets.tree_widget_->setHeaderLabel("СТРУКТУРА ТЕПЛИЦЫ · выберите грядку");
    state_.widgets.tree_widget_->setMinimumHeight(260);
    state_.widgets.tree_widget_->setStyleSheet("QTreeWidget { background:#f3f8f2; border:2px solid #91b69a; border-radius:10px; font-size:11pt; } QTreeWidget::item { min-height:30px; padding:4px; } QTreeWidget::item:selected { background:#d5ead8; color:#1e4b2d; font-weight:700; }");

    // Дерево грядок постоянно находится слева на общей панели.
    left_layout->addWidget(state_.widgets.tree_widget_, 1);

    // Компактная панель времени и журнала находится под деревом.
    state_.widgets.bottom_panel_ = make_parent_owned<BottomPanelWidget>(this);
    state_.widgets.bottom_panel_->setMinimumHeight(145);
    state_.widgets.bottom_panel_->setMaximumHeight(165);
    left_layout->addWidget(state_.widgets.bottom_panel_, 0);

    state_.widgets.environment_indicators_ = make_parent_owned<EnvironmentIndicatorsWidget>(this);
    auto* right_panel = make_parent_owned<QWidget>(this);
    auto* right_layout = make_parent_owned<QVBoxLayout>(right_panel);
    right_layout->setContentsMargins(0,0,0,0);
    right_layout->addWidget(state_.widgets.environment_indicators_);
    state_.widgets.tab_widget_ = make_parent_owned<QTabWidget>(this);
    right_layout->addWidget(state_.widgets.tab_widget_,1);

    auto* greenhouse_tab = make_parent_owned<QWidget>(this);
    auto* greenhouse_layout = make_parent_owned<QVBoxLayout>(greenhouse_tab);
    auto* greenhouse_title = make_parent_owned<QLabel>("Управление теплицами", greenhouse_tab);
    greenhouse_title->setStyleSheet("font-size:18pt;font-weight:700;color:#294d37;padding:8px;");
    auto* greenhouse_actions = make_parent_owned<QHBoxLayout>();
    btn_load_all->setMinimumHeight(42);
    btn_create_greenhouse->setMinimumHeight(42);
    btn_switch_greenhouse->setText("Выбрать / сменить теплицу");
    btn_switch_greenhouse->setMinimumHeight(42);
    greenhouse_actions->addWidget(btn_load_all);
    greenhouse_actions->addWidget(btn_create_greenhouse);
    greenhouse_actions->addWidget(btn_switch_greenhouse);
    greenhouse_layout->addWidget(greenhouse_title);
    greenhouse_layout->addLayout(greenhouse_actions);
    auto* structure_title = make_parent_owned<QLabel>("Структура теплицы и грядки", greenhouse_tab);
    structure_title->setStyleSheet("font-size:14pt;font-weight:700;color:#294d37;padding:8px 2px 2px;");
    greenhouse_layout->addWidget(structure_title);
    state_.widgets.greenhouse_summary_label_ = make_parent_owned<QLabel>("Сведения о теплице загружаются…", greenhouse_tab);
    state_.widgets.greenhouse_summary_label_->setWordWrap(true);
    state_.widgets.greenhouse_summary_label_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    state_.widgets.greenhouse_summary_label_->setMinimumHeight(140);
    state_.widgets.greenhouse_summary_label_->setMaximumHeight(170);
    state_.widgets.greenhouse_summary_label_->setStyleSheet("QLabel { background:#f4f8f3; border:1px solid #d5e2d5; border-radius:12px; padding:10px; color:#294d37; font-size:10pt; }");
    greenhouse_layout->addWidget(state_.widgets.greenhouse_summary_label_);

    auto* greenhouse_area = make_parent_owned<QFrame>(greenhouse_tab);
    greenhouse_area->setFrameShape(QFrame::StyledPanel);
    greenhouse_area->setMinimumHeight(300);
    auto* greenhouse_area_layout = make_parent_owned<QVBoxLayout>(greenhouse_area);
    greenhouse_area_layout->setContentsMargins(0,0,0,0);
    state_.widgets.greenhouse_area_map_ = make_parent_owned<GreenhouseOverviewMap>(
        [this]() { return state_.model.greenhouse_; },
        [this]() { return state_.model.current_selected_bed_; },
        [this](int bed_index, bool context_menu) {
            if (!state_.model.greenhouse_ || bed_index < 0 ||
                static_cast<std::size_t>(bed_index) >= state_.model.greenhouse_->get_bed_count()) return;
            state_.model.current_selected_bed_ = state_.model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
            if (context_menu) {
                QMenu menu(state_.widgets.greenhouse_area_map_);
                const QAction* change = menu.addAction("Сменить ответственного агронома");
                if (const QAction* chosen = menu.exec(QCursor::pos()); chosen == change) {
                    // setup_ui() принадлежит MainWindowCore, а обработчик — MainWindow.
                    // Вызываем слот через meta-object, чтобы не обращаться к методу
                    // производного класса из базового.
                    QMetaObject::invokeMethod(this, "on_change_bed_agronomist_clicked", Qt::DirectConnection);
                }
            } else {
                refresh_all_views();
            }
            if (state_.widgets.greenhouse_area_map_) state_.widgets.greenhouse_area_map_->update();
        }, greenhouse_area);
    greenhouse_area_layout->addWidget(state_.widgets.greenhouse_area_map_, 1);
    greenhouse_layout->addWidget(greenhouse_area, 1);
    auto* bed_management_row = make_parent_owned<QHBoxLayout>();
    auto* add_bed_button = make_parent_owned<QPushButton>("＋ Добавить грядку", greenhouse_tab);
    auto* remove_bed_button = make_parent_owned<QPushButton>("− Удалить выбранную грядку", greenhouse_tab);
    add_bed_button->setMinimumHeight(38);
    remove_bed_button->setMinimumHeight(38);
    bed_management_row->addWidget(add_bed_button);
    bed_management_row->addWidget(remove_bed_button);
    greenhouse_layout->addLayout(bed_management_row);
    connect(add_bed_button, &QPushButton::clicked, this, [this]() {
        QMetaObject::invokeMethod(this, "on_add_bed_clicked", Qt::DirectConnection);
    });
    connect(remove_bed_button, &QPushButton::clicked, this, [this]() {
        QMetaObject::invokeMethod(this, "on_remove_bed_clicked", Qt::DirectConnection);
    });
    state_.widgets.tab_widget_->addTab(greenhouse_tab, "Теплица");

    state_.widgets.beds_widget_ = make_parent_owned<BedsWidget>(this);
    state_.widgets.tab_widget_->addTab(state_.widgets.beds_widget_, "Грядка");

    auto* plant_tab = make_parent_owned<QWidget>(this);
    auto* plant_tab_layout = make_parent_owned<QHBoxLayout>(plant_tab);
    auto* plant_catalog_panel = make_parent_owned<QWidget>(plant_tab);
    auto* plant_catalog_layout = make_parent_owned<QVBoxLayout>(plant_catalog_panel);
    plant_catalog_layout->setContentsMargins(0,0,0,0);
    state_.widgets.plant_filter_ = make_parent_owned<QLineEdit>(plant_catalog_panel);
    state_.widgets.plant_filter_->setPlaceholderText("Найти растение, культуру или грядку…");
    state_.widgets.plant_catalog_widget_ = make_parent_owned<QListWidget>(plant_catalog_panel);
    state_.widgets.plant_catalog_widget_->setViewMode(QListView::ListMode);
    state_.widgets.plant_catalog_widget_->setFlow(QListView::TopToBottom);
    state_.widgets.plant_catalog_widget_->setWrapping(false);
    state_.widgets.plant_catalog_widget_->setWordWrap(true);
    state_.widgets.plant_catalog_widget_->setIconSize(QSize(64, 64));
    state_.widgets.plant_catalog_widget_->setMovement(QListView::Static);
    state_.widgets.plant_catalog_widget_->setResizeMode(QListView::Adjust);
    state_.widgets.plant_catalog_widget_->setGridSize(QSize(340, 104));
    state_.widgets.plant_catalog_widget_->setSpacing(10);
    plant_catalog_layout->addWidget(state_.widgets.plant_filter_);
    plant_catalog_layout->addWidget(state_.widgets.plant_catalog_widget_, 1);
    state_.widgets.plant_catalog_widget_->setMinimumWidth(330);
    state_.widgets.plant_catalog_widget_->setAlternatingRowColors(false);
    state_.widgets.plant_catalog_widget_->setStyleSheet("QListWidget { background: #f3f7f2; border: 0; } QListWidget::item { background: #ffffff; border: 1px solid #dce7dc; border-radius: 12px; padding: 8px; margin: 3px; color: #24352b; } QListWidget::item:selected { background: #e4f1e4; border: 2px solid #6c9e72; color: #203b2a; }");
    auto* plant_info_panel = make_parent_owned<QWidget>(plant_tab);
    auto* plant_info_layout = make_parent_owned<QVBoxLayout>(plant_info_panel);
    state_.widgets.plant_visual_label_ = make_parent_owned<QLabel>("Выберите растение", plant_info_panel);
    state_.widgets.plant_visual_label_->setAlignment(Qt::AlignCenter);
    state_.widgets.plant_visual_label_->setMinimumSize(380, 300);
    state_.widgets.plant_visual_label_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    state_.widgets.plant_visual_label_->setStyleSheet("QLabel { background: #edf5ed; border: 1px solid #c8d9c8; border-radius: 14px; padding: 10px; color: #456; }");
    state_.widgets.plant_visual_label_->setScaledContents(false);
    state_.widgets.plant_details_label_ = make_parent_owned<QLabel>("<h2>Карточка растения</h2><p>Выберите растение в списке, чтобы увидеть его состояние, параметры и рекомендации.</p>", plant_info_panel);
    state_.widgets.plant_details_label_->setWordWrap(true);
    state_.widgets.plant_details_label_->setTextFormat(Qt::RichText);
    state_.widgets.plant_details_label_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    state_.widgets.plant_details_label_->setStyleSheet("QLabel { background: #f7faf7; border: 1px solid #dce8dc; border-radius: 12px; padding: 14px; color: #24352b; }");
    auto* plant_actions = make_parent_owned<QHBoxLayout>();
    state_.widgets.plant_collect_button_ = make_parent_owned<QPushButton>("Собрать урожай", plant_info_panel);
    state_.widgets.plant_remove_button_ = make_parent_owned<QPushButton>("Убрать погибшее", plant_info_panel);
    state_.widgets.plant_collect_button_->setEnabled(false);
    state_.widgets.plant_remove_button_->setEnabled(false);
    state_.widgets.plant_collect_button_->setStyleSheet("QPushButton { background: #347b4b; color: white; padding: 9px 16px; border-radius: 8px; font-weight: 600; } QPushButton:disabled { background: #aab8ad; }");
    state_.widgets.plant_remove_button_->setStyleSheet("QPushButton { background: #a64b45; color: white; padding: 9px 16px; border-radius: 8px; font-weight: 600; } QPushButton:disabled { background: #c6b1af; }");
    plant_actions->addWidget(state_.widgets.plant_collect_button_);
    plant_actions->addWidget(state_.widgets.plant_remove_button_);
    plant_actions->addStretch(1);
    plant_info_layout->addWidget(state_.widgets.plant_visual_label_, 3);
    plant_info_layout->addWidget(state_.widgets.plant_details_label_, 2);
    plant_info_layout->addLayout(plant_actions);
    plant_tab_layout->addWidget(plant_catalog_panel, 2);
    plant_tab_layout->addWidget(plant_info_panel, 3);
    connect(state_.widgets.plant_filter_, &QLineEdit::textChanged, this, [this](const QString& text) {
        const QString needle = text.trimmed();
        for (int i = 0; i < state_.widgets.plant_catalog_widget_->count(); ++i)
            state_.widgets.plant_catalog_widget_->item(i)->setHidden(!state_.widgets.plant_catalog_widget_->item(i)->text().contains(needle, Qt::CaseInsensitive));
    });
    state_.widgets.tab_widget_->addTab(plant_tab, "Растения");
    connect(state_.widgets.plant_catalog_widget_, &QListWidget::currentRowChanged,
            this, &MainWindowCore::show_selected_plant);

    connect(state_.widgets.plant_collect_button_, &QPushButton::clicked,
            this, &MainWindowCore::collect_selected_plant);
    connect(state_.widgets.plant_remove_button_, &QPushButton::clicked,
            this, &MainWindowCore::remove_selected_plant);

    auto* storage_tab = make_parent_owned<QWidget>();
    auto* storage_layout = make_parent_owned<QVBoxLayout>(storage_tab);
    state_.widgets.storage_capacity_label_ = make_parent_owned<QLabel>("Склад: 0 / 0 кг", storage_tab);
    state_.widgets.storage_capacity_label_->setObjectName("storage_capacity_summary");
    state_.widgets.storage_filter_ = make_parent_owned<QLineEdit>(storage_tab);
    state_.widgets.storage_filter_->setPlaceholderText("Поиск ресурса или культуры…");
    state_.widgets.storage_list_widget_ = make_parent_owned<QListWidget>(storage_tab);
    auto* btn_export_crops = make_parent_owned<QPushButton>("Выгрузить только культуры", storage_tab);
    btn_export_crops->setObjectName("btn_export_crops");
    auto* btn_export_storage = make_parent_owned<QPushButton>("Выгрузить весь склад", storage_tab);
    btn_export_storage->setObjectName("btn_export_storage");
    auto* btn_add_warehouse = make_parent_owned<QPushButton>("＋ Добавить новый склад (администратор)", storage_tab);
    btn_add_warehouse->setObjectName("btn_add_warehouse");
    auto* storage_export_row = make_parent_owned<QHBoxLayout>();
    storage_export_row->addWidget(btn_export_crops);
    storage_export_row->addWidget(btn_export_storage);
    state_.widgets.warehouses_tabs_ = make_parent_owned<QTabWidget>(storage_tab);
    auto* primary_warehouse_page = make_parent_owned<QWidget>(state_.widgets.warehouses_tabs_);
    auto* primary_warehouse_layout = make_parent_owned<QVBoxLayout>(primary_warehouse_page);
    primary_warehouse_layout->addWidget(state_.widgets.storage_capacity_label_);
    primary_warehouse_layout->addWidget(state_.widgets.storage_filter_);
    primary_warehouse_layout->addWidget(state_.widgets.storage_list_widget_, 1);
    primary_warehouse_layout->addLayout(storage_export_row);
    state_.widgets.warehouses_tabs_->addTab(primary_warehouse_page, "Основной склад");
    storage_layout->addWidget(state_.widgets.warehouses_tabs_, 1);
    storage_layout->addWidget(btn_add_warehouse);
    connect(btn_add_warehouse, &QPushButton::clicked, this, &MainWindowCore::create_warehouse);
    connect(state_.widgets.storage_filter_, &QLineEdit::textChanged, this, [this](const QString& text) {
        const QString needle = text.trimmed();
        for (int i = 0; i < state_.widgets.storage_list_widget_->count(); ++i)
            state_.widgets.storage_list_widget_->item(i)->setHidden(!state_.widgets.storage_list_widget_->item(i)->text().contains(needle, Qt::CaseInsensitive));
    });
    state_.widgets.tab_widget_->addTab(storage_tab, "Склад");

    auto* orders_tab = make_parent_owned<QWidget>();
    auto* orders_layout = make_parent_owned<QVBoxLayout>(orders_tab);
    auto* orders_title = make_parent_owned<QLabel>("Заказы ресурсов и поставки", orders_tab);
    orders_title->setStyleSheet("font-size: 15pt; font-weight: 700; color: #294d37; padding: 4px 0;");
    state_.widgets.orders_filter_ = make_parent_owned<QLineEdit>(orders_tab);
    state_.widgets.orders_filter_->setPlaceholderText("Фильтр заказов: ресурс, агроном, статус…");
    state_.widgets.procurement_list_widget_ = make_parent_owned<QListWidget>(orders_tab);
    auto* btn_order_resources = make_parent_owned<QPushButton>("＋ Создать заказ ресурса", orders_tab);
    btn_order_resources->setObjectName("btn_order_resources");
    orders_layout->addWidget(orders_title);
    orders_layout->addWidget(state_.widgets.orders_filter_);
    orders_layout->addWidget(state_.widgets.procurement_list_widget_, 1);
    orders_layout->addWidget(btn_order_resources);
    connect(btn_order_resources, &QPushButton::clicked, this, [this]() { create_resource_order(); });
    connect(state_.widgets.orders_filter_, &QLineEdit::textChanged, this, [this](const QString& text) {
        const QString needle = text.trimmed();
        for (int i = 0; i < state_.widgets.procurement_list_widget_->count(); ++i)
            state_.widgets.procurement_list_widget_->item(i)->setHidden(!state_.widgets.procurement_list_widget_->item(i)->text().contains(needle, Qt::CaseInsensitive));
    });
    state_.widgets.tab_widget_->addTab(orders_tab, "Заказы");

    auto* equip_tab = make_parent_owned<QWidget>();
    auto* equip_layout = make_parent_owned<QVBoxLayout>(equip_tab);
    state_.widgets.equipment_filter_ = make_parent_owned<QLineEdit>(equip_tab);
    state_.widgets.equipment_filter_->setPlaceholderText("Поиск оборудования, состояния или типа…");
    state_.widgets.equipment_list_widget_ = make_parent_owned<QListWidget>(equip_tab);
    state_.widgets.equipment_list_widget_->setMinimumWidth(0);
    state_.widgets.equipment_list_widget_->setUniformItemSizes(false);
    state_.widgets.equipment_list_widget_->setSpacing(8);
    state_.widgets.equipment_list_widget_->setContentsMargins(6, 6, 6, 6);
    state_.widgets.equipment_list_widget_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    state_.widgets.equipment_list_widget_->setStyleSheet(
        "QListWidget{background:#f4f6f4;border:1px solid #dce3dd;border-radius:10px;padding:5px;}"
        "QListWidget::item{border:0;background:transparent;padding:2px;}"
        "QListWidget::item:selected{background:transparent;border:0;}");
    connect(state_.widgets.equipment_list_widget_, &QListWidget::itemClicked, this, [this](const QListWidgetItem* item) {
        show_equipment_details(this, state_, item);
    });
    connect(state_.widgets.equipment_filter_, &QLineEdit::textChanged, this, [this](const QString& text) {
        const QString needle = text.trimmed();
        for (int i = 0; i < state_.widgets.equipment_list_widget_->count(); ++i)
            state_.widgets.equipment_list_widget_->item(i)->setHidden(!state_.widgets.equipment_list_widget_->item(i)->text().contains(needle, Qt::CaseInsensitive));
    });
    auto* equip_btns = make_parent_owned<QHBoxLayout>();
    auto* btn_add_lamp = make_parent_owned<QPushButton>("Добавить оборудование", this);
    btn_add_lamp->setObjectName("btn_add_equipment");
    auto* btn_repair_all = make_parent_owned<QPushButton>("Начать ремонт выбранного", this);
    btn_repair_all->setObjectName("btn_repair_equipment");
    equip_btns->addWidget(btn_add_lamp);
    equip_btns->addWidget(btn_repair_all);
    equip_layout->addWidget(state_.widgets.equipment_filter_);
    equip_layout->addWidget(state_.widgets.equipment_list_widget_, 1);
    equip_layout->addLayout(equip_btns);
    state_.widgets.tab_widget_->addTab(equip_tab, "Оборудование");

    auto* humans_tab = make_parent_owned<QWidget>();
    auto* humans_layout = make_parent_owned<QVBoxLayout>(humans_tab);
    auto* operators_title = make_parent_owned<QLabel>("Операторы", humans_tab);
    operators_title->setStyleSheet("font-size: 13pt; font-weight: 700; color: #294d37;");
    state_.widgets.operators_filter_ = make_parent_owned<QLineEdit>(humans_tab);
    state_.widgets.operators_filter_->setPlaceholderText("Поиск оператора…");
    state_.widgets.operators_table_widget_ = make_parent_owned<QTableWidget>(humans_tab);
    state_.widgets.operators_table_widget_->setColumnCount(3);
    state_.widgets.operators_table_widget_->setHorizontalHeaderLabels({"Оператор", "Уровень", "Управление"});
    state_.widgets.operators_table_widget_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    state_.widgets.operators_table_widget_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    state_.widgets.operators_table_widget_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    state_.widgets.operators_table_widget_->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    state_.widgets.operators_table_widget_->setColumnWidth(0, 280);
    state_.widgets.operators_table_widget_->setColumnWidth(1, 72);
    state_.widgets.operators_table_widget_->setColumnWidth(2, 235);
    state_.widgets.operators_table_widget_->setMinimumHeight(145);
    state_.widgets.operators_table_widget_->setMaximumHeight(270);
    state_.widgets.operators_table_widget_->setWordWrap(true);
    state_.widgets.operators_table_widget_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    state_.widgets.operators_table_widget_->horizontalHeader()->setMinimumSectionSize(55);
    state_.widgets.operators_table_widget_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    state_.widgets.operators_table_widget_->setSelectionBehavior(QAbstractItemView::SelectRows);
    state_.widgets.operators_table_widget_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(state_.widgets.operators_filter_, &QLineEdit::textChanged, this, [this](const QString& text) {
        for (int r = 0; r < state_.widgets.operators_table_widget_->rowCount(); ++r)
            state_.widgets.operators_table_widget_->setRowHidden(r, !state_.widgets.operators_table_widget_->item(r,0)->text().contains(text.trimmed(), Qt::CaseInsensitive));
    });
    auto* agronomists_title = make_parent_owned<QLabel>("Агрономы", humans_tab);
    agronomists_title->setStyleSheet("font-size: 13pt; font-weight: 700; color: #294d37; padding-top: 6px;");
    state_.widgets.agronomists_filter_ = make_parent_owned<QLineEdit>(humans_tab);
    state_.widgets.agronomists_filter_->setPlaceholderText("Поиск агронома, стаж или статус…");
    state_.widgets.agronomists_table_widget_ = make_parent_owned<QTableWidget>(humans_tab);
    state_.widgets.agronomists_table_widget_->setColumnCount(6);
    state_.widgets.agronomists_table_widget_->setHorizontalHeaderLabels({"ФИО", "Возраст", "Стаж, лет", "Начало работы", "Состояние", "Управление"});
    state_.widgets.agronomists_table_widget_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    state_.widgets.agronomists_table_widget_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    state_.widgets.agronomists_table_widget_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    state_.widgets.agronomists_table_widget_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    state_.widgets.agronomists_table_widget_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    state_.widgets.agronomists_table_widget_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Fixed);
    state_.widgets.agronomists_table_widget_->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    state_.widgets.agronomists_table_widget_->setColumnWidth(1, 68);
    state_.widgets.agronomists_table_widget_->setColumnWidth(2, 72);
    state_.widgets.agronomists_table_widget_->setColumnWidth(3, 110);
    state_.widgets.agronomists_table_widget_->setColumnWidth(5, 190);
    state_.widgets.agronomists_table_widget_->setMinimumHeight(260);
    state_.widgets.agronomists_table_widget_->setWordWrap(true);
    state_.widgets.agronomists_table_widget_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    state_.widgets.agronomists_table_widget_->horizontalHeader()->setMinimumSectionSize(55);
    state_.widgets.agronomists_table_widget_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    state_.widgets.agronomists_table_widget_->setSelectionBehavior(QAbstractItemView::SelectRows);
    state_.widgets.agronomists_table_widget_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(state_.widgets.agronomists_filter_, &QLineEdit::textChanged, this, [this](const QString& text) {
        for (int r = 0; r < state_.widgets.agronomists_table_widget_->rowCount(); ++r) {
            QString row_text;
            for (int c = 0; c < state_.widgets.agronomists_table_widget_->columnCount(); ++c)
                if (state_.widgets.agronomists_table_widget_->item(r,c)) row_text += state_.widgets.agronomists_table_widget_->item(r,c)->text() + " ";
            state_.widgets.agronomists_table_widget_->setRowHidden(r, !row_text.contains(text.trimmed(), Qt::CaseInsensitive));
        }
    });
    auto* btn_hire = make_parent_owned<QPushButton>("＋ Нанять сотрудника", this);
    btn_hire->setObjectName("btn_add_human");
    humans_layout->addWidget(operators_title);
    humans_layout->addWidget(state_.widgets.operators_filter_);
    humans_layout->addWidget(state_.widgets.operators_table_widget_);
    humans_layout->addWidget(agronomists_title);
    humans_layout->addWidget(state_.widgets.agronomists_filter_);
    humans_layout->addWidget(state_.widgets.agronomists_table_widget_, 1);
    humans_layout->addWidget(btn_hire);
    state_.widgets.tab_widget_->addTab(humans_tab, "Персонал");

    auto* schedule_tab = make_parent_owned<QWidget>();
    auto* sched_layout = make_parent_owned<QVBoxLayout>(schedule_tab);
    state_.widgets.schedule_filter_ = make_parent_owned<QLineEdit>(schedule_tab);
    state_.widgets.schedule_filter_->setPlaceholderText("Фильтр операций по названию, типу, грядке или состоянию…");
    state_.widgets.schedule_table_widget_ = make_parent_owned<QTableWidget>(schedule_tab);
    connect(state_.widgets.schedule_filter_, &QLineEdit::textChanged, this, [this](const QString& text) {
        const QString needle = text.trimmed();
        for (int r = 0; r < state_.widgets.schedule_table_widget_->rowCount(); ++r) {
            QString row_text;
            for (int c = 0; c < state_.widgets.schedule_table_widget_->columnCount(); ++c)
                if (state_.widgets.schedule_table_widget_->item(r,c)) row_text += state_.widgets.schedule_table_widget_->item(r,c)->text() + " ";
            state_.widgets.schedule_table_widget_->setRowHidden(r, !row_text.contains(needle, Qt::CaseInsensitive));
        }
    });
    state_.widgets.schedule_table_widget_->setColumnCount(8);
    state_.widgets.schedule_table_widget_->setHorizontalHeaderLabels({"Название", "Тип", "Грядка", "Оборудование", "Первый запуск, ч", "Период, ч", "Приоритет", "Состояние"});
    state_.widgets.schedule_table_widget_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    state_.widgets.schedule_table_widget_->horizontalHeader()->setStretchLastSection(true);
    state_.widgets.schedule_table_widget_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    state_.widgets.schedule_table_widget_->setWordWrap(true);
    state_.widgets.schedule_table_widget_->setTextElideMode(Qt::ElideNone);
    state_.widgets.schedule_table_widget_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    state_.widgets.schedule_table_widget_->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    state_.widgets.schedule_table_widget_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    state_.widgets.schedule_table_widget_->setStyleSheet("QTableWidget::item { text-align: center; }");
    auto* btn_add_task = make_parent_owned<QPushButton>("Создать автооперацию", this);
    btn_add_task->setObjectName("btn_add_schedule_operation");
    sched_layout->addWidget(state_.widgets.schedule_filter_);
    sched_layout->addWidget(state_.widgets.schedule_table_widget_);
    sched_layout->addWidget(btn_add_task);
    state_.widgets.tab_widget_->addTab(schedule_tab, "Расписание");

    main_splitter->addWidget(left_panel);
    main_splitter->addWidget(right_panel);
    main_splitter->setStretchFactor(0, 0);
    main_splitter->setStretchFactor(1, 1);
    main_splitter->setSizes({310, 990});
    setCentralWidget(main_splitter);
    setStyleSheet(styleSheet() + R"(
        QWidget { font-size: 11pt; }
        QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox { min-height: 32px; padding: 4px 9px; border: 1px solid #cbd9ce; border-radius: 7px; background: #ffffff; color: #24352b; selection-background-color: #9fc5a5; }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border: 2px solid #6b9b72; }
        QTabWidget::pane { border: 1px solid #d8e3d9; border-radius: 10px; top: -1px; background: #f8fbf8; }
        QTabBar::tab { background: #eaf1ea; color: #405b48; padding: 10px 16px; margin-right: 4px; border-top-left-radius: 8px; border-top-right-radius: 8px; }
        QTabBar::tab:selected { background: #ffffff; color: #245c35; font-weight: 700; border-bottom: 3px solid #5b9667; }
        QGroupBox { border: 1px solid #d5e1d7; border-radius: 10px; margin-top: 12px; padding: 12px; font-weight: 700; color: #31523a; }
        QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; }
        QHeaderView::section { background: #e7f0e8; color: #294d37; font-weight: 700; padding: 8px; border: 0; border-bottom: 1px solid #cfddcf; }
        QTableWidget { gridline-color: #e0e8e1; alternate-background-color: #f2f7f2; border: 1px solid #d8e3d9; border-radius: 9px; }
        QPushButton { min-height: 34px; padding: 5px 12px; border: 1px solid #c7d7c9; border-radius: 8px; background: #edf4ed; color: #294d37; font-weight: 600; }
        QPushButton:hover { background: #dcebdd; border-color: #91b297; }
        QPushButton:pressed { background: #cfe2d1; }
        QFrame[frameShape="4"], QFrame[frameShape="5"] { color: #dce7dd; }
    )");
}

