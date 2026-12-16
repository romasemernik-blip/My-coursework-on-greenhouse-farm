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

void MainWindow::on_load_all_clicked() {
    const QString dir = QFileDialog::getExistingDirectory(
        this, "Выберите папку с исходными данными", state().paths.current_save_folder_);
    if (dir.isEmpty()) return;

    const QString previous_directory = state().paths.current_save_folder_;
    const QString previous_operator = state().model.current_operator_name_;
    if (!load_source_folder(dir)) return;
    if (!select_operator_dialog(false)) {
        if (!previous_directory.isEmpty()) {
            load_source_folder(previous_directory);
            state().model.current_operator_name_ = previous_operator;
            state().widgets.operator_label_->setText("Текущий оператор: " + previous_operator);
        }
        QMessageBox::warning(this, "Оператор не выбран", "Переключение отменено; предыдущая теплица восстановлена.");
        return;
    }
    log("Данные повторно загружены. Оператор: " + state().model.current_operator_name_);
    if (state().model.sys_log_) state().model.sys_log_->log("Повторная загрузка исходных данных: " + dir.toUtf8().toStdString());
}

void MainWindow::on_create_greenhouse_clicked() {
    QDialog details(this);
    details.setWindowTitle("Параметры новой теплицы");
    details.setMinimumWidth(500);
    details.setStyleSheet("QDialog { background: #f5f9f5; } QLabel { color: #304b37; } QDoubleSpinBox, QLineEdit { min-height: 34px; padding: 5px 9px; border: 1px solid #cbd9ce; border-radius: 7px; background: white; } QDialogButtonBox QPushButton { min-width: 100px; min-height: 36px; border-radius: 8px; background: #e7f0e8; font-weight: 600; }");
    auto* form = make_parent_owned<QFormLayout>(&details);
    form->setContentsMargins(22, 22, 22, 18);
    form->setHorizontalSpacing(18);
    form->setVerticalSpacing(12);
    auto* name_edit = make_parent_owned<QLineEdit>("Новая теплица", &details);
    auto make_dimension = [&details](double value, double minimum, double maximum) {
        auto* spin = make_parent_owned<QDoubleSpinBox>(&details);
        spin->setRange(minimum, maximum);
        spin->setDecimals(1);
        spin->setValue(value);
        spin->setSuffix(" м");
        return spin;
    };
    auto* length_spin = make_dimension(20.0, 5.0, 50.0);
    auto* width_spin = make_dimension(10.0, 5.0, 30.0);
    auto* height_spin = make_dimension(4.0, 2.0, 8.0);
    auto* energy_spin = make_parent_owned<QDoubleSpinBox>(&details);
    energy_spin->setRange(100.0, 1000000.0);
    energy_spin->setDecimals(1);
    energy_spin->setValue(10000.0);
    energy_spin->setSuffix(" ед.");
    form->addRow("Название:", name_edit);
    form->addRow("Длина:", length_spin);
    form->addRow("Ширина:", width_spin);
    form->addRow("Высота:", height_spin);
    form->addRow("Энергетический лимит (100–1 000 000 ед.):", energy_spin);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &details);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &details, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &details, &QDialog::reject);
    if (details.exec() != QDialog::Accepted) return;
    const QString name = name_edit->text().trimmed();
    if (name.isEmpty() || !QRegularExpression("^[А-Яа-яЁё0-9\\s-]+$").match(name).hasMatch()) {
        QMessageBox::warning(this, "Недопустимое название", "Введите название из русских букв, цифр, пробелов или дефиса.");
        return;
    }
    const QString parent = QFileDialog::getExistingDirectory(
        this, "Выберите папку для сохранения новой теплицы", state().paths.current_save_folder_);
    if (parent.isEmpty()) return;
    const QString greenhouse_id = QString("greenhouse_%1").arg(QDateTime::currentMSecsSinceEpoch());
    const QString dir = QDir(parent).filePath(greenhouse_id);
    if (QFileInfo::exists(dir) || !QDir().mkpath(dir)) {
        QMessageBox::warning(this, "Не удалось создать теплицу", "Каталог уже существует или недоступен.");
        return;
    }
    if (!write_empty_greenhouse_files(dir, name, length_spin->value(), width_spin->value(),
                                      height_spin->value(), energy_spin->value())) {
        QDir(dir).removeRecursively();
        QMessageBox::warning(this, "Ошибка создания", "Не удалось корректно создать полный набор пустых файлов новой теплицы.");
        return;
    }
    const QString active_auth = QDir(state().paths.farm_data_directory_).filePath("auth.txt");
    const std::string current_operator = state().model.current_operator_name_.toUtf8().toStdString();
    try {
        Collection<std::unique_ptr<Human>> owner_record;
        if (!current_operator.empty() && QFileInfo::exists(state().paths.farm_humans_path_)) {
            auto existing_people = Human_loader::load(state().paths.farm_humans_path_.toUtf8().toStdString());
            for (auto& person : existing_people) {
                if (person && person->get_full_name() == current_operator)
                    owner_record.push_back(std::move(person));
            }
        }
        if (owner_record.size() != 1 || !QFileInfo::exists(active_auth) ||
            !QFile::copy(active_auth, QDir(dir).filePath("auth.txt"))) {
            QDir(dir).removeRecursively();
            QMessageBox::warning(this, "Ошибка создания", "Не удалось подготовить отдельную учётную запись владельца новой теплицы.");
            return;
        }
        Human_loader::save(QDir(dir).filePath("humans.txt").toUtf8().toStdString(), owner_record);
    } catch (const Greenhouse_exception& error) {
        QDir(dir).removeRecursively();
        QMessageBox::warning(this, "Ошибка создания", QString::fromUtf8(error.what()));
        return;
    }
    if (!state().model.greenhouse_manager_.add_greenhouse(name.toUtf8().toStdString(), dir.toUtf8().toStdString())) {
        QDir(dir).removeRecursively();
        QMessageBox::warning(this, "Ошибка", "Не удалось добавить теплицу в реестр.");
        return;
    }
    if (const auto new_greenhouse_index = state().model.greenhouse_manager_.all().size() - 1;
        current_operator.empty() ||
        !state().model.greenhouse_manager_.assign_owner(new_greenhouse_index, current_operator)) {
        QMessageBox::warning(this, "Ошибка назначения владельца", "Не удалось закрепить новую теплицу за текущим оператором.");
        return;
    }
    if (!state().model.greenhouse_manager_.save_manifest(state().paths.greenhouse_registry_path_.toUtf8().toStdString())) {
        QMessageBox::warning(this, "Ошибка сохранения каталога", "Файлы теплицы созданы, но каталог теплиц не удалось сохранить. Проверьте права доступа к системной папке.");
        return;
    }
    log("Создана пустая теплица: " + name);
    if (state().model.sys_log_) state().model.sys_log_->log("Создана пустая теплица: " + dir.toUtf8().toStdString());
    QMessageBox::information(this, "Теплица создана",
        "Создана пустая теплица без грядок, растений, оборудования и запасов.\nПапка сохранения:\n" + dir +
        "\n\nЧтобы начать работу с ней, выберите её в каталоге теплиц.");
}

