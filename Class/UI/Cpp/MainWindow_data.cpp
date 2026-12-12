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
    state_.model.additional_warehouses_.clear();
    if (state_.widgets.warehouses_tabs_) {
        while (state_.widgets.warehouses_tabs_->count() > 1) {
            QWidget* page = state_.widgets.warehouses_tabs_->widget(1);
            state_.widgets.warehouses_tabs_->removeTab(1);
            page->deleteLater();
        }
    }
    QFile file(state_.paths.farm_state_path_);
    if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    QTextStream in(&file);
    QMap<QString, QString> values;
    while (!in.atEnd()) {
        const QString line = in.readLine();
        const int pos = line.indexOf('=');
        if (pos < 0) continue;
        values.insert(line.left(pos).trimmed(), line.mid(pos + 1).trimmed());
    }
    file.close();
    bool ok = false;
    const double capacity = values.value("capacity", QString::number(state_.model.storage_.get_capacity())).toDouble(&ok);
    const bool capacity_valid = ok && std::isfinite(capacity) && capacity >= 1.0 && capacity <= 1000000.0;
    state_.model.storage_.clear();
    state_.model.storage_.set_capacity(capacity_valid ? capacity : 500.0);
    const double total_hours = values.value("total_hours").toDouble(&ok);
    if (ok && std::isfinite(total_hours) && total_hours >= 0.0 && total_hours <= 1.0e12)
        state_.model.time_manager_.set_total_hours(total_hours);
    const double speed = values.value("speed").toDouble(&ok);
    if (ok && std::isfinite(speed) && speed >= 0.1 && speed <= 100.0)
        state_.model.time_manager_.set_speed_multiplier(speed);
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        if (!it.key().startsWith("item_")) continue;
        bool amount_ok = false;
        const double amount = it.value().toDouble(&amount_ok);
        if (amount_ok && std::isfinite(amount) && amount > 0.0 && amount <= 1000000.0 && amount <= state_.model.storage_.get_free_space())
            state_.model.storage_.add(it.key().mid(5).toUtf8().toStdString(), amount);
    }
    bool warehouse_count_ok = false;
    const int warehouse_count = values.value("warehouse_count", "0").toInt(&warehouse_count_ok);
    if (warehouse_count_ok && warehouse_count >= 0 && warehouse_count <= 20) {
        for (int wi = 0; wi < warehouse_count; ++wi) {
            const QString prefix = QString("warehouse_%1_").arg(wi);
            const QString name = QString::fromUtf8(QByteArray::fromBase64(values.value(prefix + "name").toUtf8())).trimmed();
            bool warehouse_capacity_ok = false;
            const double warehouse_capacity = values.value(prefix + "capacity").toDouble(&warehouse_capacity_ok);
            if (name.isEmpty() || !warehouse_capacity_ok || !std::isfinite(warehouse_capacity) || warehouse_capacity < 1.0 || warehouse_capacity > 1000000.0) continue;
            MainWindowWarehouse warehouse;
            warehouse.name = name;
            warehouse.storage = Storage(warehouse_capacity);
            for (auto it = values.cbegin(); it != values.cend(); ++it) {
                const QString item_prefix = prefix + "item_";
                if (!it.key().startsWith(item_prefix)) continue;
                bool amount_ok = false;
                const double amount = it.value().toDouble(&amount_ok);
                if (amount_ok && std::isfinite(amount) && amount > 0.0 && amount <= warehouse.storage.get_free_space())
                    warehouse.storage.add(it.key().mid(item_prefix.size()).toUtf8().toStdString(), amount);
            }
            if (state_.widgets.warehouses_tabs_) {
                auto* page = new QWidget(state_.widgets.warehouses_tabs_);
                auto* layout = new QVBoxLayout(page);
                warehouse.capacity_label = new QLabel(page);
                warehouse.list = new QListWidget(page);
                auto* filter = new QLineEdit(page);
                filter->setPlaceholderText("Поиск ресурса на этом складе…");
                layout->addWidget(warehouse.capacity_label);
                layout->addWidget(filter);
                layout->addWidget(warehouse.list, 1);
                QObject::connect(filter, &QLineEdit::textChanged, page, [list = warehouse.list](const QString& value) {
                    for (int row = 0; row < list->count(); ++row)
                        list->item(row)->setHidden(!list->item(row)->text().contains(value.trimmed(), Qt::CaseInsensitive));
                });
                state_.widgets.warehouses_tabs_->addTab(page, name);
            }
            state_.model.additional_warehouses_.push_back(std::move(warehouse));
        }
    }
    state_.runtime.procurement_orders_.clear();
    bool count_ok = false;
    const int order_count = values.value("order_count", "0").toInt(&count_ok);
    if (count_ok && order_count > 0 && order_count <= 20) {
        for (int i = 0; i < order_count; ++i) {
            const QString prefix = QString("order_%1_").arg(i);
            MainWindowProcurementOrder order;
            order.resource = values.value(prefix + "resource").toUtf8().toStdString();
            order.agronomist = values.value(prefix + "agronomist").toUtf8().toStdString();
            order.destination_warehouse = QString::fromUtf8(QByteArray::fromBase64(values.value(prefix + "warehouse").toUtf8())).toUtf8().toStdString();
            if (order.destination_warehouse.empty()) order.destination_warehouse = "Основной склад";
            bool amount_ok = false, hours_ok = false;
            order.amount = values.value(prefix + "amount").toDouble(&amount_ok);
            order.remaining_hours = values.value(prefix + "hours").toDouble(&hours_ok);
            order.waiting_for_space = values.value(prefix + "waiting") == "1";
            order.wait_message_logged = order.waiting_for_space;
            const QStringList allowed = {"Удобрение", "Концентрат для дозатора", "Вода", "Раствор pH", "Запчасти"};
            const bool known_agronomist = std::any_of(state_.model.humans_.begin(), state_.model.humans_.end(),
                [&order](const std::unique_ptr<Human>& person) {
                    return person && person->get_role() == "Agronomist" && person->get_full_name() == order.agronomist;
                });
            const bool agronomist_already_assigned = std::any_of(state_.runtime.procurement_orders_.begin(),
                state_.runtime.procurement_orders_.end(), [&order](const MainWindowProcurementOrder& active) {
                    return active.agronomist == order.agronomist;
                });
            if (allowed.contains(QString::fromStdString(order.resource)) && known_agronomist && !agronomist_already_assigned &&
                amount_ok && hours_ok && std::isfinite(order.amount) && std::isfinite(order.remaining_hours) &&
                order.amount > 0.0 && order.amount <= 5000.0 && order.remaining_hours >= 0.0 && order.remaining_hours <= 1000000.0)
                state_.runtime.procurement_orders_.push_back(std::move(order));
        }
    }
}

