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
#include <array>
#include <QRandomGenerator>
#include <stdexcept>
#include <QStringList>
#include <QTextStream>
#include <string_view>
#include <functional>
#include <utility>
#include <vector>

namespace {
using Plant_state_snapshot = std::vector<std::pair<bool, bool>>;

void choose_daily_weather(MainWindowState& state) {
    const auto day = static_cast<int>(std::fmod(
        std::max(0.0, state.model.time_manager_.get_total_hours()) / 24.0, 360.0));
    const bool cold_season = day < 60 || day >= 300;
    const int choice = QRandomGenerator::system()->bounded(100);
    if (cold_season) {
        if (choice < 55) state.model.current_weather_ = std::make_unique<Clear>();
        else if (choice < 77) state.model.current_weather_ = std::make_unique<Rain>();
        else if (choice < 85) state.model.current_weather_ = std::make_unique<Storm>();
        else state.model.current_weather_ = std::make_unique<Snow>();
        return;
    }
    if (choice < 58) state.model.current_weather_ = std::make_unique<Clear>();
    else if (choice < 88) state.model.current_weather_ = std::make_unique<Rain>();
    else if (choice < 98) state.model.current_weather_ = std::make_unique<Storm>();
    else state.model.current_weather_ = std::make_unique<Snow>();
}

template <typename LogMessage, typename RefreshWeather>
void update_daily_weather(MainWindowState& state, double simulated_hours,
                          LogMessage&& log_message, RefreshWeather&& refresh_weather) {
    state.runtime.weather_timer_ += simulated_hours;
    while (state.runtime.weather_timer_ >= 24.0) {
        state.runtime.weather_timer_ -= 24.0;
        choose_daily_weather(state);
        log_message("Погода изменилась на: " + QString::fromStdString(state.model.current_weather_->get_name()));
        refresh_weather();
    }
}

void apply_weather_to_beds(MainWindowState& state, double simulated_hours) {
    for (std::size_t index = 0; index < state.model.greenhouse_->get_bed_count(); ++index) {
        Bed* bed = state.model.greenhouse_->get_bed(index);
        if (bed == nullptr) continue;
        const double moisture_delta = state.model.current_weather_->get_moisture_effect() * simulated_hours;
        bed->set_moisture(std::clamp(bed->get_moisture() + moisture_delta, 0.0, 100.0));
        bed->set_soil_ph(std::clamp(bed->get_soil_ph() +
            state.model.current_weather_->get_ph_effect() * simulated_hours, 0.0, 14.0));
        bed->set_weather_growth_factor(state.model.current_weather_->get_growth_modifier());
    }
}

Plant_state_snapshot capture_plant_states(const Greenhouse& greenhouse, std::size_t& plant_count) {
    Plant_state_snapshot states;
    plant_count = 0;
    for (std::size_t bed_index = 0; bed_index < greenhouse.get_bed_count(); ++bed_index) {
        const Bed* bed = greenhouse.get_bed(bed_index);
        if (bed == nullptr) continue;
        plant_count += bed->get_plant_count();
        for (std::size_t plant_index = 0; plant_index < bed->get_plant_count(); ++plant_index) {
            const Plant* plant = bed->get_plant(plant_index);
            if (plant != nullptr) states.emplace_back(plant->get_is_mature(), plant->get_is_dead());
        }
    }
    return states;
}

bool plant_states_changed(const Greenhouse& greenhouse,
                          const Plant_state_snapshot& previous_states,
                          std::size_t previous_count) {
    std::size_t current_count = 0;
    std::size_t state_index = 0;
    bool changed = false;
    for (std::size_t bed_index = 0; bed_index < greenhouse.get_bed_count(); ++bed_index) {
        const Bed* bed = greenhouse.get_bed(bed_index);
        if (bed == nullptr) continue;
        current_count += bed->get_plant_count();
        for (std::size_t plant_index = 0; plant_index < bed->get_plant_count(); ++plant_index) {
            const Plant* plant = bed->get_plant(plant_index);
            if (plant == nullptr) continue;
            if (const auto current_state = std::make_pair(plant->get_is_mature(), plant->get_is_dead());
                state_index < previous_states.size() && previous_states[state_index] != current_state) {
                changed = true;
            }
            ++state_index;
        }
    }
    return changed || current_count != previous_count;
}

void refresh_plant_card_remaining_time(MainWindowState& state) {
    QListWidget* catalog = state.widgets.plant_catalog_widget_;
    Greenhouse* greenhouse = state.model.greenhouse_;
    if (catalog == nullptr || greenhouse == nullptr) return;
    for (int row = 0; row < catalog->count(); ++row) {
        QListWidgetItem* item = catalog->item(row);
        if (item == nullptr) continue;
        const int bed_index = item->data(Qt::UserRole).toInt();
        const int plant_index = item->data(Qt::UserRole + 1).toInt();
        if (bed_index < 0 || plant_index < 0 ||
            static_cast<std::size_t>(bed_index) >= greenhouse->get_bed_count()) continue;
        const Bed* bed = greenhouse->get_bed(static_cast<std::size_t>(bed_index));
        const Plant* plant = bed != nullptr && static_cast<std::size_t>(plant_index) < bed->get_plant_count()
            ? bed->get_plant(static_cast<std::size_t>(plant_index)) : nullptr;
        if (plant == nullptr) continue;
        QString plant_state;
        if (plant->get_is_dead()) plant_state = "сгнило";
        else if (plant->get_is_mature()) plant_state = "взрослое растение — можно собрать";
        else plant_state = QString("до созревания %1 ч.").arg(
            static_cast<int>(std::ceil(plant->get_hours_until_mature())));
        item->setText(QString("Грядка %1 — %2 (%3)").arg(bed_index + 1)
            .arg(QString::fromStdString(plant->get_type()), plant_state));
    }
    const int selected_row = catalog->currentRow();
    if (selected_row >= 0) {
        catalog->setCurrentRow(-1);
        catalog->setCurrentRow(selected_row);
    }
}

void refresh_selected_bed_widgets(MainWindowState& state) {
    if (state.model.current_selected_bed_ == nullptr) return;
    state.model.is_bed_light_on_ = state.model.current_selected_bed_->get_lighting_on();
    if (state.widgets.beds_widget_ != nullptr) {
        state.widgets.beds_widget_->set_bed(state.model.current_selected_bed_,
            state.model.is_bed_light_on_, state.model.time_manager_.get_total_hours());
    }
    if (state.widgets.environment_indicators_ != nullptr) {
        const Bed& bed = *state.model.current_selected_bed_;
        state.widgets.environment_indicators_->set_values(
            bed.get_lighting_on() ? bed.get_light_intensity() : 0.0,
            bed.get_moisture(), bed.get_soil_ph(), bed.get_co2_level());
    }
}
}

