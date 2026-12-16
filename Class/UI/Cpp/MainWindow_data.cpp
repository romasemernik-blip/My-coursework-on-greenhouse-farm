#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/MainWindow.h"
#include "Class/UI/Header/MainWindow_runtime_support.h"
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
#include <QByteArray>
#include <QListWidget>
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
#include <set>
#include <vector>

namespace {
bool verify_saved_file(const QString& path, const QList<QByteArray>& required_tokens, QString* error) {
    if (const QFileInfo info(path);
        !info.exists() || !info.isFile() || !info.isReadable() || info.size() < 0) {
        if (error) *error = "Файл после сохранения отсутствует или недоступен: " + path;
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = "Не удалось повторно открыть файл после сохранения: " + path + ". " + file.errorString();
        return false;
    }
    const QByteArray bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        if (error) *error = "Ошибка контрольного чтения файла: " + path + ". " + file.errorString();
        return false;
    }
    for (const QByteArray& token : required_tokens) {
        if (!bytes.contains(token)) {
            if (error) *error = "Контрольная проверка не найдена в файле " + path + ": " + QString::fromLatin1(token);
            return false;
        }
    }
    return true;
}

void verify_current_save_set(const MainWindowState& state) {
    const QString folder = state.paths.current_save_folder_;
    QString error;
    const QList<QPair<QString, QList<QByteArray>>> checks = {
        {QDir(folder).filePath("progress.txt"), {"[TIME]", "[GREENHOUSE]", "[STORAGE]", "capacity="}},
        {QDir(folder).filePath("beds.txt"), {}},
        {QDir(folder).filePath("equipment.txt"), {}},
        {QDir(folder).filePath("schedule.txt"), {"GREENHOUSE_SCHEDULE_V1"}},
        {state.paths.farm_humans_path_, {"[HUMAN]", "[/HUMAN]"}},
        {state.paths.farm_state_path_, {"capacity=", "total_hours=", "speed="}}
    };
    for (const auto& [file_path, required_tokens] : checks) {
        if (!verify_saved_file(file_path, required_tokens, &error)) {
            throw File_open_exception(file_path.toUtf8().toStdString(), error.toUtf8().toStdString());
        }
    }
    const QString auth_path = QDir(state.paths.farm_data_directory_).filePath("auth.txt");
    if (const QFileInfo auth_info(auth_path);
        !auth_info.exists() || !auth_info.isFile() || !auth_info.isReadable() || auth_info.size() == 0)
        throw File_open_exception(auth_path.toUtf8().toStdString(), "authorization file is missing, empty, or unreadable");

    Greenhouse_manager registry_check;
    if (!registry_check.load_manifest(state.paths.greenhouse_registry_path_.toUtf8().toStdString()))
        throw File_open_exception(state.paths.greenhouse_registry_path_.toUtf8().toStdString(), "greenhouse registry failed integrity validation");
    const std::string active_path = state.paths.current_save_folder_.toUtf8().toStdString();
    const bool registered = std::any_of(registry_check.all().begin(), registry_check.all().end(),
        [&active_path](const Greenhouse_entry& entry) { return entry.data_directory == active_path; });
    const Greenhouse_entry* active_entry = registry_check.active();
    if (!registered || active_entry == nullptr || active_entry->data_directory != active_path)
        throw File_open_exception(state.paths.greenhouse_registry_path_.toUtf8().toStdString(), "current greenhouse is missing from registry or is not the active entry");
}
}

namespace {
template <typename SaveSharedState, typename SaveSchedule>
void persist_current_data(const MainWindowState& state,
                          SaveSharedState&& save_shared_state,
                          SaveSchedule&& save_schedule) {
    const QString& folder = state.paths.current_save_folder_;
    if (const QFileInfo directory_info(folder);
        !directory_info.exists() || !directory_info.isDir() || !directory_info.isWritable()) {
        throw File_open_exception(folder.toUtf8().toStdString(), "save directory is missing or not writable");
    }
    state.model.file_manager_.save_all(folder.toUtf8().toStdString(), *state.model.greenhouse_,
        state.model.storage_, state.model.time_manager_);
    Human_loader::save(state.paths.farm_humans_path_.toUtf8().toStdString(), state.model.humans_);
    save_shared_state();
    save_schedule();
    verify_current_save_set(state);
}

void report_save_error(QWidget* parent, const MainWindowState& state, const QString& message,
                       const QString& log_message, const QString& panel_message,
                       bool show_message, const QString& dialog_title) {
    if (state.model.sys_log_) state.model.sys_log_->log(log_message.toUtf8().toStdString());
    if (state.widgets.bottom_panel_) state.widgets.bottom_panel_->log_message(panel_message);
    if (show_message) QMessageBox::warning(parent, dialog_title, message);
}
}

