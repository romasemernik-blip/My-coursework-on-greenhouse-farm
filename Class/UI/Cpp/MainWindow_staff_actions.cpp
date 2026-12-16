#include "Class/UI/Header/MainWindow_validation.h"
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
#include <random>
#include <stdexcept>
#include <string_view>
#include <QStringList>
#include <utility>
#include <QTextStream>



namespace {
bool is_current_operator_admin(const std::vector<std::unique_ptr<Human>>& humans,
                               const QString& current_operator) {
    const auto person = std::find_if(humans.begin(), humans.end(), [&current_operator](const auto& candidate) {
        return candidate && QString::fromStdString(candidate->get_full_name()) == current_operator;
    });
    const auto* op = person == humans.end() ? nullptr : dynamic_cast<const Operator*>(person->get());
    return op && op->get_access_level() >= 5;
}

struct EmployeeFormFields {
    const QLineEdit* first;
    const QLineEdit* last;
    const QComboBox* role;
    const QLineEdit* login;
    const QLineEdit* password;
    const QLineEdit* confirmation;
    const QSpinBox* birth;
    const QSpinBox* start;
    const QSpinBox* experience;
};

struct NewEmployeeData {
    bool current_user_is_admin;
    const QComboBox* role;
    const QLineEdit* first;
    const QLineEdit* last;
    const QLineEdit* middle;
    const QComboBox* gender;
    const QComboBox* shift;
    const QSpinBox* access;
    const QSpinBox* birth;
    const QSpinBox* start;
    const QSpinBox* experience;
    const QLineEdit* login;
    const QLineEdit* password;
};

struct EmployeeEditData {
    int human_index;
    const Human* person;
    const Operator* operator_person;
    const Agronomist* agronomist_person;
    const QLineEdit* first;
    const QLineEdit* last;
    const QLineEdit* middle;
    const QSpinBox* birth;
    const QSpinBox* start_year;
    const QSpinBox* experience;
    const QSpinBox* access;
};

struct EmployeeProfileData {
    Human* person;
    Agronomist* agronomist_person;
    Operator* operator_person;
    const QLineEdit* first;
    const QLineEdit* last;
    const QLineEdit* middle;
    const QComboBox* gender;
    const QSpinBox* birth;
    const QSpinBox* start_year;
    const QSpinBox* experience;
    const QComboBox* shift;
    const QSpinBox* access;
};

struct EmployeeRoleWidgets {
    const QComboBox* role;
    QWidget* shift;
    QWidget* access;
    QWidget* start_year;
    QWidget* experience;
    QWidget* login;
    QWidget* password;
    QWidget* confirmation;
    const QFormLayout* form;
};

bool validate_operator_form(QWidget* parent, const QLineEdit* login,
                             const QLineEdit* password, const QLineEdit* confirmation) {
    const QString login_text = login->text().trimmed();
    const bool valid_login = QRegularExpression("^[A-Za-z0-9_.-]{3,20}$").match(login_text).hasMatch();
    if (const bool valid_password = main_window_validation::is_valid_password_text(password->text());
        valid_login && valid_password && password->text() == confirmation->text()) return true;
    QMessageBox::warning(parent, "Данные учётной записи",
        "Логин — 3–20 допустимых символов; пароль — 8–50 символов (латиница, цифры, !@#$%^&*()_+=.,:;?-). Пробелы не допускаются.");
    return false;
}

bool validate_birth_year(QWidget* parent, const QSpinBox* birth) {
    if (birth->value() >= 1950 && birth->value() <= QDate::currentDate().year() - 18) return true;
    QMessageBox::warning(parent, "Неверный год рождения",
        QString("Введите год от 1950 до %1.").arg(QDate::currentDate().year() - 18));
    return false;
}

bool validate_agronomist_years(QWidget* parent, const QSpinBox* birth,
                                const QSpinBox* start, const QSpinBox* experience) {
    if (const bool valid = start->value() >= birth->value() + 18 &&
        start->value() <= QDate::currentDate().year() && experience->value() >= 0 &&
        experience->value() <= QDate::currentDate().year() - start->value(); valid) return true;
    QMessageBox::warning(parent, "Некорректные данные агронома", "Проверьте год начала работы и стаж в годах.");
    return false;
}

bool validate_new_employee_form(QDialog* dialog, const EmployeeFormFields& fields) {
    if (fields.first->text().trimmed().isEmpty() || fields.last->text().trimmed().isEmpty()) {
        QMessageBox::warning(dialog, "Не заполнены данные", "Имя и фамилия обязательны.");
        return false;
    }
    if (fields.role->currentData().toString() == "Operator" &&
        !validate_operator_form(dialog, fields.login, fields.password, fields.confirmation)) return false;
    if (!validate_birth_year(dialog, fields.birth)) return false;
    if (fields.role->currentData().toString() == "Agronomist" &&
        !validate_agronomist_years(dialog, fields.birth, fields.start, fields.experience)) return false;
    return true;
}

bool employee_owns_greenhouse(const Greenhouse_manager& manager, const QString& full_name,
                              QString* greenhouse_name) {
    const std::string owner = full_name.toUtf8().toStdString();
    const auto entry = std::find_if(manager.all().begin(), manager.all().end(), [&owner](const Greenhouse_entry& item) {
        return item.owner_operator == owner;
    });
    if (entry == manager.all().end()) return false;
    if (greenhouse_name) *greenhouse_name = QString::fromStdString(entry->name);
    return true;
}

bool agronomist_has_active_repair(const Greenhouse_manager& manager, const std::string& employee_name) {
    for (std::size_t greenhouse_index = 0; greenhouse_index < manager.all().size(); ++greenhouse_index) {
        const Greenhouse* greenhouse = manager.model_at(greenhouse_index);
        if (!greenhouse) continue;
        for (std::size_t equipment_index = 0; equipment_index < greenhouse->get_equipment_count(); ++equipment_index) {
            const Equipment* equipment = greenhouse->get_equipment(equipment_index);
            if (!equipment || !equipment->get_repair_in_progress()) continue;
            const auto& assigned = equipment->get_repair_agronomists();
            if (std::find(assigned.begin(), assigned.end(), employee_name) != assigned.end()) return true;
        }
    }
    return false;
}

void clear_agronomist_bed_assignments(Greenhouse_manager& manager, std::string_view employee_name_view) {
    const std::string employee_name(employee_name_view);
    for (std::size_t greenhouse_index = 0; greenhouse_index < manager.all().size(); ++greenhouse_index) {
        Greenhouse* greenhouse = manager.model_at(greenhouse_index);
        if (!greenhouse) continue;
        for (std::size_t bed_index = 0; bed_index < greenhouse->get_bed_count(); ++bed_index) {
            Bed* bed = greenhouse->get_bed(bed_index);
            if (bed && bed->get_agronomist_name() == employee_name) bed->set_agronomist_name("");
        }
    }
}

void cancel_agronomist_orders(MainWindowState& state, const std::string& employee_name) {
    auto& orders = state.runtime.procurement_orders_;
    orders.erase(std::remove_if(orders.begin(), orders.end(), [&employee_name](const auto& order) {
        return order.agronomist == employee_name;
    }), orders.end());
}

bool validate_employee_removal(QWidget* parent, const MainWindowState& state, const Human* person,
                               QString& full_name) {
    if (!person) return false;
    full_name = QString::fromStdString(person->get_full_name());
    if (full_name == state.model.current_operator_name_) {
        QMessageBox::warning(parent, "Нельзя удалить себя",
            "Нельзя удалить учётную запись администратора, под которой выполнен вход.");
        return false;
    }
    if (QString owned_greenhouse;
        employee_owns_greenhouse(state.model.greenhouse_manager_, full_name, &owned_greenhouse)) {
        QMessageBox::warning(parent, "Оператор владеет теплицей",
            "Нельзя удалить оператора, за которым закреплена теплица «" + owned_greenhouse +
            "». Владелец теплицы не меняется.");
        return false;
    }
    if (person->get_role() == "Agronomist" &&
        agronomist_has_active_repair(state.model.greenhouse_manager_, person->get_full_name())) {
        QMessageBox::warning(parent, "Сотрудник занят",
            "Нельзя удалить агронома во время ремонта оборудования. Дождитесь завершения ремонта.");
        return false;
    }
    return QMessageBox::question(parent, "Удаление сотрудника",
        QString("Удалить сотрудника «%1»? Это действие нельзя отменить.").arg(full_name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

bool has_duplicate_employee_name(const std::vector<std::unique_ptr<Human>>& humans,
                                 int current_index, const QString& proposed_name) {
    for (std::size_t index = 0; index < humans.size(); ++index) {
        if (static_cast<int>(index) == current_index || !humans[index]) continue;
        if (QString::fromStdString(humans[index]->get_full_name())
                .compare(proposed_name, Qt::CaseInsensitive) == 0) return true;
    }
    return false;
}


bool confirm_current_operator_identity(MainWindow& window,
        const Authorization_manager& authorization, const std::string& full_name) {
    bool login_ok = false;
    const QString login = QInputDialog::getText(&window, "Подтверждение владельца теплицы",
        "Введите текущий логин этого оператора:", QLineEdit::Normal, QString(), &login_ok).trimmed();
    if (!login_ok || login.isEmpty()) return false;
    bool password_ok = false;
    const QString password = QInputDialog::getText(&window, "Подтверждение владельца теплицы",
        "Введите текущий пароль этого оператора:", QLineEdit::Password, QString(), &password_ok);
    if (!password_ok || password.isEmpty()) return false;
    if (authorization.authenticate(full_name, login.toUtf8().toStdString(),
                                    password.toUtf8().toStdString())) return true;
    QMessageBox::warning(&window, "Проверка не пройдена",
        "Пароль текущего оператора не подтверждён. Данные оператора и владелец теплицы не изменены.");
    return false;
}

bool save_operator_credentials(MainWindow& window, const Authorization_manager& authorization,
        const std::string& old_full_name, const std::string& new_full_name,
        const std::string& new_login, const std::string& new_password) {
    if (!new_password.empty() && !main_window_validation::is_valid_password_text(
            QString::fromUtf8(new_password.data(), static_cast<int>(new_password.size())))) {
        QMessageBox::warning(&window, "Некорректный пароль",
            "Пароль должен содержать 8–50 символов: латинские буквы, цифры и допустимые знаки пунктуации.");
        return false;
    }
    if (authorization.has_account(old_full_name)) {
        if (old_full_name == new_full_name && new_login.empty() && new_password.empty()) return true;
        if (std::string auth_error; !authorization.rename_account(old_full_name, new_full_name,
                new_login, new_password, &auth_error)) {
            QMessageBox::warning(&window, "Учётная запись не изменена", QString::fromStdString(auth_error));
            return false;
        }
        return true;
    }
    if (new_login.empty() && new_password.empty()) return true;
    if (std::string auth_error; !authorization.create_account(new_full_name, new_login,
            new_password, &auth_error)) {
        QMessageBox::warning(&window, "Учётная запись не создана", QString::fromStdString(auth_error));
        return false;
    }
    return true;
}

void update_greenhouse_owner(MainWindowState& state, const std::string& old_full_name,
                             const std::string& new_full_name) {
    if (old_full_name == new_full_name) return;
    state.model.greenhouse_manager_.rename_owner(old_full_name, new_full_name);
    state.model.greenhouse_manager_.save_manifest(
        state.paths.greenhouse_registry_path_.toUtf8().toStdString());
    if (state.model.current_operator_name_ == QString::fromStdString(old_full_name))
        state.model.current_operator_name_ = QString::fromStdString(new_full_name);
}

bool update_operator_account(MainWindow& window, MainWindowState& state,
                             const Operator* operator_person, const QLineEdit* account_login,
                             const QLineEdit* account_password, const std::string& old_full_name,
                             const std::string& new_full_name) {
    if (!operator_person) return true;
    Authorization_manager authorization(
        QDir(state.paths.farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
    if (const bool is_current_operator =
            QString::fromStdString(old_full_name) == state.model.current_operator_name_;
        is_current_operator && !confirm_current_operator_identity(window, authorization, old_full_name)) {
        return false;
    }
    const std::string new_login = account_login
        ? account_login->text().trimmed().toUtf8().toStdString() : std::string();
    if (const std::string new_password = account_password
            ? account_password->text().toUtf8().toStdString() : std::string();
        !save_operator_credentials(window, authorization, old_full_name, new_full_name,
                                   new_login, new_password)) {
        return false;
    }
    update_greenhouse_owner(state, old_full_name, new_full_name);
    return true;
}



void persist_new_employee(MainWindow& window, MainWindowState& state,
                          const NewEmployeeData& data) {
    try {
        const std::string first = data.first->text().trimmed().toUtf8().toStdString();
        const std::string last = data.last->text().trimmed().toUtf8().toStdString();
        const std::string middle = data.middle->text().trimmed().toUtf8().toStdString();
        const std::string gender = data.gender->currentData().toString().toUtf8().toStdString();
        const auto birth = static_cast<std::size_t>(data.birth->value());

        Human_factory human_factory;
        std::unique_ptr<Human> new_person;
        if (data.role->currentData().toString() == "Operator") {
            if (!data.current_user_is_admin) {
                QMessageBox::warning(&window, "Недостаточно прав", "Добавлять операторов может только оператор-администратор (уровень доступа 5).");
                return;
            }
            new_person = human_factory.create_operator(first, last, middle, birth, gender,
                data.shift->currentData().toString().toUtf8().toStdString(), data.access->value());
        } else {
            new_person = human_factory.create_agronomist(first, last, middle, birth, gender,
                data.start->value(), data.experience->value());
        }

        const QString hired_name = QString::fromStdString(new_person->get_full_name());
        const QString hired_role = data.role->currentText();
        if (new_person->get_role() == "Operator") {
            Authorization_manager authorization(QDir(state.paths.farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
            if (std::string auth_error; !authorization.create_account(
                    hired_name.toUtf8().toStdString(),
                    data.login->text().trimmed().toUtf8().toStdString(),
                    data.password->text().toUtf8().toStdString(), &auth_error)) {
                QMessageBox::warning(&window, "Ошибка учётной записи", QString::fromStdString(auth_error));
                return;
            }
        }
        state.model.humans_.push_back(std::move(new_person));

        // Сразу сохраняем список кадров в тот же humans.txt, откуда он был загружен.
        if (!state.paths.current_save_folder_.isEmpty()) {
            Human_loader::save(state.paths.farm_humans_path_.toUtf8().toStdString(), state.model.humans_);
        }

        window.log(QString("Нанят новый сотрудник: %1 (%2). Данные сохранены.").arg(hired_name, hired_role));
        window.log_business_action(QString("Найм сотрудника: %1 (%2)").arg(hired_name, hired_role), "Администратор");
        if (state.model.act_log_) state.model.act_log_->log_action("Оператор", state.model.current_operator_name_.toUtf8().toStdString(),
            "Найм нового сотрудника: " + hired_name.toUtf8().toStdString() + " (" + hired_role.toUtf8().toStdString() + ")");
        if (state.model.sys_log_) state.model.sys_log_->log("В штат добавлен сотрудник: " + hired_name.toUtf8().toStdString() + " / " + hired_role.toUtf8().toStdString());
        window.refresh_humans_view();
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_exception& error) {
        QMessageBox::critical(&window, "Ошибка найма", QString("Не удалось создать или сохранить сотрудника: %1").arg(error.what()));
        window.handle_exception(error, "Найм нового сотрудника");
    } catch (const std::filesystem::filesystem_error& error) {
        window.handle_exception(error, "Найм нового сотрудника: ошибка пути");
    }
}


bool validate_employee_edit(MainWindow& window, const MainWindowState& state,
        const EmployeeEditData& data, QString* proposed_full_name) {
    if (data.first->text().trimmed().isEmpty() || data.last->text().trimmed().isEmpty()) {
        QMessageBox::warning(&window, "Проверка данных", "Имя и фамилия обязательны.");
        return false;
    }
    if (data.agronomist_person && (data.start_year->value() < data.birth->value() + 18 ||
        data.start_year->value() > QDate::currentDate().year() ||
        data.experience->value() < 0 || data.experience->value() > 100)) {
        QMessageBox::warning(&window, "Некорректные данные агронома",
            "Проверьте год начала работы и стаж в годах.");
        return false;
    }
    const QString full_name = (data.first->text().trimmed() + " " + data.last->text().trimmed() +
        (data.middle->text().trimmed().isEmpty() ? QString() : " " + data.middle->text().trimmed())).simplified();
    if (has_duplicate_employee_name(state.model.humans_, data.human_index, full_name)) {
        QMessageBox::warning(&window, "Сотрудник уже существует",
            "Сотрудник с таким ФИО уже есть в списке.");
        return false;
    }
    if (const bool editing_current_operator = data.operator_person &&
        QString::fromStdString(data.person->get_full_name()) == state.model.current_operator_name_;
        editing_current_operator && data.access && data.access->value() < 5) {
        QMessageBox::warning(&window, "Ограничение прав",
            "Нельзя понизить уровень доступа текущего главного оператора ниже 5.");
        return false;
    }
    *proposed_full_name = full_name;
    return true;
}

void persist_employee_profile(MainWindow& window, MainWindowState& state,
        const EmployeeProfileData& data) {
    data.person->set_first_name(data.first->text().trimmed().toUtf8().toStdString());
    data.person->set_last_name(data.last->text().trimmed().toUtf8().toStdString());
    data.person->set_middle_name(data.middle->text().trimmed().toUtf8().toStdString());
    data.person->set_gender(data.gender->currentData().toString().toUtf8().toStdString());
    if (data.agronomist_person) {
        data.agronomist_person->set_agronomist_data(static_cast<std::size_t>(data.birth->value()),
                                                data.start_year->value(), data.experience->value());
    } else {
        data.person->set_birth_date(static_cast<std::size_t>(data.birth->value()));
    }
    if (data.operator_person) {
        data.operator_person->set_shift(data.shift->currentData().toString().toUtf8().toStdString());
        data.operator_person->set_access_level(data.access->value());
    }
    try {
        Human_loader::save(state.paths.farm_humans_path_.toUtf8().toStdString(), state.model.humans_);
        if (state.widgets.operator_label_ && data.operator_person) {
            state.widgets.operator_label_->setText(
                "Текущий оператор: " + state.model.current_operator_name_ + " (Администратор)");
        }
        window.refresh_humans_view();
        window.log("Кадровые данные сотрудника изменены администратором.");
        window.log_business_action("Изменены кадровые данные сотрудника", "Администратор");
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_exception& error) {
        window.handle_exception(error, "Сохранение кадровых изменений");
    } catch (const std::filesystem::filesystem_error& error) {
        window.handle_exception(error, "Сохранение кадровых изменений: ошибка пути");
    }
}



void set_employee_role_visibility(const EmployeeRoleWidgets& widgets) {
    const bool is_operator = widgets.role->currentData().toString() == "Operator";
    const std::array<std::pair<QWidget*, bool>, 7> field_visibility{{
        {widgets.shift, is_operator}, {widgets.access, is_operator},
        {widgets.start_year, !is_operator}, {widgets.experience, !is_operator},
        {widgets.login, is_operator}, {widgets.password, is_operator},
        {widgets.confirmation, is_operator}
    }};
    for (const auto& [widget, visible] : field_visibility) widget->setVisible(visible);
    const auto& form = widgets.form;
    for (const auto& [widget, visible] : field_visibility) {
        if (QWidget* label = form->labelForField(widget)) label->setVisible(visible);
    }
}

}