namespace {
struct RuntimeTickCallbacks {
    std::function<void()> refresh_humans_view;
    std::function<void()> refresh_storage_view;
    std::function<void()> refresh_all_views;
    std::function<void()> refresh_equipment_view;
    std::function<void()> refresh_weather_visual;
    std::function<void()> refresh_schedule_view;
    std::function<void()> schedule_auto_save;
    std::function<void(const QString&)> log;
    std::function<void(const QString&, const QString&)> log_business_action;
    std::function<void(bool)> save_current_data;
    std::function<void()> save_schedule_data;
};

Storage* find_order_destination(MainWindowState& state, const std::string& warehouse_name) {
    if (warehouse_name == "Основной склад") return &state.model.storage_;
    const auto warehouse = std::find_if(state.model.additional_warehouses_.begin(),
        state.model.additional_warehouses_.end(), [&warehouse_name](const MainWindowWarehouse& item) {
            return item.name.toUtf8().toStdString() == warehouse_name;
        });
    return warehouse == state.model.additional_warehouses_.end()
        ? &state.model.storage_ : &warehouse->storage;
}

class RuntimeTickProcessor {
public:
    RuntimeTickProcessor(MainWindowState& state, RuntimeTickCallbacks callbacks)
        : state_(state), ui_(std::move(callbacks)) {}
    bool expire_agronomist_rests();
    void advance_agronomist_experience(double simulated_hours) const;
    void process_procurement_orders(double simulated_hours) const;
    void advance_greenhouse_simulation(double simulated_hours);
    void refresh_game_tick_views();
    void tick();
private:
    MainWindowState& state_;
    RuntimeTickCallbacks ui_;
};

bool RuntimeTickProcessor::expire_agronomist_rests() {
    const qint64 now_ms = QDateTime::currentMSecsSinceEpoch();
    bool changed = false;
    for (auto it = state_.runtime.agronomist_rest_until_.begin();
         it != state_.runtime.agronomist_rest_until_.end();) {
        if (it->second <= now_ms) {
            it = state_.runtime.agronomist_rest_until_.erase(it);
            changed = true;
        } else {
            ++it;
        }
    }
    return changed;
}

void RuntimeTickProcessor::advance_agronomist_experience(double simulated_hours) const {
    bool experience_changed = false;
    for (const auto& person : state_.model.humans_) {
        auto* agronomist = dynamic_cast<Agronomist*>(person.get());
        if (!agronomist) continue;
        const int previous_experience = agronomist->get_experience_years();
        agronomist->accrue_work_hours(simulated_hours);
        experience_changed = experience_changed || previous_experience != agronomist->get_experience_years();
    }
    if (experience_changed) ui_.refresh_humans_view();
}

void RuntimeTickProcessor::process_procurement_orders(double simulated_hours) const {
    bool changed = false;
    for (auto it = state_.runtime.procurement_orders_.begin(); it != state_.runtime.procurement_orders_.end();) {
        if (it->remaining_hours > 0.0) {
            it->remaining_hours = std::max(0.0, it->remaining_hours - simulated_hours);
        }
        if (it->remaining_hours > 0.0) {
            ++it;
            continue;
        }

        Storage* destination = find_order_destination(state_, it->destination_warehouse);
        if (destination->get_free_space() + 1e-9 < it->amount) {
            it->waiting_for_space = true;
            it->remaining_hours = 0.0;
            if (!it->wait_message_logged) {
                ui_.log("Поставка ожидает свободного места на складе. Агроном остаётся занятым приёмкой.");
                it->wait_message_logged = true;
            }
            ++it;
            continue;
        }

        destination->add(it->resource, it->amount);
        ui_.log(QString("Заказ доставлен: %1 кг ресурса «%2» на склад «%3». Агроном %4 вернулся.")
            .arg(it->amount, 0, 'f', 2).arg(QString::fromStdString(it->resource))
            .arg(QString::fromStdString(it->destination_warehouse))
            .arg(QString::fromStdString(it->agronomist)));
        ui_.log_business_action(QString("Принята поставка «%1», %2 кг; агроном: %3")
            .arg(QString::fromStdString(it->resource)).arg(it->amount, 0, 'f', 2)
            .arg(QString::fromStdString(it->agronomist)), "Агроном");
        it = state_.runtime.procurement_orders_.erase(it);
        changed = true;
    }
    if (!changed) return;
    ui_.refresh_storage_view();
    ui_.refresh_humans_view();
    ui_.save_current_data(false);
}

void RuntimeTickProcessor::advance_greenhouse_simulation(double simulated_hours) {
    std::size_t plant_count_before = 0;
    const Plant_state_snapshot previous_states = capture_plant_states(
        *state_.model.greenhouse_, plant_count_before);
    Simulation_service simulation_service;
    const auto tick_result = simulation_service.advance(*state_.model.greenhouse_,
        state_.model.schedule_, simulated_hours,
        state_.model.time_manager_.get_total_hours(), state_.model.is_bed_light_on_);

    if (plant_states_changed(*state_.model.greenhouse_, previous_states, plant_count_before)) {
        ui_.refresh_all_views();
    } else {
        refresh_plant_card_remaining_time(state_);
    }
    if (tick_result.sensor_updated || tick_result.repair_state_changed) ui_.refresh_equipment_view();
    if (tick_result.repair_state_changed) ui_.refresh_humans_view();
    for (const auto& equipment_name : tick_result.completed_repairs) {
        const QString name = QString::fromStdString(equipment_name);
        ui_.log("Ремонт оборудования «" + name + "» завершён.");
        ui_.log_business_action("Завершён ремонт оборудования «" + name + "»", "Агроном");
    }
    ui_.save_schedule_data();
}

void RuntimeTickProcessor::refresh_game_tick_views() {
    if (state_.widgets.bottom_panel_) {
        state_.widgets.bottom_panel_->set_time_text(
            QString::fromStdString(state_.model.time_manager_.get_formatted_time()));
        if (state_.model.current_weather_) {
            state_.widgets.bottom_panel_->set_weather_text(
                "Погода: " + QString::fromStdString(state_.model.current_weather_->get_name()));
        }
    }
    ui_.refresh_weather_visual();
    refresh_selected_bed_widgets(state_);
    if (!state_.runtime.agronomist_rest_until_.empty() || !state_.runtime.procurement_orders_.empty()) {
        ui_.refresh_humans_view();
    }
    if (!state_.runtime.procurement_orders_.empty()) ui_.refresh_storage_view();
    if (state_.widgets.tab_widget_ && state_.widgets.tab_widget_->currentIndex() == 5) ui_.refresh_schedule_view();
    ui_.schedule_auto_save();
}


void RuntimeTickProcessor::tick() {
    if (expire_agronomist_rests()) ui_.refresh_humans_view();
    const double previous_time = state_.model.time_manager_.get_total_hours();
    state_.model.time_manager_.tick(1.0);
    if (const double simulated_hours =
            state_.model.time_manager_.get_total_hours() - previous_time;
        simulated_hours > 0.0) {
        advance_agronomist_experience(simulated_hours);
        ui_.schedule_auto_save();
        update_daily_weather(state_, simulated_hours,
            [this](const QString& message) { ui_.log(message); },
            [this]() { ui_.refresh_weather_visual(); });
        apply_weather_to_beds(state_, simulated_hours);
        process_procurement_orders(simulated_hours);
        advance_greenhouse_simulation(simulated_hours);
    }
    refresh_game_tick_views();
}
}