void MainWindowCore::save_current_data(bool show_message) {
    if (state().paths.current_save_folder_.isEmpty() || !state().model.greenhouse_) return;
    try {
        persist_current_data(state(), [this]() { save_farm_shared_state(); },
            [this]() { save_schedule_data(); });
        if (state().model.sys_log_) state().model.sys_log_->log(
            "Автоматическое сохранение и контрольная проверка файлов: " +
            state().paths.current_save_folder_.toUtf8().toStdString());
        if (show_message && state().widgets.bottom_panel_)
            state().widgets.bottom_panel_->log_message(
                "Изменения сохранены, все обязательные файлы прошли контрольную проверку.");
    } catch (const Greenhouse_exception& error) {
        report_save_error(this, state(), QString::fromUtf8(error.what()),
            QString("ОШИБКА АВТОСОХРАНЕНИЯ: %1").arg(QString::fromUtf8(error.what())),
            QString("Ошибка автосохранения: %1").arg(QString::fromUtf8(error.what())),
            show_message, "Ошибка автосохранения");
    } catch (const std::filesystem::filesystem_error& error) {
        report_save_error(this, state(), QString::fromUtf8(error.what()),
            QString("ОШИБКА ФАЙЛОВОЙ СИСТЕМЫ: %1").arg(QString::fromUtf8(error.what())),
            QString("Ошибка пути автосохранения: %1").arg(QString::fromUtf8(error.what())),
            show_message, "Ошибка пути сохранения");
    } catch (const std::invalid_argument& error) {
        report_save_error(this, state(), QString::fromUtf8(error.what()),
            QString("НЕКОРРЕКТНЫЕ ДАННЫЕ АВТОСОХРАНЕНИЯ: %1").arg(QString::fromUtf8(error.what())),
            QString("Некорректные данные автосохранения: %1").arg(QString::fromUtf8(error.what())),
            show_message, "Некорректные данные сохранения");
    } catch (const std::out_of_range& error) {
        report_save_error(this, state(), QString::fromUtf8(error.what()),
            QString("ЧИСЛОВОЕ ЗНАЧЕНИЕ ВНЕ ДИАПАЗОНА: %1").arg(QString::fromUtf8(error.what())),
            QString("Числовое значение вне диапазона: %1").arg(QString::fromUtf8(error.what())),
            show_message, "Ошибка диапазона сохранения");
    }
}

namespace {
void reset_additional_warehouse_tabs(MainWindowState& state);
void load_primary_storage(MainWindowState& state, const QMap<QString, QString>& values);
void load_additional_warehouses(MainWindowState& state, const QMap<QString, QString>& values);
void load_procurement_orders(MainWindowState& state, const QMap<QString, QString>& values);
}

void MainWindowCore::load_farm_shared_state() {
    state().model.additional_warehouses_.clear();
    reset_additional_warehouse_tabs(state());

    QFile file(state().paths.farm_state_path_);
    if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) return;

    QMap<QString, QString> values;
    QTextStream input(&file);
    while (!input.atEnd()) {
        const QString line = input.readLine();
        const int separator = line.indexOf('=');
        if (separator < 0) continue;
        values.insert(line.left(separator).trimmed(), line.mid(separator + 1).trimmed());
    }
    file.close();

    load_primary_storage(state(), values);
    load_additional_warehouses(state(), values);
    load_procurement_orders(state(), values);
}

