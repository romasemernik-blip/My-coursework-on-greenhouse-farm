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
#include <array>
#include <QRandomGenerator>
#include <stdexcept>
#include <QStringList>
#include <QTextStream>
#include <functional>
#include <utility>
#include <vector>

namespace {
using Plant_state_snapshot = std::vector<std::pair<bool, bool>>;

void choose_daily_weather(MainWindowState& state) {
    const int day = static_cast<int>(std::fmod(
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

void update_daily_weather(MainWindowState& state, double simulated_hours,
                          const std::function<void(const QString&)>& log_message,
                          const std::function<void()>& refresh_weather) {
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
            const auto current_state = std::make_pair(plant->get_is_mature(), plant->get_is_dead());
            if (state_index < previous_states.size() && previous_states[state_index] != current_state) {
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

void MainWindow::on_game_tick() {
    try {
        const double previous_game_time = state_.model.time_manager_.get_total_hours();
        state_.model.time_manager_.tick(1.0);
        const double simulated_hours = state_.model.time_manager_.get_total_hours() - previous_game_time;
        if (simulated_hours > 0.0) {
            update_daily_weather(state_, simulated_hours,
                [this](const QString& message) { log(message); },
                [this]() { refresh_weather_visual(); });
            apply_weather_to_beds(state_, simulated_hours);

            std::size_t plant_count_before = 0;
            const Plant_state_snapshot previous_states = capture_plant_states(
                *state_.model.greenhouse_, plant_count_before);
            Simulation_service simulation_service;
            const auto tick_result = simulation_service.advance(*state_.model.greenhouse_,
                state_.model.schedule_, simulated_hours,
                state_.model.time_manager_.get_total_hours(), state_.model.is_bed_light_on_);

            if (plant_states_changed(*state_.model.greenhouse_, previous_states, plant_count_before)) {
                refresh_all_views();
            } else {
                refresh_plant_card_remaining_time(state_);
            }
            if (tick_result.sensor_updated || tick_result.repair_state_changed) refresh_equipment_view();
            for (const auto& equipment_name : tick_result.completed_repairs) {
                const QString name = QString::fromStdString(equipment_name);
                log("Ремонт оборудования «" + name + "» завершён.");
                log_business_action("Завершён ремонт оборудования «" + name + "»", "Агроном");
            }
            save_schedule_data();
        }

        state_.widgets.bottom_panel_->set_time_text(
            QString::fromStdString(state_.model.time_manager_.get_formatted_time()));
        state_.widgets.bottom_panel_->set_weather_text(
            "Погода: " + QString::fromStdString(state_.model.current_weather_->get_name()));
        refresh_weather_visual();
        refresh_selected_bed_widgets(state_);
        if (state_.widgets.tab_widget_->currentIndex() == 5) refresh_schedule_view();
        schedule_auto_save();
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Обновление симуляции");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Ошибка файловой системы в игровом цикле");
    } catch (const std::exception& error) {
        // Последняя граница обработки исключений Qt-таймера не позволяет
        // непредвиденной ошибке завершить игровой цикл.
        handle_exception(error, "Непредвиденная ошибка игрового цикла");
    } catch (...) {
        QMessageBox::critical(this, "Ошибка симуляции",
            "Произошла неизвестная ошибка. Работа программы продолжится; проверьте журнал событий.");
        log("ОШИБКА: неизвестное исключение в игровом цикле.");
    }
}

void MainWindow::on_speed_changed(int index) {
    bool is_admin = false;
    for (const auto& person : state_.model.humans_) {
        if (person && QString::fromStdString(person->get_full_name()) == state_.model.current_operator_name_) {
            const auto* op = dynamic_cast<const Operator*>(person.get());
            is_admin = op && op->get_access_level() >= 5; break;
        }
    }
    if (!is_admin) { state_.widgets.bottom_panel_->set_speed_multiplier(state_.model.time_manager_.get_speed_multiplier()); return; }
    static constexpr std::array<double, 14> speeds{
        0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0,
        20.0, 50.0, 100.0, 250.0, 500.0, 1000.0, 2500.0};
    if (index >= 0 && static_cast<std::size_t>(index) < speeds.size()) {
        const double selected_speed = speeds[static_cast<std::size_t>(index)];
        state_.model.time_manager_.set_speed_multiplier(selected_speed);
        state_.widgets.bottom_panel_->set_speed_text(QString("Скорость: x%1").arg(selected_speed));
    }
}

bool MainWindow::select_operator_dialog(bool is_startup) {
    const QString title = is_startup ? "Вход в систему" : "Смена оператора";
    const QString credentials_path = QDir(state_.paths.farm_data_directory_).filePath("auth.txt");
    Authorization_manager authorization(credentials_path.toUtf8().toStdString());
    auto is_admin = [](const Human* person) {
        const auto* op = dynamic_cast<const Operator*>(person);
        return op && op->get_access_level() >= 5;
    };

    const Human* bootstrap_admin = nullptr;
    bool admin_account_exists = false;
    for (const auto& person : state_.model.humans_) {
        if (!person || person->get_role() != "Operator") continue;
        if (is_admin(person.get())) {
            if (!bootstrap_admin) bootstrap_admin = person.get();
            if (authorization.has_account(person->get_full_name())) admin_account_exists = true;
        }
    }
    const bool bootstrap = !admin_account_exists && bootstrap_admin != nullptr;

    for (int attempt = 0; attempt < 4; ++attempt) {
    QDialog dialog(this);
    dialog.setWindowTitle(attempt == 0 ? title : title + QString(" — попытка %1 из 4").arg(attempt + 1));
    dialog.setModal(true);
    dialog.setMinimumWidth(390);
    auto* form = make_parent_owned<QFormLayout>(&dialog);
    auto* login_edit = make_parent_owned<QLineEdit>(&dialog);
    auto* password_edit = make_parent_owned<QLineEdit>(&dialog);
    password_edit->setEchoMode(QLineEdit::Password);
    login_edit->setPlaceholderText("Логин");
    password_edit->setPlaceholderText("Пароль");
    form->addRow("Логин:", login_edit);
    form->addRow("Пароль:", password_edit);
    QLineEdit* confirm_edit = nullptr;
    if (bootstrap) {
        confirm_edit = make_parent_owned<QLineEdit>(&dialog);
        confirm_edit->setEchoMode(QLineEdit::Password);
        confirm_edit->setPlaceholderText("Повторите пароль");
        form->addRow("Подтверждение:", confirm_edit);
        auto* hint = make_parent_owned<QLabel>("Первый вход: создайте учётную запись администратора.", &dialog);
        hint->setWordWrap(true);
        hint->setStyleSheet("color: #64748b;");
        form->addRow(hint);
    }
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(bootstrap ? "Создать и войти" : "Войти");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return false;

    const QString login = login_edit->text().trimmed();
    const QString password = password_edit->text();
    if (!QRegularExpression("^[A-Za-z0-9_.-]{3,32}$").match(login).hasMatch()) {
        QMessageBox::warning(this, "Ошибка входа", "Логин должен содержать 3–32 латинских символа, цифры или . _ -. Осталось попыток: " + QString::number(3 - attempt) + ".");
        continue;
    }

    std::string operator_name;
    bool authenticated = false;
    if (bootstrap) {
        if (password.size() < 8 || !confirm_edit || confirm_edit->text() != password) {
            QMessageBox::warning(this, "Ошибка создания учётной записи",
                "Пароль должен содержать не менее 8 символов, а оба поля пароля должны совпадать.");
            continue;
        }
        std::string error;
        if (!authorization.create_account(bootstrap_admin->get_full_name(), login.toUtf8().toStdString(),
                                          password.toUtf8().toStdString(), &error)) {
            QMessageBox::warning(this, "Не удалось создать учётную запись", QString::fromStdString(error));
            continue;
        }
        operator_name = bootstrap_admin->get_full_name();
        authenticated = true;
    } else {
        authenticated = authorization.authenticate_by_login(login.toUtf8().toStdString(),
                                                               password.toUtf8().toStdString(), &operator_name);
    }
    if (!authenticated) {
        QMessageBox::warning(this, "Ошибка авторизации", "Неверный логин или пароль. Осталось попыток: " + QString::number(3 - attempt) + ".");
        continue;
    }

    const Human* selected_person = nullptr;
    for (const auto& person : state_.model.humans_) {
        if (person && person->get_role() == "Operator" && person->get_full_name() == operator_name) {
            selected_person = person.get();
            break;
        }
    }
    if (!selected_person) {
        QMessageBox::warning(this, "Ошибка авторизации",
            "Учётная запись не связана с действующим оператором. Осталось попыток: " + QString::number(3 - attempt) + ".");
        continue;
    }
    state_.model.current_operator_name_ = QString::fromStdString(operator_name);
    const bool current_is_admin = is_admin(selected_person);
    if (state_.widgets.bottom_panel_) state_.widgets.bottom_panel_->set_speed_control_enabled(current_is_admin);
    state_.widgets.operator_label_->setText("Текущий оператор: " + state_.model.current_operator_name_ +
        (current_is_admin ? " (Администратор)" : ""));
    if (state_.model.sys_log_)
        state_.model.sys_log_->log("Успешная авторизация оператора: " + operator_name);
    return true;
    }
    QMessageBox::critical(this, "Доступ заблокирован", "Исчерпаны 4 попытки входа. Программа будет закрыта.");
    QCoreApplication::quit();
    return false;
}

void MainWindow::on_switch_operator_clicked() {
    if (select_operator_dialog(false)) {
        if (state_.model.act_log_) state_.model.act_log_->log_action("Система", "Все", "Смена оператора на: " + state_.model.current_operator_name_.toUtf8().toStdString());
        log("Смена оператора. Вы вошли как: " + state_.model.current_operator_name_);
        if (state_.model.sys_log_) state_.model.sys_log_->log("Смена активного пользователя: " + state_.model.current_operator_name_.toUtf8().toStdString());
        save_current_data(false);
    }
}

bool MainWindowCore::is_agronomist_repairing(const std::string& full_name) const {
    std::vector<Equipment*> equipment_items;
    for (std::size_t i = 0; state_.model.greenhouse_ && i < state_.model.greenhouse_->get_equipment_count(); ++i)
        equipment_items.push_back(state_.model.greenhouse_->get_equipment(i));
    return Equipment_repair_service{}.is_agronomist_busy(full_name, equipment_items);
}

bool MainWindow::assign_agronomist_dialog(QString* selected_name) {
    QStringList agronomists;
    for (const auto& person : state_.model.humans_) {
        if (person && person->get_role() == "Agronomist") {
            const std::string full_name = person->get_full_name();
            if (!is_agronomist_repairing(full_name)) agronomists << QString::fromStdString(full_name) + " (Агроном)";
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
    if (state_.model.act_log_) state_.model.act_log_->log_action("Агроном", selected.toUtf8().toStdString(), "Назначен ответственным за действие");
    log("Действие выполняет агроном: " + selected);
    return true;
}