void MainWindow::on_game_tick() {
    RuntimeTickCallbacks callbacks;
    callbacks.refresh_humans_view = [this]() { refresh_humans_view(); };
    callbacks.refresh_storage_view = [this]() { refresh_storage_view(); };
    callbacks.refresh_all_views = [this]() { refresh_all_views(); };
    callbacks.refresh_equipment_view = [this]() { refresh_equipment_view(); };
    callbacks.refresh_weather_visual = [this]() { refresh_weather_visual(); };
    callbacks.refresh_schedule_view = [this]() { refresh_schedule_view(); };
    callbacks.schedule_auto_save = [this]() { schedule_auto_save(); };
    callbacks.log = [this](const QString& message) { log(message); };
    callbacks.log_business_action = [this](const QString& action, const QString& role) { log_business_action(action, role); };
    callbacks.save_current_data = [this](bool show_message) { save_current_data(show_message); };
    callbacks.save_schedule_data = [this]() { save_schedule_data(); };
    RuntimeTickProcessor processor(state(), std::move(callbacks));
    try {
        processor.tick();
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Обновление симуляции");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Ошибка файловой системы в игровом цикле");
    } catch (const std::invalid_argument& error) {
        handle_exception(error, "Некорректные данные игрового цикла");
    } catch (const std::out_of_range& error) {
        handle_exception(error, "Числовое значение вне допустимого диапазона игрового цикла");
    }
}

