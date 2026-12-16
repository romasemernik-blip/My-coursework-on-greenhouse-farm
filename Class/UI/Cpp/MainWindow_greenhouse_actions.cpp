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
#include <QSaveFile>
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
bool write_empty_greenhouse_files(const QString& directory, const QString& name,
                                  double length, double width, double height, double energy) {
    const auto write_file = [&directory](const QString& file_name, const QByteArray& data) {
        if (QSaveFile file(QDir(directory).filePath(file_name));
            !file.open(QIODevice::WriteOnly | QIODevice::Text) ||
            file.write(data) != data.size() || !file.commit()) {
            file.cancelWriting();
            return false;
        }
        return true;
    };
    const QString progress = QString(
        "[TIME]\ntotal_hours=0\nspeed=1\n\n[GREENHOUSE]\nname=%1\nlength=%2\nwidth=%3\nheight=%4\nmax_energy=%5\ncurrent_energy=%5\n\n[STORAGE]\ncapacity=500\n")
        .arg(name).arg(length, 0, 'f', 1).arg(width, 0, 'f', 1)
        .arg(height, 0, 'f', 1).arg(energy, 0, 'f', 1);
    const QString config = QString("name=%1\nlength=%2\nwidth=%3\nheight=%4\nmax_energy=%5\n")
        .arg(name).arg(length, 0, 'f', 1).arg(width, 0, 'f', 1)
        .arg(height, 0, 'f', 1).arg(energy, 0, 'f', 1);
    return write_file("beds.txt", QByteArray{}) &&
        write_file("equipment.txt", QByteArray{}) &&
        write_file("progress.txt", progress.toUtf8()) &&
        write_file("schedule.txt", "GREENHOUSE_SCHEDULE_V1\n") &&
        write_file("greenhouse.txt", config.toUtf8()) &&
        write_file("farm_state.txt", "capacity=500\ntotal_hours=0\nspeed=1\nwarehouse_count=0\norder_count=0\n");
}
}





void MainWindowCore::delete_greenhouse_from_catalog(
        const QListWidget* list, const std::function<void()>& refresh_list) {
    const QListWidgetItem* item = list != nullptr ? list->currentItem() : nullptr;
    if (item == nullptr) {
        QMessageBox::information(this, "Каталог теплиц", "Сначала выберите теплицу.");
        return;
    }
    const auto index = static_cast<std::size_t>(item->data(Qt::UserRole).toULongLong());
    const auto& entries = state().model.greenhouse_manager_.all();
    if (index >= entries.size()) return;
    if (index == state().model.greenhouse_manager_.active_index()) {
        QMessageBox::warning(this, "Нельзя удалить текущую теплицу", "Сначала переключитесь на другую теплицу.");
        return;
    }
    const QString name = QString::fromStdString(entries[index].name);
    if (const auto answer = QMessageBox::question(this, "Удалить из каталога",
            "Убрать теплицу «" + name + "» из списка переключения?\nФайлы и папка на диске останутся без изменений.",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        answer != QMessageBox::Yes) {
        return;
    }
    const bool removed = state().model.greenhouse_manager_.remove_greenhouse(index);
    if (const bool saved = removed && state().model.greenhouse_manager_.save_manifest(
            state().paths.greenhouse_registry_path_.toUtf8().toStdString());
        !saved) {
        QMessageBox::warning(this, "Ошибка", "Не удалось обновить каталог теплиц.");
        return;
    }
    if (state().model.sys_log_) {
        state().model.sys_log_->log("Теплица удалена из каталога: " + name.toUtf8().toStdString());
    }
    log("Теплица удалена из каталога: " + name);
    refresh_list();
}

void MainWindowCore::select_greenhouse_from_catalog(
        const QListWidget* list, QDialog* dialog,
        const std::function<bool(const QString&)>& load_folder,
        const std::function<bool(bool)>& select_operator) {
    const QListWidgetItem* item = list != nullptr ? list->currentItem() : nullptr;
    if (item == nullptr) {
        QMessageBox::information(this, "Каталог теплиц", "Сначала выберите теплицу.");
        return;
    }
    const auto index = static_cast<std::size_t>(item->data(Qt::UserRole).toULongLong());
    const auto entries = state().model.greenhouse_manager_.all();
    if (index >= entries.size()) return;
    const QString directory = QString::fromStdString(entries[index].data_directory);
    if (directory == state().paths.current_save_folder_) {
        dialog->accept();
        return;
    }

    const QString previous_directory = state().paths.current_save_folder_;
    const QString previous_operator = state().model.current_operator_name_;
    const std::size_t previous_active = state().model.greenhouse_manager_.active_index();
    if (!load_folder(directory)) return;
    // Важно: проверка владельца при авторизации должна выполняться для
    // выбранной целевой теплицы, а не для ранее активной записи каталога.
    state().model.greenhouse_manager_.set_active(index);
    if (!select_operator(false)) {
        if (!previous_directory.isEmpty()) {
            load_folder(previous_directory);
            if (previous_active < state().model.greenhouse_manager_.all().size())
                state().model.greenhouse_manager_.set_active(previous_active);
            state().model.current_operator_name_ = previous_operator;
            state().widgets.operator_label_->setText("Текущий оператор: " + previous_operator);
        }
        QMessageBox::information(this, "Переключение отменено",
            "Возвращены предыдущая теплица и оператор.");
        return;
    }

    state().model.greenhouse_manager_.set_active(index);
    if (!state().model.greenhouse_manager_.save_manifest(
            state().paths.greenhouse_registry_path_.toUtf8().toStdString())) {
        QMessageBox::warning(this, "Ошибка сохранения каталога", "Теплица открыта, но не удалось сохранить выбор активной теплицы.");
    }
    log("Выполнено переключение на теплицу: " + QString::fromStdString(entries[index].name));
    if (state().model.sys_log_) {
        state().model.sys_log_->log("Выбрана теплица: " + directory.toUtf8().toStdString());
    }
    dialog->accept();
}



