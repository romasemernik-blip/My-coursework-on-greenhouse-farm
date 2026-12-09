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

void MainWindow::on_load_all_clicked() {
    const QString dir = QFileDialog::getExistingDirectory(
        this, "Выберите папку с исходными данными", state_.paths.current_save_folder_);
    if (dir.isEmpty()) return;

    const QString previous_directory = state_.paths.current_save_folder_;
    const QString previous_operator = state_.model.current_operator_name_;
    if (!load_source_folder(dir)) return;
    if (!select_operator_dialog(false)) {
        if (!previous_directory.isEmpty()) {
            load_source_folder(previous_directory);
            state_.model.current_operator_name_ = previous_operator;
            state_.widgets.operator_label_->setText("Текущий оператор: " + previous_operator);
        }
        QMessageBox::warning(this, "Оператор не выбран", "Переключение отменено; предыдущая теплица восстановлена.");
        return;
    }
    log("Данные повторно загружены. Оператор: " + state_.model.current_operator_name_);
    if (state_.model.sys_log_) state_.model.sys_log_->log("Повторная загрузка исходных данных: " + dir.toUtf8().toStdString());
}

void MainWindow::on_create_greenhouse_clicked() {
    QDialog details(this);
    details.setWindowTitle("Параметры новой теплицы");
    details.setMinimumWidth(420);
    auto* form = make_parent_owned<QFormLayout>(&details);
    auto* name_edit = make_parent_owned<QLineEdit>("Новая теплица", &details);
    auto make_dimension = [&details](double value, double maximum) {
        auto* spin = make_parent_owned<QDoubleSpinBox>(&details);
        spin->setRange(1.0, maximum);
        spin->setDecimals(1);
        spin->setValue(value);
        spin->setSuffix(" м");
        return spin;
    };
    auto* length_spin = make_dimension(20.0, 10000.0);
    auto* width_spin = make_dimension(10.0, 10000.0);
    auto* height_spin = make_dimension(4.0, 1000.0);
    auto* energy_spin = make_parent_owned<QDoubleSpinBox>(&details);
    energy_spin->setRange(1.0, 100000000.0);
    energy_spin->setDecimals(1);
    energy_spin->setValue(10000.0);
    energy_spin->setSuffix(" ед.");
    form->addRow("Название:", name_edit);
    form->addRow("Длина:", length_spin);
    form->addRow("Ширина:", width_spin);
    form->addRow("Высота:", height_spin);
    form->addRow("Энергетический лимит:", energy_spin);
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
    const QString parent = QFileDialog::getExistingDirectory(this, "Выберите место для новой теплицы", state_.paths.current_save_folder_);
    if (parent.isEmpty()) return;
    const QString dir = QDir(parent).filePath(name);
    if (QFileInfo::exists(dir) || !QDir().mkpath(dir)) {
        QMessageBox::warning(this, "Не удалось создать теплицу", "Каталог уже существует или недоступен."); return;
    }
    const QStringList files = {"beds.txt", "equipment.txt", "progress.txt", "schedule.txt"};
    for (const QString& file_name : files) {
        QFile target(QDir(dir).filePath(file_name));
        if (!target.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
            QMessageBox::warning(this, "Ошибка создания", "Не удалось создать файл: " + file_name); return;
        }
        target.close();
    }
    QFile greenhouse_config(QDir(dir).filePath("greenhouse.txt"));
    if (!greenhouse_config.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        QMessageBox::warning(this, "Ошибка создания", "Не удалось сохранить параметры теплицы.");
        return;
    }
    QTextStream greenhouse_out(&greenhouse_config);
    greenhouse_out << "name=" << name << "\\nlength=" << length_spin->value()
                   << "\\nwidth=" << width_spin->value() << "\\nheight=" << height_spin->value()
                   << "\\nmax_energy=" << energy_spin->value() << "\\n";
    greenhouse_config.close();
    // Кадровые данные и учётные записи хранятся отдельно от каталогов теплиц.
    if (!state_.model.greenhouse_manager_.add_greenhouse(name.toUtf8().toStdString(), dir.toUtf8().toStdString())) {
        QMessageBox::warning(this, "Ошибка", "Не удалось добавить теплицу в реестр."); return;
    }
    state_.model.greenhouse_manager_.save_manifest(state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
    log("Создана новая теплица: " + name);
    if (state_.model.sys_log_) state_.model.sys_log_->log("Создана теплица: " + dir.toUtf8().toStdString());
    QMessageBox::information(this, "Теплица создана", "Теплица добавлена в реестр хозяйства. Для работы выберите её через кнопку «Выбрать теплицу».");
}

template <typename RefreshList>
void MainWindowCore::delete_greenhouse_from_catalog(
        const QListWidget* list, RefreshList&& refresh_list) {
    const QListWidgetItem* item = list != nullptr ? list->currentItem() : nullptr;
    if (item == nullptr) {
        QMessageBox::information(this, "Каталог теплиц", "Сначала выберите теплицу.");
        return;
    }
    const std::size_t index = static_cast<std::size_t>(item->data(Qt::UserRole).toULongLong());
    const auto& entries = state_.model.greenhouse_manager_.all();
    if (index >= entries.size()) return;
    if (index == state_.model.greenhouse_manager_.active_index()) {
        QMessageBox::warning(this, "Нельзя удалить текущую теплицу", "Сначала переключитесь на другую теплицу.");
        return;
    }
    const QString name = QString::fromStdString(entries[index].name);
    const auto answer = QMessageBox::question(this, "Удалить из каталога",
        "Убрать теплицу «" + name + "» из списка переключения?\nФайлы и папка на диске останутся без изменений.",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;
    const bool removed = state_.model.greenhouse_manager_.remove_greenhouse(index);
    const bool saved = removed && state_.model.greenhouse_manager_.save_manifest(
        state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
    if (!saved) {
        QMessageBox::warning(this, "Ошибка", "Не удалось обновить каталог теплиц.");
        return;
    }
    if (state_.model.sys_log_) {
        state_.model.sys_log_->log("Теплица удалена из каталога: " + name.toUtf8().toStdString());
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
    const std::size_t index = static_cast<std::size_t>(item->data(Qt::UserRole).toULongLong());
    const auto entries = state_.model.greenhouse_manager_.all();
    if (index >= entries.size()) return;
    const QString directory = QString::fromStdString(entries[index].data_directory);
    if (directory == state_.paths.current_save_folder_) {
        dialog->accept();
        return;
    }

    const QString previous_directory = state_.paths.current_save_folder_;
    const QString previous_operator = state_.model.current_operator_name_;
    if (!load_folder(directory)) return;
    if (!select_operator(false)) {
        if (!previous_directory.isEmpty()) {
            load_folder(previous_directory);
            state_.model.current_operator_name_ = previous_operator;
            state_.widgets.operator_label_->setText("Текущий оператор: " + previous_operator);
        }
        QMessageBox::information(this, "Переключение отменено",
            "Возвращены предыдущая теплица и оператор.");
        return;
    }

    state_.model.greenhouse_manager_.set_active(index);
    state_.model.greenhouse_manager_.save_manifest(
        state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
    log("Выполнено переключение на теплицу: " + QString::fromStdString(entries[index].name));
    if (state_.model.sys_log_) {
        state_.model.sys_log_->log("Выбрана теплица: " + directory.toUtf8().toStdString());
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
        const auto& entries_now = state_.model.greenhouse_manager_.all();
        for (std::size_t i = 0; i < entries_now.size(); ++i) {
            QString label = QString::fromStdString(entries_now[i].name + " — " + entries_now[i].data_directory);
            if (i == state_.model.greenhouse_manager_.active_index()) label += " (текущая)";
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