namespace {
void reset_additional_warehouse_tabs(MainWindowState& state) {
    if (!state.widgets.warehouses_tabs_) return;
    while (state.widgets.warehouses_tabs_->count() > 1) {
        QWidget* page = state.widgets.warehouses_tabs_->widget(1);
        state.widgets.warehouses_tabs_->removeTab(1);
        page->deleteLater();
    }
}

void load_primary_storage(MainWindowState& state, const QMap<QString, QString>& values) {
    bool value_ok = false;
    const double capacity = values.value("capacity", QString::number(state.model.storage_.get_capacity())).toDouble(&value_ok);
    const bool capacity_valid = value_ok && std::isfinite(capacity) && capacity >= 1.0 && capacity <= 1000000.0;
    state.model.storage_.clear();
    state.model.storage_.set_capacity(capacity_valid ? capacity : 500.0);

    if (const double total_hours = values.value("total_hours").toDouble(&value_ok);
        value_ok && std::isfinite(total_hours) && total_hours >= 0.0 && total_hours <= 1.0e12) {
        state.model.time_manager_.set_total_hours(total_hours);
    }
    if (const double speed = values.value("speed").toDouble(&value_ok);
        value_ok && std::isfinite(speed) && speed >= 0.1 && speed <= 100.0) {
        state.model.time_manager_.set_speed_multiplier(speed);
    }

    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        if (!it.key().startsWith("item_")) continue;
        bool amount_ok = false;
        const double amount = it.value().toDouble(&amount_ok);
        if (amount_ok && std::isfinite(amount) && amount > 0.0 && amount <= 1000000.0 &&
            amount <= state.model.storage_.get_free_space()) {
            state.model.storage_.add(it.key().mid(5).toUtf8().toStdString(), amount);
        }
    }
}

void build_additional_warehouse_tab(MainWindowState& state, MainWindowWarehouse& warehouse) {
    if (!state.widgets.warehouses_tabs_) return;
    auto* page = make_parent_owned<QWidget>(state.widgets.warehouses_tabs_);
    auto* layout = make_parent_owned<QVBoxLayout>(page);
    warehouse.capacity_label = make_parent_owned<QLabel>(page);
    warehouse.list = make_parent_owned<QListWidget>(page);
    auto* filter = make_parent_owned<QLineEdit>(page);
    filter->setPlaceholderText("Поиск ресурса на этом складе…");
    layout->addWidget(warehouse.capacity_label);
    layout->addWidget(filter);
    layout->addWidget(warehouse.list, 1);
    QObject::connect(filter, &QLineEdit::textChanged, page, [list = warehouse.list](const QString& value) {
        const QString query = value.trimmed();
        for (int row = 0; row < list->count(); ++row) {
            if (QListWidgetItem* item = list->item(row)) {
                item->setHidden(!item->text().contains(query, Qt::CaseInsensitive));
            }
        }
    });
    state.widgets.warehouses_tabs_->addTab(page, warehouse.name);
}

void load_additional_warehouses(MainWindowState& state, const QMap<QString, QString>& values) {
    bool count_ok = false;
    const int warehouse_count = values.value("warehouse_count", "0").toInt(&count_ok);
    if (!count_ok || warehouse_count < 0 || warehouse_count > 20) return;

    for (int index = 0; index < warehouse_count; ++index) {
        const QString prefix = QString("warehouse_%1_").arg(index);
        const QString name = QString::fromUtf8(QByteArray::fromBase64(values.value(prefix + "name").toUtf8())).trimmed();
        bool capacity_ok = false;
        const double capacity = values.value(prefix + "capacity").toDouble(&capacity_ok);
        if (name.isEmpty() || !capacity_ok || !std::isfinite(capacity) || capacity < 1.0 || capacity > 1000000.0) continue;

        MainWindowWarehouse warehouse;
        warehouse.name = name;
        warehouse.storage = Storage(capacity);
        const QString item_prefix = prefix + "item_";
        for (auto it = values.cbegin(); it != values.cend(); ++it) {
            if (!it.key().startsWith(item_prefix)) continue;
            bool amount_ok = false;
            const double amount = it.value().toDouble(&amount_ok);
            if (amount_ok && std::isfinite(amount) && amount > 0.0 && amount <= warehouse.storage.get_free_space()) {
                warehouse.storage.add(it.key().mid(item_prefix.size()).toUtf8().toStdString(), amount);
            }
        }
        build_additional_warehouse_tab(state, warehouse);
        state.model.additional_warehouses_.push_back(std::move(warehouse));
    }
}

