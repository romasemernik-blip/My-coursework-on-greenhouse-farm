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

void MainWindowCore::save_schedule_data() const {
    if (state_.paths.current_save_folder_.isEmpty()) return;
    std::ofstream out(path_from_utf8(QDir(state_.paths.current_save_folder_).filePath("schedule.txt").toUtf8().toStdString()), std::ios::trunc);
    if (!out) return;
    out << "GREENHOUSE_SCHEDULE_V1\n";
    for (std::size_t i = 0; i < state_.model.schedule_.get_operation_count(); ++i) {
        const auto* op = dynamic_cast<const Auto_operation*>(state_.model.schedule_.get_operation(i));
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
}

void MainWindowCore::load_schedule_data() {
    state_.model.schedule_.clear_operations();
    if (state_.paths.current_save_folder_.isEmpty()) return;
    std::ifstream in(path_from_utf8(QDir(state_.paths.current_save_folder_).filePath("schedule.txt").toUtf8().toStdString()));
    if (!in) return;
    std::string line, name, type;
    int bed = -1, equipment = -1, priority = 0, pending = 1;
    double effect = 0.0, energy = 0.0, interval = 24.0, first = 0.0, elapsed = 0.0;
    auto reset = [&]() { name.clear(); type.clear(); bed = -1; equipment = -1; priority = 0; pending = 1; effect = energy = elapsed = first = 0.0; interval = 24.0; };
    while (std::getline(in, line)) {
        if (line == "[OPERATION]") { reset(); continue; }
        if (line == "[/OPERATION]") {
            if (!name.empty() && bed >= 0 && static_cast<std::size_t>(bed) < state_.model.greenhouse_->get_bed_count()) {
                auto action = build_schedule_action(QString::fromStdString(type), QString::fromStdString(name), bed, equipment, effect, energy);
                Auto_operation_options options;
                options.interval = interval;
                options.priority_level = priority;
                options.action = std::move(action);
                options.first_run_delay = first;
                options.operation_type = type;
                options.bed_index = bed;
                options.equipment_index = equipment;
                options.effect = effect;
                auto op = std::make_unique<Auto_operation>(name, energy, nullptr, nullptr, std::move(options));
                op->restore_timer_state(elapsed, pending != 0);
                state_.model.schedule_.add_operation(std::move(op));
            }
            continue;
        }
        const auto pos = line.find('='); if (pos == std::string::npos) continue;
        const auto key = line.substr(0, pos), value = line.substr(pos + 1);
        try {
            if (key == "name") name = value; else if (key == "type") type = value;
            else if (key == "bed") bed = std::stoi(value); else if (key == "equipment") equipment = std::stoi(value);
            else if (key == "effect") effect = std::stod(value); else if (key == "energy") energy = std::stod(value);
            else if (key == "interval") interval = std::stod(value); else if (key == "first") first = std::stod(value);
            else if (key == "priority") priority = std::stoi(value); else if (key == "elapsed") elapsed = std::stod(value);
            else if (key == "pending") pending = std::stoi(value);
        } catch (const std::invalid_argument& error) {
            qWarning() << "Пропущено повреждённое поле операции:" << key.c_str() << error.what();
        } catch (const std::out_of_range& error) {
            qWarning() << "Значение поля операции вне диапазона:" << key.c_str() << error.what();
        }
    }
    refresh_schedule_view();
}

void MainWindowCore::refresh_weather_visual() {
    if (!state_.widgets.weather_visual_label_ || !state_.model.current_weather_) return;
    const QString name = QString::fromStdString(state_.model.current_weather_->get_name()).toLower();
    QString key = "clear";
    if (name.contains("rain") || name.contains("дожд")) key = "rain";
    else if (name.contains("storm") || name.contains("гроз")) key = "storm";
    else if (name.contains("snow") || name.contains("снег")) key = "snow";
    QString path = Weather_visual_loader::image_path(QDir(state_.paths.current_save_folder_).filePath("visuals"), key);
    if (path.isEmpty()) path = Weather_visual_loader::image_path(QCoreApplication::applicationDirPath() + "/visuals", key);
    QPixmap pixmap(path);
    if (!pixmap.isNull()) {
        state_.widgets.weather_visual_label_->setPixmap(pixmap.scaled(150, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        state_.widgets.weather_visual_label_->setToolTip(QString("Погода: %1").arg(QString::fromStdString(state_.model.current_weather_->get_name())));
    } else {
        state_.widgets.weather_visual_label_->setPixmap(QPixmap());
        state_.widgets.weather_visual_label_->setText(QString("Погода: %1\n(изображение %2.jpg не найдено)")
            .arg(QString::fromStdString(state_.model.current_weather_->get_name()), key));
    }
}

void MainWindowCore::handle_exception(const std::exception& e, const QString& action_name) {
    const bool invalid_argument = dynamic_cast<const std::invalid_argument*>(&e) != nullptr;
    QMessageBox::warning(this, invalid_argument ? "Недопустимый тип аргумента" : "Ошибка операции",
        QString("Действие: %1\nПричина: %2\n\nТекущие данные не сброшены. Вы можете исправить ввод и повторить действие.")
        .arg(action_name).arg(QString::fromUtf8(e.what())));
    log(QString("ОШИБКА: %1").arg(e.what()));
    if (state_.model.sys_log_) state_.model.sys_log_->log("ИСКЛЮЧЕНИЕ: " + std::string(e.what()) + " (при " + action_name.toUtf8().toStdString() + ")");
    refresh_all_views();
}

void MainWindowCore::log(const QString& message) {
    if (state_.widgets.bottom_panel_) state_.widgets.bottom_panel_->log_message(message);
    // Изменения, сопровождаемые пользовательским событием, сразу фиксируются на диске.
    // Периодический таймер и closeEvent служат дополнительной страховкой.
    if (!state_.paths.current_save_folder_.isEmpty()) save_current_data(false);
}

void MainWindowCore::log_business_action(const QString& action, const QString& role) {
    if (!state_.model.act_log_) return;
    const QString actor_role = role.isEmpty() ? QStringLiteral("Оператор") : role;
    const QString actor_name = state_.model.current_operator_name_.isEmpty()
        ? QStringLiteral("Не указан") : state_.model.current_operator_name_;
    state_.model.act_log_->log_action(actor_role.toUtf8().toStdString(),
                         actor_name.toUtf8().toStdString(),
                         action.toUtf8().toStdString());
}
