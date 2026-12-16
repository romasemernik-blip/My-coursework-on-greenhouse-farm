#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/MainWindow.h"
#include "Class/UI/Header/MainWindow_runtime_support.h"
#include "Class/Manager/File_manager/Header/Storage_loader.h"
#include "Class/Manager/File_manager/Header/Path_utils.h"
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
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_generator.h"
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
#include <QObject>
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
#include <string_view>
#include <vector>
#include <QAbstractSpinBox>
#include "Class/UI/Controller/Header/PersistenceController.h"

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

namespace {
void reset_additional_warehouse_tabs(MainWindowState& state);
void load_primary_storage(MainWindowState& state, const QMap<QString, QString>& values);
void load_additional_warehouses(MainWindowState& state, const QMap<QString, QString>& values);
void load_procurement_orders(MainWindowState& state, const QMap<QString, QString>& values);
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

namespace {
QString required_equipment_type(const QString& operation_type) {
    if (operation_type == "Watering") return "Watering_equipment";
    if (operation_type == "Fertilizer") return "Fertilizer_equipment";
    if (operation_type == "TemperatureControl") return "Air_conditioner";
    if (operation_type == "CO2Control") return "CO2_regulator";
    if (operation_type == "VentilationOn" || operation_type == "VentilationOff") {
        return "Ventilation_equipment";
    }
    return "Lighting";
}

QString operation_effect_label(const QString& operation_type) {
    if (operation_type == "Watering") return "Доза воды / повышение влажности:";
    if (operation_type == "Fertilizer") return "Разовая доза на растение (кг):";
    if (operation_type == "TemperatureControl") return "Целевая температура:";
    if (operation_type == "CO2Control") return "Целевой уровень CO₂:";
    return "Эффект операции:";
}

void populate_equipment_options(const Greenhouse& greenhouse, QComboBox* equipment_box,
                                const QComboBox* type_box, QDoubleSpinBox* effect_spin,
                                const QFormLayout* form) {
    const QString operation_type = type_box->currentData().toString();
    const QString required_type = required_equipment_type(operation_type);
    const bool uses_effect = operation_type == "Watering" || operation_type == "Fertilizer" ||
        operation_type == "TemperatureControl" || operation_type == "CO2Control";
    effect_spin->setRange(operation_type == "CO2Control" ? 300.0 :
        (operation_type == "TemperatureControl" ? 5.0 :
        ((operation_type == "Fertilizer" || operation_type == "Watering") ? 0.01 : 0.1)),
        operation_type == "CO2Control" ? 2000.0 :
        (operation_type == "TemperatureControl" ? 40.0 :
        ((operation_type == "Fertilizer" || operation_type == "Watering") ? 100000.0 : 100.0)));
    effect_spin->setDecimals(operation_type == "CO2Control" ? 0 : 2);
    effect_spin->setSuffix(operation_type == "Fertilizer" ? " кг/растение" :
        (operation_type == "Watering" ? " л / % влажности" :
        (operation_type == "TemperatureControl" ? " °C" :
        (operation_type == "CO2Control" ? " ppm" : " %"))));
    effect_spin->setReadOnly(operation_type == "Fertilizer" || operation_type == "Watering");
    effect_spin->setValue(operation_type == "Fertilizer" ? 0.10 :
        (operation_type == "TemperatureControl" ? 22.0 :
        (operation_type == "CO2Control" ? 800.0 : 20.0)));
    effect_spin->setToolTip(operation_type == "Fertilizer"
        ? "Доза задаётся в настройках дозатора; 1 кг соответствует 1 часу ускорения роста."
        : (operation_type == "Watering" ? "Доза и повышение влажности определяются расходом выбранной системы полива."
        : (operation_type == "TemperatureControl" ? "Целевая температура выбранной грядки."
        : (operation_type == "CO2Control" ? "Целевая концентрация CO₂ выбранной грядки."
        : "На сколько процентных пунктов изменить характеристику грядки."))));
    if (QLabel* label = qobject_cast<QLabel*>(form->labelForField(effect_spin)))
        label->setText(operation_effect_label(operation_type));
    effect_spin->setVisible(uses_effect);
    if (QWidget* label = form->labelForField(effect_spin)) label->setVisible(uses_effect);

    equipment_box->clear();
    if (operation_type == "CO2Control") {
        const bool generator_available = std::any_of(
            greenhouse.get_equipment_collection().begin(), greenhouse.get_equipment_collection().end(),
            [](const std::unique_ptr<Equipment>& equipment) {
                const auto* generator = equipment ? dynamic_cast<const CO2_generator*>(equipment.get()) : nullptr;
                return generator && !generator->get_is_broken() && !generator->get_repair_in_progress();
            });
        if (!generator_available) {
            equipment_box->addItem("Нет генератора CO₂ — операция недоступна", -1);
            return;
        }
    }
    for (std::size_t index = 0; index < greenhouse.get_equipment_count(); ++index) {
        const Equipment* equipment = greenhouse.get_equipment(index);
        if (equipment == nullptr || QString::fromStdString(equipment->get_type()) != required_type ||
            equipment->get_is_broken() || equipment->get_repair_in_progress()) continue;
        equipment_box->addItem(QString::fromStdString(equipment->get_name()) +
            QString(" (%1)").arg(QString::fromStdString(equipment->get_type())),
            static_cast<int>(index));
    }
    if (equipment_box->count() == 0) {
        equipment_box->addItem("Нет подходящего оборудования — операция недоступна", -1);
        return;
    }
    if (operation_type == "Fertilizer" || operation_type == "Watering") {
        const int selected_index = equipment_box->currentData().toInt();
        const Equipment* selected = selected_index >= 0
            ? greenhouse.get_equipment(static_cast<std::size_t>(selected_index)) : nullptr;
        const auto* dispenser = operation_type == "Fertilizer"
            ? dynamic_cast<const Fertilizer_equipment*>(selected) : nullptr;
        const auto* pump = operation_type == "Watering"
            ? dynamic_cast<const Watering_equipment*>(selected) : nullptr;
        effect_spin->setValue(dispenser ? dispenser->get_resource_consumption()
            : (pump ? pump->get_resource_consumption() : 0.0));
    }
}
}

void PersistenceController::on_export_storage_clicked(MainWindowCore& window, bool crops_only) {
    try {
        if (crops_only) {
            static const std::set<std::string, std::less<>> resources = {
                "Удобрение", "Удобрение для растений", "Концентрат для дозатора",
                "Вода", "Вода для систем полива", "Раствор pH", "Запчасти",
                "Семена", "Топливо", "Электроэнергия"
            };
            Storage crops(window.state().model.storage_.get_capacity());
            std::vector<std::pair<std::string, double>> exported;
            for (const auto& [name, amount] : window.state().model.storage_.get_contents()) {
                if (resources.count(name) == 0) {
                    crops.add(name, amount);
                    exported.emplace_back(name, amount);
                }
            }
            if (exported.empty()) {
                QMessageBox::information(&window, "Экспорт культур", "На складе нет собранных культур для выгрузки.");
                return;
            }
            const QString file = QFileDialog::getSaveFileName(&window, "Выгрузить культуры", "crops_export.txt", "Text (*.txt)");
            if (file.isEmpty()) return;
            Storage_loader::save_to_file(file.toUtf8().toStdString(), crops);
            for (const auto& [name, amount] : exported) window.state().model.storage_.remove(name, amount);
            window.refresh_storage_view();
            PersistenceController::save_current_data(window, false);
            window.log(QString("Выгружено культурных запасов: %1 позиций.").arg(exported.size()));
            window.log_business_action(QString("Выгружены только культуры: %1 товарных позиций").arg(exported.size()), "Оператор");
            if (window.state().model.sys_log_) window.state().model.sys_log_->log("Экспорт культур в файл: " + file.toUtf8().toStdString());
            return;
        }

        const QString file = QFileDialog::getSaveFileName(&window, "Выгрузить весь склад", "storage.txt", "Text (*.txt)");
        if (file.isEmpty()) return;
        Storage_loader::save_to_file(file.toUtf8().toStdString(), window.state().model.storage_);
        window.state().model.storage_.clear();
        window.refresh_storage_view();
        PersistenceController::save_current_data(window, false);
        window.log("Весь склад экспортирован. Внутриигровые запасы очищены.");
        window.log_business_action("Экспортирован весь склад; остатки текущего склада очищены", "Оператор");
        if (window.state().model.sys_log_) window.state().model.sys_log_->log("Экспорт всего склада в файл: " + file.toUtf8().toStdString());
    } catch (const Greenhouse_exception& error) {
        window.handle_exception(error, "Экспорт склада");
    } catch (const std::filesystem::filesystem_error& error) {
        window.handle_exception(error, "Экспорт склада: ошибка пути");
    }
}

void PersistenceController::on_add_schedule_operation_clicked(MainWindowCore& window) {
    if (window.state().model.greenhouse_->get_bed_count() == 0) {
        QMessageBox::warning(&window, "Нет грядок", "Сначала загрузите или создайте хотя бы одну грядку.");
        return;
    }

    QDialog dialog(&window);
    dialog.setWindowTitle("Создание автоматической операции");
    dialog.setMinimumWidth(500);

    auto* form = make_parent_owned<QFormLayout>(&dialog);
    auto* name_edit = make_parent_owned<QLineEdit>("Автоматическая операция", &dialog);
    name_edit->setValidator(make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[А-Яа-яЁё0-9 _-]*$"), name_edit));

    auto* type_box = make_parent_owned<QComboBox>(&dialog);
    type_box->addItem("Автополив", "Watering");
    type_box->addItem("Автоудобрение", "Fertilizer");
    type_box->addItem("Автовключение освещения", "LightingOn");
    type_box->addItem("Автовыключение освещения", "LightingOff");
    type_box->addItem("Автовключение вентиляции", "VentilationOn");
    type_box->addItem("Автовыключение вентиляции", "VentilationOff");
    type_box->addItem("Настройка температуры грядки", "TemperatureControl");
    type_box->addItem("Настройка уровня CO₂ грядки", "CO2Control");

    auto* bed_box = make_parent_owned<QComboBox>(&dialog);
    int selected_bed_index = 0;
    for (std::size_t i = 0; i < window.state().model.greenhouse_->get_bed_count(); ++i) {
        const Bed* bed = window.state().model.greenhouse_->get_bed(i);
        bed_box->addItem(QString("Грядка %1").arg(static_cast<qulonglong>(i + 1)),
                        static_cast<int>(i));
        if (bed == window.state().model.current_selected_bed_) selected_bed_index = static_cast<int>(i);
    }
    bed_box->setCurrentIndex(selected_bed_index);

    auto* equipment_box = make_parent_owned<QComboBox>(&dialog);
    auto* first_run_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    first_run_spin->setRange(0.0, 720.0);
    first_run_spin->setDecimals(2);
    first_run_spin->setValue(0.0);
    first_run_spin->setSuffix(" ч до следующего применения");
    first_run_spin->setToolTip("Через сколько игровых часов выполнить операцию после её включения.");

    auto* interval_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    interval_spin->setRange(1.0, 720.0);
    interval_spin->setDecimals(2);
    interval_spin->setValue(24.0);
    interval_spin->setSuffix(" ч");
    interval_spin->setToolTip("Через сколько игровых часов повторять операцию после первого выполнения.");

    auto* priority_spin = make_parent_owned<QSpinBox>(&dialog);
    priority_spin->setRange(0, 100);
    priority_spin->setValue(1);

    auto* energy_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    energy_spin->setRange(0.0, 1000000.0);
    energy_spin->setDecimals(2);
    energy_spin->setReadOnly(true);
    energy_spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    energy_spin->setSuffix(" ед. за запуск");
    energy_spin->setToolTip("Рассчитывается автоматически по мощности выбранного оборудования и числу растений на грядке.");

    auto* effect_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    effect_spin->setRange(0.1, 100.0);
    effect_spin->setDecimals(1);
    effect_spin->setValue(20.0);
    effect_spin->setSuffix(" %");

    form->addRow("Название:", name_edit);
    form->addRow("Тип операции:", type_box);
    form->addRow("Целевая грядка:", bed_box);
    form->addRow("Оборудование:", equipment_box);
    form->addRow("До следующего применения:", first_run_spin);
    form->addRow("Частота повторения:", interval_spin);
    form->addRow("Приоритет (0–100):", priority_spin);
    // Затраты энергии рассчитываются автоматически по выбранному оборудованию.
    form->addRow("Эффект операции:", effect_spin);

    const auto update_energy_estimate = [&window, equipment_box, bed_box, type_box, effect_spin, energy_spin]() {
        const int equipment_index = equipment_box->currentIndex() >= 0
            ? equipment_box->currentData().toInt() : -1;
        const int bed_index = bed_box->currentData().toInt();
        const Equipment* equipment = equipment_index >= 0
            ? window.state().model.greenhouse_->get_equipment(static_cast<std::size_t>(equipment_index)) : nullptr;
        const Bed* bed = bed_index >= 0
            ? window.state().model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index)) : nullptr;
        const double plants = bed ? static_cast<double>(bed->get_plant_count()) : 0.0;
        const double load_factor = 1.0 + plants * 0.01;
        energy_spin->setValue(equipment ? equipment->get_energy_requirement() * load_factor : 0.0);
        const QString operation_type = type_box->currentData().toString();
        if (equipment && operation_type == "Fertilizer") {
            if (const auto* dispenser = dynamic_cast<const Fertilizer_equipment*>(equipment))
                effect_spin->setValue(dispenser->get_resource_consumption());
        } else if (equipment && operation_type == "Watering") {
            if (const auto* pump = dynamic_cast<const Watering_equipment*>(equipment))
                effect_spin->setValue(pump->get_resource_consumption());
        }
    };
    const auto update_equipment_options = [&]() {
        populate_equipment_options(*window.state().model.greenhouse_, equipment_box, type_box, effect_spin, form);
        update_energy_estimate();
    };
    QObject::connect(type_box, QOverload<int>::of(&QComboBox::currentIndexChanged),
            &dialog, [update_equipment_options](int) { update_equipment_options(); });
    update_equipment_options();
    QObject::connect(bed_box, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog, [update_energy_estimate](int) { update_energy_estimate(); });
    QObject::connect(equipment_box, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog, [update_energy_estimate](int) { update_energy_estimate(); });

    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Создать операцию");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);

    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog,
            [&dialog, name_edit, interval_spin, first_run_spin]() {
        if (name_edit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Не указано название", "Введите название операции.");
            name_edit->setFocus();
            return;
        }
        if (first_run_spin->value() > 720.0 || interval_spin->value() < 1.0 || interval_spin->value() > 720.0) {
            QMessageBox::warning(&dialog, "Неверное расписание", "До следующего применения: от 0 до 720 игровых часов. Повторение: от 1 до 720 игровых часов.");
            return;
        }
        dialog.accept();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) return;