void load_procurement_orders(MainWindowState& state, const QMap<QString, QString>& values) {
    state.runtime.procurement_orders_.clear();
    bool count_ok = false;
    const int order_count = values.value("order_count", "0").toInt(&count_ok);
    if (!count_ok || order_count <= 0 || order_count > 20) return;

    const QStringList allowed_resources = {"Удобрение", "Концентрат для дозатора", "Вода", "Раствор pH", "Запчасти"};
    for (int index = 0; index < order_count; ++index) {
        const QString prefix = QString("order_%1_").arg(index);
        MainWindowProcurementOrder order;
        order.resource = values.value(prefix + "resource").toUtf8().toStdString();
        order.agronomist = values.value(prefix + "agronomist").toUtf8().toStdString();
        order.destination_warehouse = QString::fromUtf8(QByteArray::fromBase64(values.value(prefix + "warehouse").toUtf8())).toUtf8().toStdString();
        if (order.destination_warehouse.empty()) order.destination_warehouse = "Основной склад";

        bool amount_ok = false;
        bool hours_ok = false;
        order.amount = values.value(prefix + "amount").toDouble(&amount_ok);
        order.remaining_hours = values.value(prefix + "hours").toDouble(&hours_ok);
        order.waiting_for_space = values.value(prefix + "waiting") == "1";
        order.wait_message_logged = order.waiting_for_space;
        const bool resource_allowed = allowed_resources.contains(QString::fromStdString(order.resource));
        const bool agronomist_exists = std::any_of(state.model.humans_.begin(), state.model.humans_.end(),
            [&order](const std::unique_ptr<Human>& person) {
                return person && person->get_role() == "Agronomist" && person->get_full_name() == order.agronomist;
            });
        const bool agronomist_busy = std::any_of(state.runtime.procurement_orders_.begin(),
            state.runtime.procurement_orders_.end(), [&order](const MainWindowProcurementOrder& active) {
                return active.agronomist == order.agronomist;
            });
        const bool valid_amount = amount_ok && std::isfinite(order.amount) && order.amount > 0.0 && order.amount <= 5000.0;
        const bool valid_duration = hours_ok && std::isfinite(order.remaining_hours) &&
                                    order.remaining_hours >= 0.0 && order.remaining_hours <= 1000000.0;
        if (resource_allowed && agronomist_exists && !agronomist_busy && valid_amount && valid_duration) {
            state.runtime.procurement_orders_.push_back(std::move(order));
        }
    }
}

}

void MainWindowCore::save_farm_shared_state() const {
    QSaveFile file(state().paths.farm_state_path_);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw File_open_exception(state().paths.farm_state_path_.toUtf8().toStdString(), "writing");
    QTextStream out(&file);
    out << "capacity=" << state().model.storage_.get_capacity() << "\n";
    out << "total_hours=" << state().model.time_manager_.get_total_hours() << "\n";
    out << "speed=" << state().model.time_manager_.get_speed_multiplier() << "\n";
    for (const auto& [crop_name, amount] : state().model.storage_.get_contents())
        out << "item_" << QString::fromStdString(crop_name) << "=" << amount << "\n";
    out << "warehouse_count=" << state().model.additional_warehouses_.size() << "\n";
    for (std::size_t wi = 0; wi < state().model.additional_warehouses_.size(); ++wi) {
        const auto& warehouse = state().model.additional_warehouses_[wi];
        const QString prefix = QString("warehouse_%1_").arg(wi);
        out << prefix << "name=" << QString::fromLatin1(warehouse.name.toUtf8().toBase64()) << "\n";
        out << prefix << "capacity=" << warehouse.storage.get_capacity() << "\n";
        for (const auto& [resource, amount] : warehouse.storage.get_contents())
            out << prefix << "item_" << QString::fromStdString(resource) << "=" << amount << "\n";
    }
    out << "order_count=" << state().runtime.procurement_orders_.size() << "\n";
    for (std::size_t i = 0; i < state().runtime.procurement_orders_.size(); ++i) {
        const auto& order = state().runtime.procurement_orders_[i];
        const QString prefix = QString("order_%1_").arg(i);
        out << prefix << "resource=" << QString::fromStdString(order.resource) << "\n";
        out << prefix << "agronomist=" << QString::fromStdString(order.agronomist) << "\n";
        out << prefix << "warehouse=" << QString::fromLatin1(QString::fromStdString(order.destination_warehouse).toUtf8().toBase64()) << "\n";
        out << prefix << "amount=" << order.amount << "\n";
        out << prefix << "hours=" << order.remaining_hours << "\n";
        out << prefix << "waiting=" << (order.waiting_for_space ? 1 : 0) << "\n";
    }
    out.flush();
    if (!file.commit())
        throw File_open_exception(state().paths.farm_state_path_.toUtf8().toStdString(), "committing");
}