void MainWindow::on_speed_changed(int index) {
    bool is_admin = false;
    for (const auto& person : state().model.humans_) {
        if (person && QString::fromStdString(person->get_full_name()) == state().model.current_operator_name_) {
            const auto* op = dynamic_cast<const Operator*>(person.get());
            is_admin = op && op->get_access_level() >= 5; break;
        }
    }
    if (!is_admin) { state().widgets.bottom_panel_->set_speed_multiplier(state().model.time_manager_.get_speed_multiplier()); return; }
    static constexpr std::array<double, 14> speeds{
        0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0,
        20.0, 50.0, 100.0, 250.0, 500.0, 1000.0, 2500.0};
    if (index >= 0 && static_cast<std::size_t>(index) < speeds.size()) {
        const double selected_speed = speeds[static_cast<std::size_t>(index)];
        state().model.time_manager_.set_speed_multiplier(selected_speed);
        state().widgets.bottom_panel_->set_speed_text(QString("Скорость: x%1").arg(selected_speed));
    }
}

namespace {
class OperatorLoginWorkflow {
public:
    OperatorLoginWorkflow(MainWindowState& state, QWidget* parent) : state_(state), parent_(parent) {}
    bool run(bool is_startup);
private:
    const Human* find_bootstrap_admin(bool& account_exists, const QString& credentials_path) const;
    bool show_operator_login_dialog(bool bootstrap, const QString& title, QString& login, QString& password) const;
    bool authenticate_operator_credentials(bool bootstrap, const Human* bootstrap_admin,
        const QString& login, const QString& password, std::string* operator_name) const;
    const Human* find_operator(std::string_view operator_name) const;
    bool ensure_greenhouse_access(const Human* selected_person, const std::string& operator_name);
    void set_authenticated_operator(const Human* selected_person, const std::string& operator_name);
    MainWindowState& state_;
    QWidget* parent_ = nullptr;
};

const Human* OperatorLoginWorkflow::find_bootstrap_admin(bool& account_exists, const QString& credentials_path) const {
    Authorization_manager authorization(credentials_path.toUtf8().toStdString());
    const Human* bootstrap_admin = nullptr;
    account_exists = false;
    for (const auto& person : state_.model.humans_) {
        if (!person || person->get_role() != "Operator") continue;
        if (const auto* operator_person = dynamic_cast<const Operator*>(person.get());
            !operator_person || operator_person->get_access_level() < 5) {
            continue;
        }
        if (!bootstrap_admin) bootstrap_admin = person.get();
        if (authorization.has_account(person->get_full_name())) account_exists = true;
    }
    return bootstrap_admin;
}

bool OperatorLoginWorkflow::show_operator_login_dialog(bool bootstrap, const QString& title,
                                             QString& login, QString& password) const {
    QDialog dialog(parent_);
    dialog.setWindowTitle(title);
    dialog.setModal(true);
    dialog.setMinimumWidth(390);
    auto* form = make_parent_owned<QFormLayout>(&dialog);
    auto* login_edit = make_parent_owned<QLineEdit>(&dialog);
    auto* password_edit = make_parent_owned<QLineEdit>(&dialog);
    password_edit->setEchoMode(QLineEdit::Password);
    password_edit->setMaxLength(50);
    login_edit->setMaxLength(20);
    login_edit->setValidator(make_parent_owned<QRegularExpressionValidator>(
        QRegularExpression("^[A-Za-z0-9_.-]{3,20}$"), login_edit));
    login_edit->setPlaceholderText("Логин (до 20 символов)");
    password_edit->setPlaceholderText("Пароль");
    form->addRow("Логин:", login_edit);
    form->addRow("Пароль:", password_edit);

    QLineEdit* confirm_edit = nullptr;
    if (bootstrap) {
        confirm_edit = make_parent_owned<QLineEdit>(&dialog);
        confirm_edit->setEchoMode(QLineEdit::Password);
        confirm_edit->setMaxLength(50);
        confirm_edit->setPlaceholderText("Повторите пароль");
        form->addRow("Подтверждение:", confirm_edit);
    }

    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(bootstrap ? "Создать и войти" : "Войти");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return false;
    login = login_edit->text().trimmed();
    password = password_edit->text();
    if (bootstrap && (!confirm_edit || confirm_edit->text() != password)) {
        QMessageBox::warning(parent_, "Ошибка создания учётной записи",
                             "Оба поля пароля должны совпадать.");
        login.clear();
        return true;
    }
    return true;
}

bool OperatorLoginWorkflow::authenticate_operator_credentials(bool bootstrap, const Human* bootstrap_admin,
        const QString& login, const QString& password, std::string* operator_name) const {
    const QString credentials_path = QDir(state_.paths.farm_data_directory_).filePath("auth.txt");
    Authorization_manager authorization(credentials_path.toUtf8().toStdString());
    if (bootstrap) {
        if (!bootstrap_admin || password.size() < 8 || password.size() > 50) return false;
        if (std::string error; !authorization.create_account(bootstrap_admin->get_full_name(),
                login.toUtf8().toStdString(), password.toUtf8().toStdString(), &error)) {
            QMessageBox::warning(parent_, "Не удалось создать учётную запись", QString::fromStdString(error));
            return false;
        }
        if (!authorization.authenticate_by_login(login.toUtf8().toStdString(),
                password.toUtf8().toStdString(), operator_name)) {
            QMessageBox::critical(parent_, "Ошибка проверки учётной записи",
                "Учётная запись была сохранена, но контрольный вход не прошёл. Повторите создание учётной записи.");
            return false;
        }
        return true;
    }
    return authorization.authenticate_by_login(login.toUtf8().toStdString(),
                                                password.toUtf8().toStdString(), operator_name);
}

const Human* OperatorLoginWorkflow::find_operator(std::string_view operator_name) const {
    for (const auto& person : state_.model.humans_) {
        if (person && person->get_role() == "Operator" && person->get_full_name() == operator_name) {
            return person.get();
        }
    }
    return nullptr;
}

bool OperatorLoginWorkflow::ensure_greenhouse_access(const Human* selected_person, const std::string& operator_name) {
    const std::size_t active_index = state_.model.greenhouse_manager_.active_index();
    if (active_index >= state_.model.greenhouse_manager_.all().size()) return true;
    if (const std::string_view owner = state_.model.greenhouse_manager_.owner_at(active_index);
        !owner.empty()) {
        if (owner == operator_name) return true;
        QMessageBox::warning(parent_, "Доступ к теплице запрещён",
            "Эта теплица закреплена за оператором «" + QString::fromUtf8(owner.data(), static_cast<int>(owner.size())) +
            "». Войти в неё под другим оператором нельзя.");
        return false;
    }
    if (const auto* operator_person = dynamic_cast<const Operator*>(selected_person);
        !operator_person || operator_person->get_access_level() < 5) {
        QMessageBox::warning(parent_, "Доступ к теплице запрещён",
            "У этой теплицы ещё не назначен владелец. Закрепить её за собой может только администратор.");
        return false;
    }
    state_.model.greenhouse_manager_.assign_owner(active_index, operator_name);
    state_.model.greenhouse_manager_.save_manifest(state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
    if (state_.model.sys_log_) state_.model.sys_log_->log("Теплица закреплена за оператором: " + operator_name);
    return true;
}

void OperatorLoginWorkflow::set_authenticated_operator(const Human* selected_person, const std::string& operator_name) {
    state_.model.current_operator_name_ = QString::fromStdString(operator_name);
    const auto* operator_person = dynamic_cast<const Operator*>(selected_person);
    const bool is_admin = operator_person && operator_person->get_access_level() >= 5;
    if (state_.widgets.bottom_panel_) state_.widgets.bottom_panel_->set_speed_control_enabled(is_admin);
    if (state_.widgets.operator_label_) {
        state_.widgets.operator_label_->setText("Текущий оператор: " + state_.model.current_operator_name_ +
            (is_admin ? " (Администратор)" : ""));
    }
    if (state_.model.sys_log_) state_.model.sys_log_->log("Успешная авторизация оператора: " + operator_name);
}

bool OperatorLoginWorkflow::run(bool is_startup) {
    const QString title = is_startup ? "Вход в систему" : "Смена оператора";
    const QString credentials_path = QDir(state_.paths.farm_data_directory_).filePath("auth.txt");
    bool admin_account_exists = false;
    const Human* bootstrap_admin = find_bootstrap_admin(admin_account_exists, credentials_path);
    const bool bootstrap = !admin_account_exists && bootstrap_admin != nullptr;

    for (int attempt = 0; ; ++attempt) {
        QString login;
        QString password;
        if (const QString attempt_title = attempt == 0 ? title : title + QString(" — попытка %1").arg(attempt + 1);
            !show_operator_login_dialog(bootstrap, attempt_title, login, password)) {
            return false;
        }
        if (login.isEmpty()) continue;
        if (!QRegularExpression("^[A-Za-z0-9_.-]{3,20}$").match(login).hasMatch()) {
            QMessageBox::warning(parent_, "Ошибка входа", "Логин должен содержать 3–20 допустимых символов.");
            continue;
        }
        if (bootstrap && (password.size() < 8 || password.size() > 50)) {
            QMessageBox::warning(parent_, "Ошибка создания учётной записи", "Пароль должен содержать от 8 до 50 символов.");
            continue;
        }
        std::string operator_name;
        if (!authenticate_operator_credentials(bootstrap, bootstrap_admin, login, password, &operator_name)) {
            QMessageBox::warning(parent_, "Ошибка авторизации", "Не удалось подтвердить логин и пароль. Проверьте данные и повторите попытку.");
            continue;
        }
        const Human* selected_person = find_operator(operator_name);
        if (!selected_person) {
            QMessageBox::warning(parent_, "Ошибка авторизации", "Учётная запись не связана с действующим оператором.");
            continue;
        }
        if (!ensure_greenhouse_access(selected_person, operator_name)) continue;
        set_authenticated_operator(selected_person, operator_name);
        return true;
    }
}

}

bool MainWindow::select_operator_dialog(bool is_startup) {
    OperatorLoginWorkflow workflow(state(), this);
    return workflow.run(is_startup);
}

void MainWindow::on_switch_operator_clicked() {
    if (select_operator_dialog(false)) {
        if (state().model.act_log_) state().model.act_log_->log_action("Система", "Все", "Смена оператора на: " + state().model.current_operator_name_.toUtf8().toStdString());
        log("Смена оператора. Вы вошли как: " + state().model.current_operator_name_);
        if (state().model.sys_log_) state().model.sys_log_->log("Смена активного пользователя: " + state().model.current_operator_name_.toUtf8().toStdString());
        save_current_data(false);
    }
}

int MainWindowRuntimeSupport::agronomist_rest_seconds(const MainWindowState& state,
                                                        const std::string& full_name) {
    const auto found = state.runtime.agronomist_rest_until_.find(full_name);
    if (found == state.runtime.agronomist_rest_until_.end()) return 0;
    const qint64 remaining_ms = found->second - QDateTime::currentMSecsSinceEpoch();
    return remaining_ms > 0 ? static_cast<int>((remaining_ms + 999) / 1000) : 0;
}

void MainWindowRuntimeSupport::register_agronomist_action(MainWindowCore& window,
        MainWindowState& state, const std::string& full_name) {
    if (full_name.empty()) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    auto& actions = state.runtime.agronomist_action_times_[full_name];
    actions.erase(std::remove_if(actions.begin(), actions.end(), [now](qint64 time) {
        return now - time > 60000;
    }), actions.end());
    actions.push_back(now);
    if (constexpr std::size_t maximum_actions_in_window = 8;
        actions.size() >= maximum_actions_in_window) {
        state.runtime.agronomist_rest_until_[full_name] = now + 180000;
        actions.clear();
        window.log("Агроном " + QString::fromStdString(full_name) +
            " выполнил слишком много действий подряд. Назначен отдых на 3 минуты.");
    }
    window.refresh_humans_view();
}

bool MainWindowRuntimeSupport::is_agronomist_repairing(const MainWindowState& state,
                                                        const std::string& full_name) {
    if (agronomist_rest_seconds(state, full_name) > 0) return true;
    std::vector<Equipment*> equipment_items;
    for (std::size_t i = 0; state.model.greenhouse_ &&
         i < state.model.greenhouse_->get_equipment_count(); ++i) {
        equipment_items.push_back(state.model.greenhouse_->get_equipment(i));
    }
    for (const auto& order : state.runtime.procurement_orders_) {
        if (order.agronomist == full_name) return true;
    }
    return Equipment_repair_service{}.is_agronomist_busy(full_name, equipment_items);
}

bool MainWindowRuntimeSupport::ensure_bed_agronomist_available(MainWindowCore& window,
        MainWindowState& state, Bed* bed) {
    if (bed == nullptr) return false;
    const std::string assigned = bed->get_agronomist_name();
    if (!assigned.empty() && !is_agronomist_repairing(state, assigned)) return true;
    QStringList available;
    for (const auto& person : state.model.humans_) {
        if (person && person->get_role() == "Agronomist" &&
            !is_agronomist_repairing(state, person->get_full_name())) {
            available << QString::fromStdString(person->get_full_name());
        }
    }
    if (available.isEmpty()) {
        QMessageBox::warning(&window, "Нет свободных агрономов",
            "Все агрономы заняты ремонтом или отдыхают. Повторите операцию позже.");
        return false;
    }
    bool ok = false;
    const QString selected = QInputDialog::getItem(&window, "Выбор свободного агронома",
        assigned.empty() ? "Выберите агронома для этой грядки:" :
            "Ответственный агроном занят. Выберите доступного агронома:",
        available, 0, false, &ok);
    if (!ok || selected.isEmpty()) return false;
    bed->set_agronomist_name(selected.toUtf8().toStdString());
    if (state.model.act_log_) {
        state.model.act_log_->log_action("Агроном", selected.toUtf8().toStdString(),
            "Назначен вместо занятого агронома для грядки");
    }
    window.log("Для грядки назначен свободный агроном: " + selected);
    return true;
}

bool MainWindow::assign_agronomist_dialog(QString* selected_name) {
    QStringList agronomists;
    for (const auto& person : state().model.humans_) {
        if (person && person->get_role() == "Agronomist") {
            const std::string full_name = person->get_full_name();
            if (!MainWindowRuntimeSupport::is_agronomist_repairing(state(), full_name)) agronomists << QString::fromStdString(full_name) + " (Агроном)";
        }
    }

    if (agronomists.isEmpty()) {
        QMessageBox::warning(this, "Нет агрономов",
            "В загруженных исходных данных нет агрономов. Добавьте агронома через найм персонала.");
        return false;
    }

    bool ok = false;
    const QString selected = QInputDialog::getItem(this, "Назначение агронома",
        "Выберите агронома из загруженного персонала:", agronomists, 0, false, &ok);
    if (!ok || selected.isEmpty()) return false;

    if (selected_name) *selected_name = selected.section(" (", 0, 0);
    if (state().model.act_log_) state().model.act_log_->log_action("Агроном", selected.toUtf8().toStdString(), "Назначен ответственным за действие");
    log("Действие выполняет агроном: " + selected);
    return true;
}

