#include "Class/Manager/File_manager/Header/Path_utils.h"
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

namespace {
void apply_schedule_field(MainWindowScheduleRecord& record,
                          std::string_view key, std::string_view value) {
    if (key == "name") record.name = std::string(value);
    else if (key == "type") record.type = std::string(value);
    else if (key == "bed") record.bed_index = std::stoi(std::string(value));
    else if (key == "equipment") record.equipment_index = std::stoi(std::string(value));
    else if (key == "effect") record.effect = std::stod(std::string(value));
    else if (key == "energy") record.energy = std::stod(std::string(value));
    else if (key == "interval") record.interval = std::stod(std::string(value));
    else if (key == "first") record.first_run_delay = std::stod(std::string(value));
    else if (key == "priority") record.priority = std::stoi(std::string(value));
    else if (key == "elapsed") record.elapsed = std::stod(std::string(value));
    else if (key == "pending") record.pending = std::stoi(std::string(value));
}
}

void MainWindowCore::save_schedule_data() const {
    if (state().paths.current_save_folder_.isEmpty()) return;
    const std::string schedule_path = QDir(state().paths.current_save_folder_).filePath("schedule.txt").toUtf8().toStdString();
    std::ofstream out(path_from_utf8(schedule_path), std::ios::trunc);
    if (!out) throw File_open_exception(schedule_path, "writing");
    out << "GREENHOUSE_SCHEDULE_V1\n";
    for (std::size_t i = 0; i < state().model.schedule_.get_operation_count(); ++i) {
        const auto* op = dynamic_cast<const Auto_operation*>(state().model.schedule_.get_operation(i));
        if (!op) continue;
        out << "[OPERATION]\n"
            << "name=" << op->get_name() << "\n"
            << "type=" << op->get_operation_type() << "\n"
            << "bed=" << op->get_bed_index() << "\n"
            << "equipment=" << op->get_equipment_index() << "\n"
            << "effect=" << op->get_effect() << "\n"
            << "energy=" << op->get_energy_cost() << "\n"
            << "interval=" << op->get_interval() << "\n"
            << "first=" << op->get_first_run_delay() << "\n"
            << "priority=" << op->get_priority_level() << "\n"
            << "elapsed=" << op->get_elapsed_time() << "\n"
            << "pending=" << (op->is_first_execution_pending() ? 1 : 0) << "\n"
            << "[/OPERATION]\n";
    }
    out.flush();
    if (!out) throw File_open_exception(schedule_path, "flushing");
}

void MainWindowCore::restore_schedule_operation(const MainWindowScheduleRecord& record) {
    if (record.name.empty() || record.bed_index < 0 || state().model.greenhouse_ == nullptr ||
        static_cast<std::size_t>(record.bed_index) >= state().model.greenhouse_->get_bed_count()) {
        return;
    }
    auto action = build_schedule_action(QString::fromStdString(record.type),
        QString::fromStdString(record.name), record.bed_index, record.equipment_index,
        record.effect, record.energy);
    Auto_operation_options options;
    options.interval = record.interval;
    options.priority_level = record.priority;
    options.action = std::move(action);
    options.first_run_delay = record.first_run_delay;
    options.operation_type = record.type;
    options.bed_index = record.bed_index;
    options.equipment_index = record.equipment_index;
    options.effect = record.effect;
    auto operation = std::make_unique<Auto_operation>(record.name, record.energy,
        nullptr, nullptr, std::move(options));
    operation->restore_timer_state(record.elapsed, record.pending != 0);
    state().model.schedule_.add_operation(std::move(operation));
}

