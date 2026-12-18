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

void MainWindowCore::create_resource_order() {
    if (!state().model.greenhouse_) return;
    QStringList available_agronomists;
    for (const auto& person : state().model.humans_) {
        if (person && person->get_role() == "Agronomist" &&
            !MainWindowRuntimeSupport::is_agronomist_repairing(state(), person->get_full_name())) {
            available_agronomists << QString::fromStdString(person->get_full_name());
        }
    }
    if (available_agronomists.isEmpty()) {
        QMessageBox::warning(this, "Нет свободных агрономов",
            "Все агрономы заняты. Заказ можно оформить, когда кто-нибудь освободится.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Заказ ресурсов");
    dialog.setMinimumWidth(460);
    auto* layout = make_parent_owned<QFormLayout>(&dialog);
    auto* resource_box = make_parent_owned<QComboBox>(&dialog);
    resource_box->addItem("Удобрение для растений", "Удобрение");
    resource_box->addItem("Вода для систем полива", "Вода");
    resource_box->addItem("Раствор для коррекции pH", "Раствор pH");
    resource_box->addItem("Запчасти для оборудования", "Запчасти");
    auto* warehouse_box = make_parent_owned<QComboBox>(&dialog);
    warehouse_box->addItem("Основной склад", "Основной склад");
    for (const auto& warehouse : state().model.additional_warehouses_)
        warehouse_box->addItem(warehouse.name, warehouse.name);
    auto* agronomist_box = make_parent_owned<QComboBox>(&dialog);
    for (const QString& name : available_agronomists) agronomist_box->addItem(name, name);
    auto* amount = make_parent_owned<QDoubleSpinBox>(&dialog);
    amount->setRange(0.1, 5000.0);
    amount->setDecimals(2);
    amount->setSingleStep(1.0);
    amount->setValue(10.0);
    amount->setSuffix(" кг");
    layout->addRow("Ресурс:", resource_box);
    layout->addRow("Склад назначения:", warehouse_box);
    layout->addRow("Ответственный агроном:", agronomist_box);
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
    const QString agronomist = agronomist_box->currentData().toString();
    if (agronomist.isEmpty()) {
        QMessageBox::warning(this, "Не выбран агроном", "Назначьте сотрудника, который примет поставку.");
        return;
    }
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
    PersistenceController::save_current_data(*this, false);
}