void MainWindow::on_export_storage_clicked() {
    try {
        if (const bool crops_only = sender() && sender()->objectName() == "btn_export_crops";
            crops_only) {
            static const std::set<std::string, std::less<>> resources = {
                "Удобрение", "Удобрение для растений", "Концентрат для дозатора",
                "Вода", "Вода для систем полива", "Раствор pH", "Запчасти",
                "Семена", "Топливо", "Электроэнергия"
            };
            Storage crops(state().model.storage_.get_capacity());
            std::vector<std::pair<std::string, double>> exported;
            for (const auto& [name, amount] : state().model.storage_.get_contents()) {
                if (resources.count(name) == 0) {
                    crops.add(name, amount);
                    exported.emplace_back(name, amount);
                }
            }
            if (exported.empty()) {
                QMessageBox::information(this, "Экспорт культур", "На складе нет собранных культур для выгрузки.");
                return;
            }
            const QString file = QFileDialog::getSaveFileName(this, "Выгрузить культуры", "crops_export.txt", "Text (*.txt)");
            if (file.isEmpty()) return;
            Storage_loader::save_to_file(file.toUtf8().toStdString(), crops);
            for (const auto& [name, amount] : exported) state().model.storage_.remove(name, amount);
            refresh_storage_view();
            save_current_data(false);
            log(QString("Выгружено культурных запасов: %1 позиций.").arg(exported.size()));
            log_business_action(QString("Выгружены только культуры: %1 товарных позиций").arg(exported.size()), "Оператор");
            if (state().model.sys_log_) state().model.sys_log_->log("Экспорт культур в файл: " + file.toUtf8().toStdString());
            return;
        }

        const QString file = QFileDialog::getSaveFileName(this, "Выгрузить весь склад", "storage.txt", "Text (*.txt)");
        if (file.isEmpty()) return;
        Storage_loader::save_to_file(file.toUtf8().toStdString(), state().model.storage_);
        state().model.storage_.clear();
        refresh_storage_view();
        save_current_data(false);
        log("Весь склад экспортирован. Внутриигровые запасы очищены.");
        log_business_action("Экспортирован весь склад; остатки текущего склада очищены", "Оператор");
        if (state().model.sys_log_) state().model.sys_log_->log("Экспорт всего склада в файл: " + file.toUtf8().toStdString());
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Экспорт склада");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Экспорт склада: ошибка пути");
    }
}


void MainWindowCore::schedule_auto_save() {
    if (state().paths.current_save_folder_.isEmpty()) return;
    QTimer::singleShot(350, this, [this]() { save_current_data(false); });
}