    const QString operation_type = type_box->currentData().toString();
    const int bed_index = bed_box->currentData().toInt();
    if (const Bed* target_bed = (bed_index >= 0)
            ? window.state().model.greenhouse_->get_bed(static_cast<std::size_t>(bed_index)) : nullptr;
        !target_bed) {
        QMessageBox::warning(&window, "Грядка не выбрана", "Выберите существующую грядку.");
        return;
    }

    const int equipment_index = equipment_box->currentData().toInt();
    if (equipment_index < 0 || static_cast<std::size_t>(equipment_index) >= window.state().model.greenhouse_->get_equipment_count() ||
        !window.state().model.greenhouse_->get_equipment(static_cast<std::size_t>(equipment_index))) {
        QMessageBox::warning(&window, "Нет подходящего оборудования", "Для выбранного типа автооперации необходимо добавить на теплицу совместимое оборудование. Операция не создана.");
        return;
    }

    const ScheduleOperationConfig operation{
        operation_type, name_edit->text().trimmed(), bed_index, equipment_index,
        effect_spin->value(), interval_spin->value(), first_run_spin->value(),
        energy_spin->value(), priority_spin->value()};
    window.save_schedule_operation(operation);
}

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


void PersistenceController::save_current_data(MainWindowCore& window, bool show_message) {
    if (window.state().paths.current_save_folder_.isEmpty() || !window.state().model.greenhouse_) return;
    try {
        persist_current_data(window.state(), [&window]() { PersistenceController::save_farm_shared_state(window); },
            [&window]() { PersistenceController::save_schedule_data(window); });
        if (window.state().model.sys_log_) window.state().model.sys_log_->log(
            "Автоматическое сохранение и контрольная проверка файлов: " +
            window.state().paths.current_save_folder_.toUtf8().toStdString());
        if (show_message && window.state().widgets.bottom_panel_)
            window.state().widgets.bottom_panel_->log_message(
                "Изменения сохранены, все обязательные файлы прошли контрольную проверку.");
    } catch (const Greenhouse_exception& error) {
        report_save_error(&window, window.state(), QString::fromUtf8(error.what()),
            QString("ОШИБКА АВТОСОХРАНЕНИЯ: %1").arg(QString::fromUtf8(error.what())),
            QString("Ошибка автосохранения: %1").arg(QString::fromUtf8(error.what())),
            show_message, "Ошибка автосохранения");
    } catch (const std::filesystem::filesystem_error& error) {
        report_save_error(&window, window.state(), QString::fromUtf8(error.what()),
            QString("ОШИБКА ФАЙЛОВОЙ СИСТЕМЫ: %1").arg(QString::fromUtf8(error.what())),
            QString("Ошибка пути автосохранения: %1").arg(QString::fromUtf8(error.what())),
            show_message, "Ошибка пути сохранения");
    } catch (const std::invalid_argument& error) {
        report_save_error(&window, window.state(), QString::fromUtf8(error.what()),
            QString("НЕКОРРЕКТНЫЕ ДАННЫЕ АВТОСОХРАНЕНИЯ: %1").arg(QString::fromUtf8(error.what())),
            QString("Некорректные данные автосохранения: %1").arg(QString::fromUtf8(error.what())),
            show_message, "Некорректные данные сохранения");
    } catch (const std::out_of_range& error) {
        report_save_error(&window, window.state(), QString::fromUtf8(error.what()),
            QString("ЧИСЛОВОЕ ЗНАЧЕНИЕ ВНЕ ДИАПАЗОНА: %1").arg(QString::fromUtf8(error.what())),
            QString("Числовое значение вне диапазона: %1").arg(QString::fromUtf8(error.what())),
            show_message, "Ошибка диапазона сохранения");
    }
}

