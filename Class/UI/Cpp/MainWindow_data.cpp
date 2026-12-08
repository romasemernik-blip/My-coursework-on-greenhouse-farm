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

void MainWindowCore::save_current_data(bool show_message) {
    if (state_.paths.current_save_folder_.isEmpty() || !state_.model.greenhouse_) return;
    try {
        state_.model.file_manager_.save_all(state_.paths.current_save_folder_.toUtf8().toStdString(), *state_.model.greenhouse_, state_.model.storage_, state_.model.time_manager_);
        Human_loader::save(state_.paths.farm_humans_path_.toUtf8().toStdString(), state_.model.humans_);
        save_farm_shared_state();
        save_schedule_data();
        if (state_.model.sys_log_) state_.model.sys_log_->log("Автоматическое сохранение: " + state_.paths.current_save_folder_.toUtf8().toStdString());
        if (show_message) log("Изменения автоматически сохранены.");
    } catch (const Greenhouse_exception& e) {
        if (state_.model.sys_log_) state_.model.sys_log_->log(std::string("ОШИБКА АВТОСОХРАНЕНИЯ: ") + e.what());
        if (state_.widgets.bottom_panel_) state_.widgets.bottom_panel_->log_message(QString("Ошибка автосохранения: %1").arg(e.what()));
        QMessageBox::warning(this, "Ошибка автосохранения", QString::fromUtf8(e.what()));
    } catch (const std::filesystem::filesystem_error& error) {
        if (state_.model.sys_log_) state_.model.sys_log_->log(std::string("ОШИБКА ФАЙЛОВОЙ СИСТЕМЫ: ") + error.what());
        if (state_.widgets.bottom_panel_) state_.widgets.bottom_panel_->log_message(QString("Ошибка пути автосохранения: %1").arg(error.what()));
    }
}

void MainWindowCore::load_farm_shared_state() {
    QFile file(state_.paths.farm_state_path_);
    if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    QTextStream in(&file);
    QString line;
    double capacity = state_.model.storage_.get_capacity();
    double total_hours = state_.model.time_manager_.get_total_hours();
    double speed = state_.model.time_manager_.get_speed_multiplier();
    QMap<QString, double> items;
    while (!in.atEnd()) {
        line = in.readLine();
        const int pos = line.indexOf('='); if (pos < 0) continue;
        const QString key = line.left(pos).trimmed(); const QString value = line.mid(pos + 1).trimmed();
        bool ok = false; const double number = value.toDouble(&ok); if (!ok) continue;
        if (key == "capacity") capacity = number;
        else if (key == "total_hours") total_hours = number;
        else if (key == "speed") speed = number;
        else if (key.startsWith("item_")) items.insert(key.mid(5), number);
    }
    file.close();
    state_.model.storage_.clear(); state_.model.storage_.set_capacity(capacity);
    for (auto it = items.cbegin(); it != items.cend(); ++it) if (it.value() > 0.0) state_.model.storage_.add(it.key().toUtf8().toStdString(), it.value());
    state_.model.time_manager_.set_total_hours(total_hours); state_.model.time_manager_.set_speed_multiplier(speed);
}

void MainWindowCore::save_farm_shared_state() const {
    QFile file(state_.paths.farm_state_path_);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
        throw File_open_exception(state_.paths.farm_state_path_.toUtf8().toStdString(), "writing");
    QTextStream out(&file);
    out << "capacity=" << state_.model.storage_.get_capacity() << "\n";
    out << "total_hours=" << state_.model.time_manager_.get_total_hours() << "\n";
    out << "speed=" << state_.model.time_manager_.get_speed_multiplier() << "\n";
    for (const auto& [crop_name, amount] : state_.model.storage_.get_contents()) {
        out << "item_" << QString::fromStdString(crop_name) << "=" << amount << "\n";
    }
}

void MainWindow::on_export_storage_clicked() {
    try {
        QString file = QFileDialog::getSaveFileName(this, "Экспорт", "storage.txt", "Text (*.txt)");
        if (!file.isEmpty()) {
            Storage_loader::save_to_file(file.toUtf8().toStdString(), state_.model.storage_);
            state_.model.storage_.clear();
            refresh_storage_view();
            save_current_data(false);
            log("Склад экспортирован. Запасы перенесены в файл, внутриигровой склад очищен.");
            log_business_action("Экспортированы запасы склада; остатки текущего склада очищены", "Оператор");
            if (state_.model.sys_log_) state_.model.sys_log_->log("Экспорт склада в файл: " + file.toUtf8().toStdString());
        }
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Экспорт склада");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Экспорт склада: ошибка пути");
    }
}

void MainWindowCore::schedule_auto_save() {
    if (state_.paths.current_save_folder_.isEmpty()) return;
    QTimer::singleShot(350, this, [this]() { save_current_data(false); });
}

