#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/MainWindow.h"
#include "Class/Manager/File_manager/Header/Storage_loader.h"
#include "Class/Manager/File_manager/Header/Path_utils.h"
#include "Class/Manager/File_manager/Header/Human_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_generator.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Fertilizer_Equipment.h"
#include "Class/Inheritor/Operation/Header/Auto_Operation.h"
#include "Class/UI/Controller/Header/PersistenceController.h"

#include <QObject>
#include <QVBoxLayout>
#include <QPushButton>
#include <QComboBox>
#include <QMap>
#include <QSet>
#include <QFileDialog>
#include <QMessageBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFile>
#include <QSaveFile>
#include <QByteArray>
#include <QListWidget>
#include <QLabel>
#include <QTimer>
#include <QDir>
#include <QTextStream>

#include <cmath>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <set>
#include <string>
#include <string_view>
#include <utility>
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

void load_agronomist_fatigue(MainWindowState& state, const QMap<QString, QString>& values) {
    state.runtime.agronomist_fatigue_points_.clear();
    state.runtime.agronomist_rest_until_.clear();
    bool count_ok = false;
    const int count = values.value("agronomist_status_count", "0").toInt(&count_ok);
    if (!count_ok || count < 0 || count > 100) return;
    for (int index = 0; index < count; ++index) {
        const QString prefix = QString("agronomist_status_%1_").arg(index);
        const std::string name = QString::fromUtf8(
            QByteArray::fromBase64(values.value(prefix + "name").toUtf8())).toUtf8().toStdString();
        bool fatigue_ok = false;
        bool rest_ok = false;
        const double fatigue = values.value(prefix + "fatigue", "0").toDouble(&fatigue_ok);
        const double rest_until = values.value(prefix + "rest_until", "0").toDouble(&rest_ok);
        if (name.empty() || !std::any_of(state.model.humans_.begin(), state.model.humans_.end(),
            [&name](const std::unique_ptr<Human>& person) {
                return person && person->get_role() == "Agronomist" && person->get_full_name() == name;
            })) continue;
        if (fatigue_ok && std::isfinite(fatigue) && fatigue >= 0.0 && fatigue < 512.0 && fatigue > 0.0)
            state.runtime.agronomist_fatigue_points_[name] = fatigue;
        if (rest_ok && std::isfinite(rest_until) && rest_until > state.model.time_manager_.get_total_hours())
            state.runtime.agronomist_rest_until_[name] = rest_until;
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
struct EffectControlSettings {
    double minimum = 0.1;
    double maximum = 100.0;
    double initial = 20.0;
    int decimals = 2;
    QString suffix = "%";
    QString tooltip = "На сколько процентных пунктов изменить характеристику грядки.";
    bool read_only = false;
};

QString required_equipment_type(const QString& operation_type) {
    if (operation_type == "Watering") return "Watering_equipment";
    if (operation_type == "Fertilizer") return "Fertilizer_equipment";
    if (operation_type == "TemperatureControl") return "Air_conditioner";
    if (operation_type == "CO2Control") return "CO2_regulator";
    if (operation_type == "VentilationOn" || operation_type == "VentilationOff" || operation_type == "VentilationControl")
        return "Ventilation_equipment";
    if (operation_type == "PassiveEquipmentOn") return "*";
    return "Lighting";
}

QString operation_effect_label(const QString& operation_type) {
    if (operation_type == "Watering") return "Доза воды / повышение влажности:";
    if (operation_type == "Fertilizer") return "Разовая доза на растение (кг):";
    if (operation_type == "TemperatureControl") return "Целевая температура:";
    if (operation_type == "CO2Control") return "Целевой уровень CO₂:";
    if (operation_type == "PassiveEquipmentOn") return "Продолжительность включения:";
    return "Эффект операции:";
}

EffectControlSettings effect_settings_for(const QString& operation_type) {
    EffectControlSettings settings;
    if (operation_type == "PassiveEquipmentOn") {
        settings.minimum = 1.0;
        settings.maximum = 300.0;
        settings.initial = 4.0;
        settings.decimals = 1;
        settings.suffix = " игровых часов";
        settings.tooltip = "На сколько игровых часов включить оборудование после запуска автооперации (от 1 до 300).";
        return settings;
    }
    if (operation_type == "CO2Control") {
        settings.minimum = 300.0;
        settings.maximum = 2000.0;
        settings.initial = 800.0;
        settings.decimals = 0;
        settings.suffix = " ppm";
        settings.tooltip = "Целевая концентрация CO₂ выбранной грядки.";
    } else if (operation_type == "TemperatureControl") {
        settings.minimum = 5.0;
        settings.maximum = 40.0;
        settings.initial = 22.0;
        settings.suffix = " °C";
        settings.tooltip = "Целевая температура выбранной грядки.";
    } else if (operation_type == "Fertilizer") {
        settings.minimum = 0.01;
        settings.maximum = 100000.0;
        settings.initial = 0.10;
        settings.suffix = " кг/растение";
        settings.tooltip = "Доза задаётся в настройках дозатора; 1 кг соответствует 1 часу ускорения роста.";
        settings.read_only = true;
    } else if (operation_type == "Watering") {
        settings.minimum = 0.01;
        settings.maximum = 100000.0;
        settings.initial = 20.0;
        settings.suffix = " л / % влажности";
        settings.tooltip = "Доза и повышение влажности определяются расходом выбранной системы полива.";
        settings.read_only = true;
    }
    return settings;
}

void configure_effect_control(const QString& operation_type, QDoubleSpinBox* effect_spin,
                              const QFormLayout* form) {
    const EffectControlSettings settings = effect_settings_for(operation_type);
    const bool uses_effect = operation_type == "Watering" || operation_type == "Fertilizer" ||
        operation_type == "TemperatureControl" || operation_type == "CO2Control" ||
        operation_type == "PassiveEquipmentOn";
    effect_spin->setRange(settings.minimum, settings.maximum);
    effect_spin->setDecimals(settings.decimals);
    effect_spin->setSuffix(settings.suffix);
    effect_spin->setReadOnly(settings.read_only);
    effect_spin->setValue(settings.initial);
    effect_spin->setToolTip(settings.tooltip);
    if (QLabel* label = qobject_cast<QLabel*>(form->labelForField(effect_spin)))
        label->setText(operation_effect_label(operation_type));
    effect_spin->setVisible(uses_effect);
    if (QWidget* label = form->labelForField(effect_spin)) label->setVisible(uses_effect);
}

bool has_usable_co2_generator(const Greenhouse& greenhouse) {
    return std::any_of(greenhouse.get_equipment_collection().begin(),
        greenhouse.get_equipment_collection().end(),
        [](const std::unique_ptr<Equipment>& equipment) {
            const auto* generator = equipment
                ? dynamic_cast<const CO2_generator*>(equipment.get()) : nullptr;
            return generator && !generator->get_is_broken() &&
                   !generator->get_repair_in_progress();
        });
}

void add_compatible_equipment(const Greenhouse& greenhouse, const QString& required_type,
                              QComboBox* equipment_box) {
    static const QSet<QString> passive_types{
        "Lighting", "Solar_panel", "Ventilation_equipment", "Air_conditioner",
        "CO2_regulator", "CO2_generator", "Light_sensor", "Humidity_sensor", "CO2_sensor"
    };
    for (std::size_t index = 0; index < greenhouse.get_equipment_count(); ++index) {
        const Equipment* equipment = greenhouse.get_equipment(index);
        if (!equipment) continue;
        if (const QString actual_type = QString::fromStdString(equipment->get_type());
            (required_type == "*" ? !passive_types.contains(actual_type) : actual_type != required_type) ||
            equipment->get_is_broken() || equipment->get_repair_in_progress()) continue;
        equipment_box->addItem(QString::fromStdString(equipment->get_name()) +
            QString(" (%1)").arg(QString::fromStdString(equipment->get_type())),
            static_cast<int>(index));
    }
}

void update_effect_from_selected_equipment(const Greenhouse& greenhouse,
        const QString& operation_type, const QComboBox* equipment_box, QDoubleSpinBox* effect_spin) {
    if (operation_type != "Fertilizer" && operation_type != "Watering") return;
    if (equipment_box->currentIndex() < 0) return;
    const int selected_index = equipment_box->currentData().toInt();
    if (selected_index < 0 || static_cast<std::size_t>(selected_index) >= greenhouse.get_equipment_count()) return;
    const Equipment* selected = greenhouse.get_equipment(static_cast<std::size_t>(selected_index));
    if (operation_type == "Fertilizer") {
        if (const auto* dispenser = dynamic_cast<const Fertilizer_equipment*>(selected)) {
            effect_spin->setValue(dispenser->get_resource_consumption());
        }
        return;
    }
    const auto* pump = dynamic_cast<const Watering_equipment*>(selected);
    if (pump) effect_spin->setValue(pump->get_resource_consumption());
}

void populate_equipment_options(const Greenhouse& greenhouse, QComboBox* equipment_box,
                                const QComboBox* type_box, QDoubleSpinBox* effect_spin,
                                const QFormLayout* form) {
    const QString operation_type = type_box->currentData().toString();
    configure_effect_control(operation_type, effect_spin, form);
    equipment_box->clear();

    if (operation_type == "CO2Control" && !has_usable_co2_generator(greenhouse)) {
        equipment_box->addItem("Нет генератора CO₂ — операция недоступна", -1);
        return;
    }

    add_compatible_equipment(greenhouse, required_equipment_type(operation_type), equipment_box);
    if (equipment_box->count() == 0) {
        equipment_box->addItem("Нет подходящего оборудования — операция недоступна", -1);
        return;
    }
    update_effect_from_selected_equipment(greenhouse, operation_type, equipment_box, effect_spin);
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
            const QString file = QFileDialog::getSaveFileName(&window, "Выгрузить культуры", "crops_export.txt", "Текстовые файлы (*.txt)");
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

        const QString file = QFileDialog::getSaveFileName(&window, "Выгрузить весь склад", "storage.txt", "Текстовые файлы (*.txt)");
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

namespace {
struct ScheduleDialogControls {
    QFormLayout* form = nullptr;
    QLineEdit* name = nullptr;
    QComboBox* type = nullptr;
    QComboBox* bed = nullptr;
    QComboBox* equipment = nullptr;
    QDoubleSpinBox* first_run = nullptr;
    QDoubleSpinBox* interval = nullptr;
    QSpinBox* priority = nullptr;
    QDoubleSpinBox* effect = nullptr;
    QComboBox* ventilation_mode = nullptr;
    double energy_cost = 0.0;
};

void add_schedule_bed_options(const Greenhouse& greenhouse, const Bed* selected_bed,
                              QComboBox* bed_box) {
    int selected_index = 0;
    for (std::size_t index = 0; index < greenhouse.get_bed_count(); ++index) {
        const Bed* bed = greenhouse.get_bed(index);
        bed_box->addItem(QString("Грядка %1").arg(static_cast<qulonglong>(index + 1)),
                         static_cast<int>(index));
        if (bed == selected_bed) selected_index = static_cast<int>(index);
    }
    bed_box->setCurrentIndex(selected_index);
}

void update_schedule_energy_estimate(MainWindowState& state, ScheduleDialogControls& controls) {
    Greenhouse* greenhouse = state.model.greenhouse_;
    if (!greenhouse) {
        controls.energy_cost = 0.0;
        return;
    }
    const int equipment_index = controls.equipment->currentIndex() >= 0
        ? controls.equipment->currentData().toInt() : -1;
    const int bed_index = controls.bed->currentData().toInt();
    const Equipment* equipment = nullptr;
    const Bed* bed = nullptr;
    if (equipment_index >= 0 && static_cast<std::size_t>(equipment_index) < greenhouse->get_equipment_count())
        equipment = greenhouse->get_equipment(static_cast<std::size_t>(equipment_index));
    if (bed_index >= 0 && static_cast<std::size_t>(bed_index) < greenhouse->get_bed_count())
        bed = greenhouse->get_bed(static_cast<std::size_t>(bed_index));
    const double plant_count = bed ? static_cast<double>(bed->get_plant_count()) : 0.0;
    const double load_factor = 1.0 + plant_count * 0.01;
    controls.energy_cost = equipment ? equipment->get_energy_requirement() * load_factor : 0.0;

    if (!equipment) return;
    const QString operation_type = controls.type->currentData().toString();
    if (operation_type == "Fertilizer") {
        if (const auto* dispenser = dynamic_cast<const Fertilizer_equipment*>(equipment)) {
            controls.effect->setValue(dispenser->get_resource_consumption());
        }
        return;
    }
    if (operation_type == "Watering") {
        const auto* pump = dynamic_cast<const Watering_equipment*>(equipment);
        if (pump) controls.effect->setValue(pump->get_resource_consumption());
    }
}

bool validate_schedule_dialog(QDialog& dialog, const ScheduleDialogControls& controls) {
    if (controls.name->text().trimmed().isEmpty()) {
        QMessageBox::warning(&dialog, "Не указано название", "Введите название операции.");
        controls.name->setFocus();
        return false;
    }
    if (controls.first_run->value() < 1.0 || controls.first_run->value() > 300.0 ||
        controls.interval->value() < 1.0 || controls.interval->value() > 300.0) {
        QMessageBox::warning(&dialog, "Неверное расписание",
            "Время до запуска и период автооперации должны быть от 1 до 300 игровых часов.");
        return false;
    }
    return true;
}

void build_schedule_dialog(MainWindowState& state, QDialog& dialog,
                           ScheduleDialogControls& controls) {
    dialog.setWindowTitle("Создание автоматической операции");
    dialog.setMinimumWidth(500);
    controls.form = make_parent_owned<QFormLayout>(&dialog);
    controls.name = make_parent_owned<QLineEdit>("Автоматическая операция", &dialog);
    controls.name->setValidator(make_parent_owned<QRegularExpressionValidator>(
        QRegularExpression("^[А-Яа-яЁё0-9 _-]*$"), controls.name));

    controls.type = make_parent_owned<QComboBox>(&dialog);
    controls.type->addItem("Автополив", "Watering");
    controls.type->addItem("Автоудобрение", "Fertilizer");
    controls.type->addItem("Автовключение освещения", "LightingOn");
    controls.type->addItem("Автовыключение освещения", "LightingOff");
    controls.type->addItem("Управление вентиляцией", "VentilationControl");
    controls.type->addItem("Включение пассивного оборудования на время", "PassiveEquipmentOn");
    controls.type->addItem("Настройка температуры грядки", "TemperatureControl");
    controls.type->addItem("Настройка уровня CO₂ грядки", "CO2Control");

    controls.bed = make_parent_owned<QComboBox>(&dialog);
    add_schedule_bed_options(*state.model.greenhouse_, state.model.current_selected_bed_, controls.bed);
    controls.equipment = make_parent_owned<QComboBox>(&dialog);
    controls.first_run = make_parent_owned<QDoubleSpinBox>(&dialog);
    controls.first_run->setRange(1.0, 300.0);
    controls.first_run->setDecimals(1);
    controls.first_run->setValue(1.0);
    controls.first_run->setSuffix(" ч до следующего применения");
    controls.first_run->setToolTip("Через сколько игровых часов выполнить операцию после её включения.");

    controls.interval = make_parent_owned<QDoubleSpinBox>(&dialog);
    controls.interval->setRange(1.0, 300.0);
    controls.interval->setDecimals(1);
    controls.interval->setValue(24.0);
    controls.interval->setSuffix(" ч");
    controls.interval->setToolTip("Через сколько игровых часов повторять операцию после первого выполнения.");

    controls.priority = make_parent_owned<QSpinBox>(&dialog);
    controls.priority->setRange(0, 100);
    controls.priority->setValue(1);
    controls.ventilation_mode = make_parent_owned<QComboBox>(&dialog);
    controls.ventilation_mode->addItem("Включить", 1);
    controls.ventilation_mode->addItem("Выключить", 0);
    controls.form->addRow("Действие вентиляции:", controls.ventilation_mode);
    controls.ventilation_mode->setVisible(false);
    controls.effect = make_parent_owned<QDoubleSpinBox>(&dialog);
    controls.effect->setRange(1.0, 300.0);
    controls.effect->setDecimals(1);
    controls.effect->setValue(1.0);
    controls.effect->setSuffix(" ч");
    controls.effect->setToolTip("Длительность работы оборудования: от 1 до 300 игровых часов.");

    controls.form->addRow("Название:", controls.name);
    controls.form->addRow("Тип операции:", controls.type);
    controls.form->addRow("Целевая грядка:", controls.bed);
    controls.form->addRow("Оборудование:", controls.equipment);
    controls.form->addRow("До следующего применения:", controls.first_run);
    controls.form->addRow("Частота повторения:", controls.interval);
    controls.form->addRow("Приоритет (0–100):", controls.priority);
    controls.form->addRow("Эффект операции:", controls.effect);

    const auto refresh_options = [&state, &controls]() {
        const bool ventilation = controls.type->currentData().toString() == "VentilationControl";
        controls.ventilation_mode->setVisible(ventilation);
        if (QWidget* mode_label = controls.form->labelForField(controls.ventilation_mode))
            mode_label->setVisible(ventilation);
        populate_equipment_options(*state.model.greenhouse_, controls.equipment,
                                   controls.type, controls.effect, controls.form);
        controls.effect->setVisible(!ventilation);
        if (QWidget* effect_label = controls.form->labelForField(controls.effect))
            effect_label->setVisible(!ventilation);
        update_schedule_energy_estimate(state, controls);
    };
    QObject::connect(controls.type, QOverload<int>::of(&QComboBox::currentIndexChanged),
        &dialog, [refresh_options](int) { refresh_options(); });
    QObject::connect(controls.bed, QOverload<int>::of(&QComboBox::currentIndexChanged),
        &dialog, [&state, &controls](int) { update_schedule_energy_estimate(state, controls); });
    QObject::connect(controls.equipment, QOverload<int>::of(&QComboBox::currentIndexChanged),
        &dialog, [&state, &controls](int) { update_schedule_energy_estimate(state, controls); });
    refresh_options();

    auto* buttons = make_parent_owned<QDialogButtonBox>(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Создать операцию");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    controls.form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog,
        [&dialog, &controls]() {
            if (validate_schedule_dialog(dialog, controls)) dialog.accept();
        });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
}

bool selected_schedule_equipment_exists(const Greenhouse& greenhouse, int equipment_index) {
    if (equipment_index < 0 || static_cast<std::size_t>(equipment_index) >= greenhouse.get_equipment_count())
        return false;
    return greenhouse.get_equipment(static_cast<std::size_t>(equipment_index)) != nullptr;
}
}

void PersistenceController::on_add_schedule_operation_clicked(MainWindowCore& window) {
    Greenhouse* greenhouse = window.state().model.greenhouse_;
    if (!greenhouse || greenhouse->get_bed_count() == 0) {
        QMessageBox::warning(&window, "Нет грядок", "Сначала загрузите или создайте хотя бы одну грядку.");
        return;
    }

    QDialog dialog(&window);
    ScheduleDialogControls controls;
    build_schedule_dialog(window.state(), dialog, controls);
    if (dialog.exec() != QDialog::Accepted) return;

    const int bed_index = controls.bed->currentData().toInt();
    if (bed_index < 0 || static_cast<std::size_t>(bed_index) >= greenhouse->get_bed_count() ||
        !greenhouse->get_bed(static_cast<std::size_t>(bed_index))) {
        QMessageBox::warning(&window, "Грядка не выбрана", "Выберите существующую грядку.");
        return;
    }

    const int equipment_index = controls.equipment->currentData().toInt();
    if (!selected_schedule_equipment_exists(*greenhouse, equipment_index)) {
        QMessageBox::warning(&window, "Нет подходящего оборудования",
            "Для выбранного типа автооперации необходимо добавить на теплицу совместимое оборудование. Операция не создана.");
        return;
    }

    const ScheduleOperationConfig operation{
        controls.type->currentData().toString(), controls.name->text().trimmed(),
        bed_index, equipment_index,
        controls.type->currentData().toString() == "VentilationControl"
            ? controls.ventilation_mode->currentData().toDouble() : controls.effect->value(),
        controls.interval->value(),
        controls.first_run->value(), controls.energy_cost, controls.priority->value()};
    window.save_schedule_operation(operation);
}


void PersistenceController::on_edit_schedule_operation_clicked(MainWindowCore& window,
                                                                std::size_t operation_index) {
    auto& state = window.state();
    Greenhouse* greenhouse = state.model.greenhouse_;
    if (!greenhouse || operation_index >= state.model.schedule_.get_operation_count()) return;
    auto* existing = dynamic_cast<const Auto_operation*>(
        state.model.schedule_.get_operation(operation_index));
    if (!existing) return;

    QDialog dialog(&window);
    ScheduleDialogControls controls;
    build_schedule_dialog(state, dialog, controls);
    dialog.setWindowTitle("Изменение автоматической операции");
    controls.name->setText(QString::fromStdString(existing->get_name()));
    const QString stored_type = QString::fromStdString(existing->get_operation_type());
    QString existing_type = stored_type;
    if (existing_type == "VentilationOn" || existing_type == "VentilationOff") existing_type = "VentilationControl";
    if (const int type_index = controls.type->findData(existing_type); type_index >= 0)
        controls.type->setCurrentIndex(type_index);
    if (const int bed_index = controls.bed->findData(existing->get_bed_index());
        bed_index >= 0) controls.bed->setCurrentIndex(bed_index);
    // Смена типа обновляет список совместимого оборудования.
    if (const int equipment_index = controls.equipment->findData(existing->get_equipment_index());
        equipment_index >= 0) controls.equipment->setCurrentIndex(equipment_index);
    controls.first_run->setValue(existing->is_first_execution_pending()
        ? existing->get_first_run_delay()
        : std::max(0.0, existing->get_interval() - existing->get_elapsed_time()));
    controls.interval->setValue(existing->get_interval());
    controls.priority->setValue(existing->get_priority_level());
    controls.effect->setValue(existing->get_effect());
    if (existing_type == "VentilationControl") {
        const bool turn_on = stored_type == "VentilationOn" ||
            (stored_type != "VentilationOff" && existing->get_effect() >= 0.5);
        controls.ventilation_mode->setCurrentIndex(turn_on ? 0 : 1);
    }

    if (const auto* ok = dialog.findChild<QDialogButtonBox*>();
        ok && ok->button(QDialogButtonBox::Ok)) {
        ok->button(QDialogButtonBox::Ok)->setText("Сохранить изменения");
    }
    if (dialog.exec() != QDialog::Accepted) return;

    const int selected_bed = controls.bed->currentData().toInt();
    const int selected_equipment = controls.equipment->currentData().toInt();
    if (selected_bed < 0 || static_cast<std::size_t>(selected_bed) >= greenhouse->get_bed_count() ||
        !greenhouse->get_bed(static_cast<std::size_t>(selected_bed))) {
        QMessageBox::warning(&window, "Грядка не выбрана", "Выберите существующую грядку.");
        return;
    }
    if (!selected_schedule_equipment_exists(*greenhouse, selected_equipment)) {
        QMessageBox::warning(&window, "Нет подходящего оборудования",
            "Для выбранной операции требуется совместимое оборудование.");
        return;
    }
    const ScheduleOperationConfig config{
        controls.type->currentData().toString(), controls.name->text().trimmed(),
        selected_bed, selected_equipment,
        controls.type->currentData().toString() == "VentilationControl"
            ? controls.ventilation_mode->currentData().toDouble() : controls.effect->value(),
        controls.interval->value(),
        controls.first_run->value(), controls.energy_cost, controls.priority->value()};
    window.replace_schedule_operation(operation_index, config,
        existing->get_elapsed_time(), existing->is_first_execution_pending());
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
    else if (key == "enabled") record.enabled = std::stoi(std::string(value)) != 0;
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
    load_agronomist_fatigue(window.state(), values);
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
    std::set<std::string, std::less<>> agronomist_names;
    for (const auto& [name, fatigue] : window.state().runtime.agronomist_fatigue_points_) {
        Q_UNUSED(fatigue)
        agronomist_names.insert(name);
    }
    for (const auto& [name, rest_until] : window.state().runtime.agronomist_rest_until_) {
        Q_UNUSED(rest_until)
        agronomist_names.insert(name);
    }
    out << "agronomist_status_count=" << agronomist_names.size() << "\n";
    std::size_t status_index = 0;
    for (const auto& name : agronomist_names) {
        const QString prefix = QString("agronomist_status_%1_").arg(status_index++);
        const auto fatigue = window.state().runtime.agronomist_fatigue_points_.find(name);
        const auto rest = window.state().runtime.agronomist_rest_until_.find(name);
        out << prefix << "name=" << QString::fromStdString(name).toUtf8().toBase64() << "\n";
        out << prefix << "fatigue=" << (fatigue == window.state().runtime.agronomist_fatigue_points_.end() ? 0.0 : fatigue->second) << "\n";
        out << prefix << "rest_until=" << (rest == window.state().runtime.agronomist_rest_until_.end() ? 0.0 : rest->second) << "\n";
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
            << "enabled=" << (op->is_enabled() ? 1 : 0) << "\n"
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
    operation->set_enabled(record.enabled);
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