void PersistenceController::load_farm_shared_state(MainWindowCore& window) {
    window.state().model.additional_warehouses_.clear();
    reset_additional_warehouse_tabs(window.state());

    QFile file(window.state().paths.farm_state_path_);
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

    load_primary_storage(window.state(), values);
    load_additional_warehouses(window.state(), values);
    load_procurement_orders(window.state(), values);
}

void PersistenceController::save_farm_shared_state(const MainWindowCore& window) {
    QSaveFile file(window.state().paths.farm_state_path_);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        throw File_open_exception(window.state().paths.farm_state_path_.toUtf8().toStdString(), "writing");
    QTextStream out(&file);
    out << "capacity=" << window.state().model.storage_.get_capacity() << "\n";
    out << "total_hours=" << window.state().model.time_manager_.get_total_hours() << "\n";
    out << "speed=" << window.state().model.time_manager_.get_speed_multiplier() << "\n";
    for (const auto& [crop_name, amount] : window.state().model.storage_.get_contents())
        out << "item_" << QString::fromStdString(crop_name) << "=" << amount << "\n";
    out << "warehouse_count=" << window.state().model.additional_warehouses_.size() << "\n";
    for (std::size_t wi = 0; wi < window.state().model.additional_warehouses_.size(); ++wi) {
        const auto& warehouse = window.state().model.additional_warehouses_[wi];
        const QString prefix = QString("warehouse_%1_").arg(wi);
        out << prefix << "name=" << QString::fromLatin1(warehouse.name.toUtf8().toBase64()) << "\n";
        out << prefix << "capacity=" << warehouse.storage.get_capacity() << "\n";
        for (const auto& [resource, amount] : warehouse.storage.get_contents())
            out << prefix << "item_" << QString::fromStdString(resource) << "=" << amount << "\n";
    }
    out << "order_count=" << window.state().runtime.procurement_orders_.size() << "\n";
    for (std::size_t i = 0; i < window.state().runtime.procurement_orders_.size(); ++i) {
        const auto& order = window.state().runtime.procurement_orders_[i];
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
        throw File_open_exception(window.state().paths.farm_state_path_.toUtf8().toStdString(), "committing");
}

void PersistenceController::schedule_auto_save(MainWindowCore& window) {
    if (window.state().paths.current_save_folder_.isEmpty()) return;
    QTimer::singleShot(350, &window, [&window]() { PersistenceController::save_current_data(window, false); });
}

void PersistenceController::save_schedule_data(const MainWindowCore& window) {
    if (window.state().paths.current_save_folder_.isEmpty()) return;
    const std::string schedule_path = QDir(window.state().paths.current_save_folder_).filePath("schedule.txt").toUtf8().toStdString();
    std::ofstream out(path_from_utf8(schedule_path), std::ios::trunc);
    if (!out) throw File_open_exception(schedule_path, "writing");
    out << "GREENHOUSE_SCHEDULE_V1\n";
    for (std::size_t i = 0; i < window.state().model.schedule_.get_operation_count(); ++i) {
        const auto* op = dynamic_cast<const Auto_operation*>(window.state().model.schedule_.get_operation(i));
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

void PersistenceController::restore_schedule_operation(MainWindowCore& window, const MainWindowScheduleRecord& record) {
    if (record.name.empty() || record.bed_index < 0 || window.state().model.greenhouse_ == nullptr ||
        static_cast<std::size_t>(record.bed_index) >= window.state().model.greenhouse_->get_bed_count()) {
        return;
    }
    auto action = window.build_schedule_action(QString::fromStdString(record.type),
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
    window.state().model.schedule_.add_operation(std::move(operation));
}

void PersistenceController::load_schedule_data(MainWindowCore& window) {
    window.state().model.schedule_.clear_operations();
    if (window.state().paths.current_save_folder_.isEmpty()) return;
    const QString schedule_path = QDir(window.state().paths.current_save_folder_).filePath("schedule.txt");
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
            PersistenceController::restore_schedule_operation(window, record);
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
    window.refresh_schedule_view();
}