void MainWindowCore::load_schedule_data() {
    state().model.schedule_.clear_operations();
    if (state().paths.current_save_folder_.isEmpty()) return;
    const QString schedule_path = QDir(state().paths.current_save_folder_).filePath("schedule.txt");
    std::ifstream input(path_from_utf8(schedule_path.toUtf8().toStdString()));
    if (!input) return;

    MainWindowScheduleRecord record;
    std::string line;
    while (std::getline(input, line)) {
        if (line == "[OPERATION]") {
            record = MainWindowScheduleRecord{};
            continue;
        }
        if (line == "[/OPERATION]") {
            restore_schedule_operation(record);
            continue;
        }
        const std::size_t separator = line.find('=');
        if (separator == std::string::npos) continue;
        const std::string key = line.substr(0, separator);
        const std::string value = line.substr(separator + 1);
        try {
            apply_schedule_field(record, key, value);
        } catch (const std::invalid_argument& error) {
            qWarning() << "Пропущено повреждённое поле операции:" << key.c_str() << error.what();
        } catch (const std::out_of_range& error) {
            qWarning() << "Значение поля операции вне диапазона:" << key.c_str() << error.what();
        }
    }
    refresh_schedule_view();
}

void MainWindowCore::refresh_weather_visual() {
    if (!state().widgets.weather_visual_label_ || !state().model.current_weather_) return;
    const QString name = QString::fromStdString(state().model.current_weather_->get_name()).toLower();
    QString key = "clear";
    if (name.contains("rain") || name.contains("дожд")) key = "rain";
    else if (name.contains("storm") || name.contains("гроз")) key = "storm";
    else if (name.contains("snow") || name.contains("снег")) key = "snow";
    QString path = Weather_visual_loader::image_path(QDir(state().paths.current_save_folder_).filePath("visuals"), key);
    if (path.isEmpty()) path = Weather_visual_loader::image_path(QCoreApplication::applicationDirPath() + "/visuals", key);
    QPixmap pixmap(path);
    if (!pixmap.isNull()) {
        state().widgets.weather_visual_label_->setPixmap(pixmap.scaled(150, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        state().widgets.weather_visual_label_->setToolTip(QString("Погода: %1").arg(QString::fromStdString(state().model.current_weather_->get_name())));
    } else {
        state().widgets.weather_visual_label_->setPixmap(QPixmap());
        state().widgets.weather_visual_label_->setText(QString("Погода: %1\n(изображение %2.jpg не найдено)")
            .arg(QString::fromStdString(state().model.current_weather_->get_name()), key));
    }
}

bool MainWindowCore::restore_checkpoint_after_error() {
    return recovery_callback_ ? recovery_callback_() : false;
}

void MainWindowCore::handle_exception(const std::exception& e, const QString& action_name) {
    const QString reason = QString::fromUtf8(e.what());
    if (state().model.sys_log_) {
        state().model.sys_log_->log("ИСКЛЮЧЕНИЕ: " + std::string(e.what()) + " (при " + action_name.toUtf8().toStdString() + ")");
    }
    const bool restored = restore_checkpoint_after_error();
    if (state().widgets.bottom_panel_) {
        state().widgets.bottom_panel_->log_message(QString("Ошибка: %1. %2")
            .arg(action_name, restored ? "Восстановлена последняя контрольная точка." : "Программа продолжает работу."));
    }
    QMessageBox::warning(this, "Ошибка операции",
        QString("Действие: %1\nПричина: %2\n\n%3")
            .arg(action_name, reason, restored
                ? "Операция отменена. Состояние восстановлено из последней сохранённой контрольной точки."
                : "Операция не выполнена. Программа продолжит работу; сохранённая контрольная точка недоступна."));
    refresh_all_views();
}

void MainWindowCore::log(const QString& message) {
    if (state().widgets.bottom_panel_) state().widgets.bottom_panel_->log_message(message);
    // Изменения, сопровождаемые пользовательским событием, сразу фиксируются на диске.
    // Периодический таймер и closeEvent служат дополнительной страховкой.
    if (!state().paths.current_save_folder_.isEmpty()) save_current_data(false);
}

void MainWindowCore::log_business_action(const QString& action, const QString& role) {
    if (!state().model.act_log_) return;
    const QString actor_role = role.isEmpty() ? QStringLiteral("Оператор") : role;
    const QString actor_name = state().model.current_operator_name_.isEmpty()
        ? QStringLiteral("Не указан") : state().model.current_operator_name_;
    state().model.act_log_->log_action(actor_role.toUtf8().toStdString(),
                         actor_name.toUtf8().toStdString(),
                         action.toUtf8().toStdString());
}