void MainWindowCore::create_resource_order() {
    if (!state().model.greenhouse_) return;
    QDialog dialog(this);
    dialog.setWindowTitle("Заказ ресурсов");
    dialog.setMinimumWidth(420);
    auto* layout = make_parent_owned<QFormLayout>(&dialog);
    auto* resource_box = make_parent_owned<QComboBox>(&dialog);
    resource_box->addItem("Удобрение для растений", "Удобрение");
    resource_box->addItem("Концентрат для дозатора удобрений", "Концентрат для дозатора");
    resource_box->addItem("Вода для систем полива", "Вода");
    resource_box->addItem("Раствор для коррекции pH", "Раствор pH");
    resource_box->addItem("Запчасти для оборудования", "Запчасти");
    auto* warehouse_box = make_parent_owned<QComboBox>(&dialog);
    warehouse_box->addItem("Основной склад", "Основной склад");
    for (const auto& warehouse : state().model.additional_warehouses_)
        warehouse_box->addItem(warehouse.name, warehouse.name);
    auto* amount = make_parent_owned<QDoubleSpinBox>(&dialog);
    amount->setRange(0.1, 5000.0);
    amount->setDecimals(2);
    amount->setSingleStep(1.0);
    amount->setValue(10.0);
    amount->setSuffix(" кг");
    layout->addRow("Ресурс:", resource_box);
    layout->addRow("Склад назначения:", warehouse_box);
    layout->addRow("Количество:", amount);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Оформить заказ");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;

    if (state().runtime.procurement_orders_.size() >= 20) {
        QMessageBox::warning(this, "Лимит заказов", "Одновременно допускается не более 20 активных заказов.");
        return;
    }
    const QString resource = resource_box->currentData().toString();
    const QString destination = warehouse_box->currentData().toString();
    const Storage* destination_storage = &state().model.storage_;
    if (destination != "Основной склад") {
        const auto warehouse = std::find_if(
            state().model.additional_warehouses_.cbegin(),
            state().model.additional_warehouses_.cend(),
            [&destination](const MainWindowWarehouse& item) { return item.name == destination; });
        if (warehouse != state().model.additional_warehouses_.cend()) {
            destination_storage = &warehouse->storage;
        }
    }
    const double quantity = amount->value();
    double reserved = 0.0;
    for (const auto& order : state().runtime.procurement_orders_)
        if (order.destination_warehouse == destination.toUtf8().toStdString()) reserved += order.amount;
    if (quantity > destination_storage->get_free_space() - reserved + 1e-9) {
        QMessageBox::warning(this, "Недостаточно места", QString("На складе «%1» нет свободного места для этого заказа с учётом уже оформленных поставок.").arg(destination));
        return;
    }
    QStringList available_agronomists;
    for (const auto& person : state().model.humans_) {
        if (person && person->get_role() == "Agronomist" && !MainWindowRuntimeSupport::is_agronomist_repairing(state(), person->get_full_name()))
            available_agronomists << QString::fromStdString(person->get_full_name());
    }
    if (available_agronomists.isEmpty()) {
        QMessageBox::warning(this, "Нет свободных агрономов", "Все агрономы заняты. Заказ можно оформить, когда кто-нибудь освободится.");
        return;
    }
    bool agronomist_ok = false;
    const QString agronomist = QInputDialog::getItem(this, "Назначить агронома",
        "Кто поедет за ресурсом и примет поставку?", available_agronomists, 0, false, &agronomist_ok);
    if (!agronomist_ok || agronomist.isEmpty()) return;
    MainWindowProcurementOrder order;
    order.resource = resource.toUtf8().toStdString();
    order.amount = quantity;
    order.agronomist = agronomist.toUtf8().toStdString();
    order.destination_warehouse = destination.toUtf8().toStdString();
    order.remaining_hours = 0.75 + quantity / 40.0;
    state().runtime.procurement_orders_.push_back(order);
    MainWindowRuntimeSupport::register_agronomist_action(*this, state(), order.agronomist);
    log(QString("Агроном %1 отправлен за ресурсом «%2»: %3 кг. Склад назначения: %4. Доставка через %5 игровых ч.")
        .arg(agronomist, resource).arg(quantity,0,'f',2).arg(destination).arg(order.remaining_hours,0,'f',1));
    log_business_action(QString("Оформлен заказ ресурса «%1», %2 кг; склад: %3; агроном: %4")
        .arg(resource).arg(quantity,0,'f',2).arg(destination, agronomist), "Агроном");
    refresh_storage_view();
    refresh_humans_view();
    save_current_data(false);
}