template <typename RefreshList>
void MainWindowCore::delete_greenhouse_from_catalog(
        const QListWidget* list, RefreshList&& refresh_list) {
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

template <typename LoadFolder, typename SelectOperator>
void MainWindowCore::select_greenhouse_from_catalog(
        const QListWidget* list, QDialog* dialog,
        LoadFolder&& load_folder, SelectOperator&& select_operator) {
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

void MainWindow::on_switch_greenhouse_clicked() {
    QDialog dialog(this);
    dialog.setWindowTitle("Каталог теплиц");
    dialog.resize(760, 420);
    auto* layout = make_parent_owned<QVBoxLayout>(&dialog);
    layout->addWidget(make_parent_owned<QLabel>("Выберите теплицу для работы. Удаление убирает её из каталога, но не стирает файлы с диска.", &dialog));
    auto* list = make_parent_owned<QListWidget>(&dialog);
    layout->addWidget(list);
    auto refresh_list = [this, list]() {
        list->clear();
        const auto& entries_now = state().model.greenhouse_manager_.all();
        for (std::size_t i = 0; i < entries_now.size(); ++i) {
            QString label = QString::fromStdString(entries_now[i].name + " — " + entries_now[i].data_directory);
            if (!entries_now[i].owner_operator.empty())
                label += "\nЗакреплена за: " + QString::fromStdString(entries_now[i].owner_operator);
            else label += "\nВладелец ещё не назначен";
            if (i == state().model.greenhouse_manager_.active_index()) label += " (текущая)";
            auto* item = make_parent_owned<QListWidgetItem>(label, list);
            item->setData(Qt::UserRole, static_cast<qulonglong>(i));
        }
    };
    refresh_list();
    auto* buttons = make_parent_owned<QHBoxLayout>();
    auto* select_button = make_parent_owned<QPushButton>("Переключиться", &dialog);
    auto* delete_button = make_parent_owned<QPushButton>("Удалить из каталога", &dialog);
    auto* close_button = make_parent_owned<QPushButton>("Закрыть", &dialog);
    buttons->addWidget(select_button);
    buttons->addWidget(delete_button);
    buttons->addStretch();
    buttons->addWidget(close_button);
    layout->addLayout(buttons);

    connect(close_button, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(delete_button, &QPushButton::clicked, &dialog, [this, list, refresh_list]() {
        delete_greenhouse_from_catalog(list, refresh_list);
    });
    connect(select_button, &QPushButton::clicked, &dialog, [this, list, &dialog]() {
        select_greenhouse_from_catalog(list, &dialog,
            [this](const QString& directory) { return load_source_folder(directory); },
            [this](bool is_startup) { return select_operator_dialog(is_startup); });
    });
    dialog.exec();
}