void MainWindowCore::save_farm_shared_state() const {
    QSaveFile file(state_.paths.farm_state_path_);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw File_open_exception(state_.paths.farm_state_path_.toUtf8().toStdString(), "writing");
    QTextStream out(&file);
    out << "capacity=" << state_.model.storage_.get_capacity() << "\n";
    out << "total_hours=" << state_.model.time_manager_.get_total_hours() << "\n";
    out << "speed=" << state_.model.time_manager_.get_speed_multiplier() << "\n";
    for (const auto& [crop_name, amount] : state_.model.storage_.get_contents())
        out << "item_" << QString::fromStdString(crop_name) << "=" << amount << "\n";
    out << "warehouse_count=" << state_.model.additional_warehouses_.size() << "\n";
    for (std::size_t wi = 0; wi < state_.model.additional_warehouses_.size(); ++wi) {
        const auto& warehouse = state_.model.additional_warehouses_[wi];
        const QString prefix = QString("warehouse_%1_").arg(wi);
        out << prefix << "name=" << QString::fromLatin1(warehouse.name.toUtf8().toBase64()) << "\n";
        out << prefix << "capacity=" << warehouse.storage.get_capacity() << "\n";
        for (const auto& [resource, amount] : warehouse.storage.get_contents())
            out << prefix << "item_" << QString::fromStdString(resource) << "=" << amount << "\n";
    }
    out << "order_count=" << state_.runtime.procurement_orders_.size() << "\n";
    for (std::size_t i = 0; i < state_.runtime.procurement_orders_.size(); ++i) {
        const auto& order = state_.runtime.procurement_orders_[i];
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
        throw File_open_exception(state_.paths.farm_state_path_.toUtf8().toStdString(), "committing");
}

void MainWindow::on_export_storage_clicked() {
    try {
        const bool crops_only = sender() && sender()->objectName() == "btn_export_crops";
        if (crops_only) {
            static const std::set<std::string> resources = {
                "Удобрение", "Удобрение для растений", "Концентрат для дозатора",
                "Вода", "Вода для систем полива", "Раствор pH", "Запчасти",
                "Семена", "Топливо", "Электроэнергия"
            };
            Storage crops(state_.model.storage_.get_capacity());
            std::vector<std::pair<std::string, double>> exported;
            for (const auto& [name, amount] : state_.model.storage_.get_contents()) {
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
            for (const auto& [name, amount] : exported) state_.model.storage_.remove(name, amount);
            refresh_storage_view();
            save_current_data(false);
            log(QString("Выгружено культурных запасов: %1 позиций.").arg(exported.size()));
            log_business_action(QString("Выгружены только культуры: %1 товарных позиций").arg(exported.size()), "Оператор");
            if (state_.model.sys_log_) state_.model.sys_log_->log("Экспорт культур в файл: " + file.toUtf8().toStdString());
            return;
        }

        const QString file = QFileDialog::getSaveFileName(this, "Выгрузить весь склад", "storage.txt", "Text (*.txt)");
        if (file.isEmpty()) return;
        Storage_loader::save_to_file(file.toUtf8().toStdString(), state_.model.storage_);
        state_.model.storage_.clear();
        refresh_storage_view();
        save_current_data(false);
        log("Весь склад экспортирован. Внутриигровые запасы очищены.");
        log_business_action("Экспортирован весь склад; остатки текущего склада очищены", "Оператор");
        if (state_.model.sys_log_) state_.model.sys_log_->log("Экспорт всего склада в файл: " + file.toUtf8().toStdString());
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



void MainWindowCore::create_resource_order() {
    if (!state_.model.greenhouse_) return;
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
    for (const auto& warehouse : state_.model.additional_warehouses_)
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
    auto* note = make_parent_owned<QLabel>("Агроном будет отправлен за заказом и останется занятым до доставки на склад.", &dialog);
    note->setWordWrap(true);
    note->setStyleSheet("color: #52665a; padding: 6px;");
    layout->addRow(note);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Оформить заказ");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;

    if (state_.runtime.procurement_orders_.size() >= 20) {
        QMessageBox::warning(this, "Лимит заказов", "Одновременно допускается не более 20 активных заказов.");
        return;
    }
    const QString resource = resource_box->currentData().toString();
    const QString destination = warehouse_box->currentData().toString();
    Storage* destination_storage = &state_.model.storage_;
    if (destination != "Основной склад") {
        for (auto& warehouse : state_.model.additional_warehouses_)
            if (warehouse.name == destination) { destination_storage = &warehouse.storage; break; }
    }
    const double quantity = amount->value();
    double reserved = 0.0;
    for (const auto& order : state_.runtime.procurement_orders_)
        if (order.destination_warehouse == destination.toUtf8().toStdString()) reserved += order.amount;
    if (quantity > destination_storage->get_free_space() - reserved + 1e-9) {
        QMessageBox::warning(this, "Недостаточно места", QString("На складе «%1» нет свободного места для этого заказа с учётом уже оформленных поставок.").arg(destination));
        return;
    }
    QStringList available_agronomists;
    for (const auto& person : state_.model.humans_) {
        if (person && person->get_role() == "Agronomist" && !is_agronomist_repairing(person->get_full_name()))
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
    state_.runtime.procurement_orders_.push_back(order);
    register_agronomist_action(order.agronomist);
    log(QString("Агроном %1 отправлен за ресурсом «%2»: %3 кг. Склад назначения: %4. Доставка через %5 игровых ч.")
        .arg(agronomist, resource).arg(quantity,0,'f',2).arg(destination).arg(order.remaining_hours,0,'f',1));
    log_business_action(QString("Оформлен заказ ресурса «%1», %2 кг; склад: %3; агроном: %4")
        .arg(resource).arg(quantity,0,'f',2).arg(destination, agronomist), "Агроном");
    refresh_storage_view();
    refresh_humans_view();
    save_current_data(false);
}
