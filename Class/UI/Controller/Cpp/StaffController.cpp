#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/MainWindow.h"
#include "Class/UI/Header/MainWindow_runtime_support.h"
#include "Class/UI/Header/MainWindow_validation.h"
#include "Class/UI/Controller/Header/StaffController.h"
#include "Class/UI/Controller/Header/PersistenceController.h"
#include "Class/Manager/File_manager/Header/Human_loader.h"
#include "Class/Manager/Factory/Header/Human_factory.h"
#include "Class/Manager/Authorization/Header/Authorization_manager.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Human/Header/Agronomist.h"
#include "Class/Inheritor/Human/Header/Operator.h"
#include "Class/Manager/Equipment_service/Header/Equipment_repair_service.h"

#include <QDate>
#include <QDir>
#include <QMessageBox>
#include <QInputDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QFormLayout>
#include <QLineEdit>
#include <QComboBox>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QStringList>
#include <QLabel>
#include <QObject>

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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
    if (state_.widgets.bottom_panel_) state_.widgets.bottom_panel_->set_speed_control_enabled(true);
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

bool validate_new_employee_form(QDialog* dialog, const EmployeeFormFields& fields);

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

int latest_allowed_birth_year();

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

struct NewEmployeeWidgets {
    QComboBox* role = nullptr;
    QLineEdit* first = nullptr;
    QLineEdit* last = nullptr;
    QLineEdit* middle = nullptr;
    QComboBox* gender = nullptr;
    QComboBox* shift = nullptr;
    QSpinBox* access = nullptr;
    QSpinBox* birth = nullptr;
    QSpinBox* start = nullptr;
    QSpinBox* experience = nullptr;
    QLineEdit* login = nullptr;
    QLineEdit* password = nullptr;
    QLineEdit* confirmation = nullptr;
};

void set_employee_role_visibility(const EmployeeRoleWidgets& widgets);

NewEmployeeWidgets build_new_employee_dialog(QDialog& dialog, bool current_user_is_admin) {
    NewEmployeeWidgets widgets;
    auto* form = make_parent_owned<QFormLayout>(&dialog);
    widgets.role = make_parent_owned<QComboBox>(&dialog);
    if (current_user_is_admin) widgets.role->addItem("Оператор", "Operator");
    widgets.role->addItem("Агроном", "Agronomist");
    widgets.first = make_parent_owned<QLineEdit>(&dialog);
    widgets.last = make_parent_owned<QLineEdit>(&dialog);
    widgets.middle = make_parent_owned<QLineEdit>(&dialog);
    const QRegularExpression name_pattern("^[А-Яа-яЁё\\s-]*$");
    widgets.first->setValidator(make_parent_owned<QRegularExpressionValidator>(name_pattern, widgets.first));
    widgets.last->setValidator(make_parent_owned<QRegularExpressionValidator>(name_pattern, widgets.last));
    widgets.middle->setValidator(make_parent_owned<QRegularExpressionValidator>(name_pattern, widgets.middle));
    widgets.birth = make_parent_owned<QSpinBox>(&dialog);
    widgets.birth->setRange(1, 9999);
    widgets.birth->setValue(std::min(1990, latest_allowed_birth_year()));
    widgets.birth->setToolTip(QString("Допустимый год: 1950–%1 (не менее 18 лет по текущему календарному году).")
        .arg(latest_allowed_birth_year()));
    widgets.gender = make_parent_owned<QComboBox>(&dialog);
    widgets.gender->addItem("Мужской", "M");
    widgets.gender->addItem("Женский", "F");
    widgets.shift = make_parent_owned<QComboBox>(&dialog);
    widgets.shift->addItem("Дневная", "Day");
    widgets.shift->addItem("Вечерняя", "Evening");
    widgets.shift->addItem("Ночная", "Night");
    widgets.access = make_parent_owned<QSpinBox>(&dialog);
    widgets.access->setRange(0, 5);
    widgets.access->setValue(1);
    widgets.start = make_parent_owned<QSpinBox>(&dialog);
    widgets.start->setRange(1, 9999);
    widgets.start->setValue(QDate::currentDate().year());
    widgets.experience = make_parent_owned<QSpinBox>(&dialog);
    widgets.experience->setRange(0, std::max(0, QDate::currentDate().year() - widgets.start->value()));
    QObject::connect(widgets.start, QOverload<int>::of(&QSpinBox::valueChanged), widgets.experience,
        [experience = widgets.experience](int year) {
            experience->setMaximum(std::max(0, QDate::currentDate().year() - year));
        });
    widgets.login = make_parent_owned<QLineEdit>(&dialog);
    widgets.login->setValidator(make_parent_owned<QRegularExpressionValidator>(
        QRegularExpression("^[A-Za-z0-9_.-]{3,20}$"), widgets.login));
    widgets.password = make_parent_owned<QLineEdit>(&dialog);
    widgets.password->setEchoMode(QLineEdit::Password);
    widgets.confirmation = make_parent_owned<QLineEdit>(&dialog);
    widgets.confirmation->setEchoMode(QLineEdit::Password);
    widgets.login->setMaxLength(20);
    widgets.password->setMaxLength(50);
    widgets.confirmation->setMaxLength(50);
    widgets.login->setPlaceholderText("Логин оператора (до 20 символов)");
    widgets.password->setPlaceholderText("От 8 до 50 символов");
    widgets.confirmation->setPlaceholderText("Повторите пароль");

    form->addRow("Тип сотрудника:", widgets.role);
    form->addRow("Имя:", widgets.first);
    form->addRow("Фамилия:", widgets.last);
    form->addRow("Отчество:", widgets.middle);
    form->addRow("Год рождения:", widgets.birth);
    form->addRow("Пол:", widgets.gender);
    form->addRow("Смена:", widgets.shift);
    form->addRow("Уровень доступа (0–5):", widgets.access);
    form->addRow("Год начала работы:", widgets.start);
    form->addRow("Стаж (лет):", widgets.experience);
    form->addRow("Логин:", widgets.login);
    form->addRow("Пароль:", widgets.password);
    form->addRow("Повтор пароля:", widgets.confirmation);

    const EmployeeRoleWidgets role_widgets{widgets.role, widgets.shift, widgets.access,
        widgets.start, widgets.experience, widgets.login, widgets.password,
        widgets.confirmation, form};
    const auto update_role_fields = [&role_widgets]() {
        set_employee_role_visibility(role_widgets);
    };
    QObject::connect(widgets.role, QOverload<int>::of(&QComboBox::currentIndexChanged),
        &dialog, [update_role_fields](int) { update_role_fields(); });
    update_role_fields();

    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    const EmployeeFormFields employee_fields{widgets.first, widgets.last, widgets.role, widgets.login,
        widgets.password, widgets.confirmation, widgets.birth, widgets.start, widgets.experience};
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog,
        [dialog_ptr = &dialog, employee_fields]() {
            if (validate_new_employee_form(dialog_ptr, employee_fields)) dialog_ptr->accept();
        });
    return widgets;
}

struct EmployeeEditWidgets {
    QLineEdit* first = nullptr;
    QLineEdit* last = nullptr;
    QLineEdit* middle = nullptr;
    QSpinBox* birth = nullptr;
    QComboBox* gender = nullptr;
    QComboBox* shift = nullptr;
    QSpinBox* access = nullptr;
    QSpinBox* start_year = nullptr;
    QSpinBox* experience = nullptr;
    QLineEdit* account_login = nullptr;
    QLineEdit* account_password = nullptr;
};

EmployeeEditWidgets build_employee_edit_dialog(QDialog& dialog, const Human* person,
        const Operator* operator_person, const Agronomist* agronomist_person) {
    EmployeeEditWidgets widgets;
    auto* form = make_parent_owned<QFormLayout>(&dialog);
    widgets.first = make_parent_owned<QLineEdit>(QString::fromStdString(person->get_first_name()), &dialog);
    widgets.last = make_parent_owned<QLineEdit>(QString::fromStdString(person->get_last_name()), &dialog);
    widgets.middle = make_parent_owned<QLineEdit>(QString::fromStdString(person->get_middle_name()), &dialog);
    const auto* validator = make_parent_owned<QRegularExpressionValidator>(
        QRegularExpression("^[А-Яа-яЁё\\s-]*$"), &dialog);
    widgets.first->setValidator(validator);
    widgets.last->setValidator(validator);
    widgets.middle->setValidator(validator);
    widgets.birth = make_parent_owned<QSpinBox>(&dialog);
    widgets.birth->setRange(1, 9999);
    widgets.birth->setValue(static_cast<int>(person->get_birth_date()));
    widgets.birth->setToolTip(QString("Допустимый год: 1950–%1 (не менее 18 лет по текущему календарному году).")
        .arg(latest_allowed_birth_year()));
    widgets.gender = make_parent_owned<QComboBox>(&dialog);
    widgets.gender->addItem("Мужской", "M");
    widgets.gender->addItem("Женский", "F");
    widgets.gender->setCurrentIndex(person->get_gender() == "F" ? 1 : 0);
    form->addRow("Имя:", widgets.first);
    form->addRow("Фамилия:", widgets.last);
    form->addRow("Отчество:", widgets.middle);
    form->addRow("Год рождения:", widgets.birth);
    form->addRow("Пол:", widgets.gender);

    if (operator_person) {
        widgets.shift = make_parent_owned<QComboBox>(&dialog);
        widgets.shift->addItem("Дневная", "Day");
        widgets.shift->addItem("Вечерняя", "Evening");
        widgets.shift->addItem("Ночная", "Night");
        if (const int index = widgets.shift->findData(QString::fromStdString(operator_person->get_shift()));
            index >= 0) widgets.shift->setCurrentIndex(index);
        widgets.access = make_parent_owned<QSpinBox>(&dialog);
        widgets.access->setRange(0, 5);
        widgets.access->setValue(operator_person->get_access_level());
        form->addRow("Смена:", widgets.shift);
        form->addRow("Уровень доступа (0–5):", widgets.access);
        widgets.account_login = make_parent_owned<QLineEdit>(&dialog);
        widgets.account_password = make_parent_owned<QLineEdit>(&dialog);
        widgets.account_password->setEchoMode(QLineEdit::Password);
        widgets.account_login->setPlaceholderText("Оставьте пустым, чтобы не менять логин");
        widgets.account_login->setMaxLength(20);
        widgets.account_password->setMaxLength(50);
        widgets.account_password->setPlaceholderText("8–50 символов: латиница, цифры и !@#$%^&*()_+=.,:;?- ");
        widgets.account_login->setValidator(make_parent_owned<QRegularExpressionValidator>(
            QRegularExpression("^[A-Za-z0-9_.-]{3,20}$"), widgets.account_login));
        form->addRow("Новый логин:", widgets.account_login);
        form->addRow("Новый пароль:", widgets.account_password);
    } else if (agronomist_person) {
        widgets.start_year = make_parent_owned<QSpinBox>(&dialog);
        widgets.start_year->setRange(1, 9999);
        widgets.start_year->setValue(agronomist_person->get_start_year());
        widgets.experience = make_parent_owned<QSpinBox>(&dialog);
        widgets.experience->setRange(0, std::max(agronomist_person->get_experience_years(),
            QDate::currentDate().year() - agronomist_person->get_start_year()));
        widgets.experience->setValue(agronomist_person->get_experience_years());
        form->addRow("Год начала работы:", widgets.start_year);
        form->addRow("Стаж (лет):", widgets.experience);
    }

    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Save)->setText("Сохранить");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, birth = widgets.birth]() {
        if (birth->value() < 1950 || birth->value() > latest_allowed_birth_year()) {
            QMessageBox::warning(&dialog, "Неверный год рождения",
                QString("Введите год от 1950 до %1 включительно. Исправьте значение вручную.")
                    .arg(latest_allowed_birth_year()));
            birth->setFocus();
            return;
        }
        dialog.accept();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    return widgets;
}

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

int latest_allowed_birth_year() {
    return QDate::currentDate().year() - 18;
}

bool validate_birth_year(QWidget* parent, const QSpinBox* birth) {
    const int latest_year = latest_allowed_birth_year();
    if (birth->value() >= 1950 && birth->value() <= latest_year) return true;
    QMessageBox::warning(parent, "Неверный год рождения",
        QString("Введите год от 1950 до %1 включительно. В этом году сотруднику должно исполниться не менее 18 лет.").arg(latest_year));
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


bool confirm_current_operator_identity(MainWindowCore& window,
        const Authorization_manager& authorization, const std::string& full_name) {
    QDialog credentials_dialog(&window);
    credentials_dialog.setWindowTitle("Подтверждение оператора");
    credentials_dialog.setMinimumWidth(360);
    auto* credentials_form = make_parent_owned<QFormLayout>(&credentials_dialog);
    auto* login_edit = make_parent_owned<QLineEdit>(&credentials_dialog);
    auto* password_edit = make_parent_owned<QLineEdit>(&credentials_dialog);
    password_edit->setEchoMode(QLineEdit::Password);
    login_edit->setPlaceholderText("Текущий логин");
    password_edit->setPlaceholderText("Текущий пароль");
    credentials_form->addRow("Логин:", login_edit);
    credentials_form->addRow("Пароль:", password_edit);
    auto* credentials_buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &credentials_dialog);
    credentials_buttons->button(QDialogButtonBox::Ok)->setText("Подтвердить");
    credentials_buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    credentials_form->addRow(credentials_buttons);
    QObject::connect(credentials_buttons, &QDialogButtonBox::accepted, &credentials_dialog, &QDialog::accept);
    QObject::connect(credentials_buttons, &QDialogButtonBox::rejected, &credentials_dialog, &QDialog::reject);
    if (credentials_dialog.exec() != QDialog::Accepted) return false;
    const QString login = login_edit->text().trimmed();
    const QString password = password_edit->text();
    if (login.isEmpty() || password.isEmpty()) {
        QMessageBox::warning(&window, "Не заполнены данные", "Введите логин и пароль оператора.");
        return false;
    }
    if (authorization.authenticate(full_name, login.toUtf8().toStdString(),
                                    password.toUtf8().toStdString())) return true;
    QMessageBox::warning(&window, "Проверка не пройдена",
        "Пароль текущего оператора не подтверждён. Данные оператора и владелец теплицы не изменены.");
    return false;
}

bool save_operator_credentials(MainWindowCore& window, const Authorization_manager& authorization,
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

bool update_operator_account(MainWindowCore& window, MainWindowState& state,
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



void persist_new_employee(MainWindowCore& window, MainWindowState& state,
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


bool validate_employee_edit(MainWindowCore& window, const MainWindowState& state,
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

void persist_employee_profile(MainWindowCore& window, MainWindowState& state,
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

bool StaffController::select_operator_dialog(MainWindowCore& window, bool is_startup) {
    OperatorLoginWorkflow workflow(window.state(), &window);
    return workflow.run(is_startup);
}

bool StaffController::assign_agronomist_dialog(MainWindowCore& window, QString* selected_name) {
    QStringList agronomists;
    for (const auto& person : window.state().model.humans_) {
        if (person && person->get_role() == "Agronomist") {
            const std::string full_name = person->get_full_name();
            if (!MainWindowRuntimeSupport::is_agronomist_repairing(window.state(), full_name)) agronomists << QString::fromStdString(full_name) + " (Агроном)";
        }
    }

    if (agronomists.isEmpty()) {
        QMessageBox::warning(&window, "Нет агрономов",
            "В загруженных исходных данных нет агрономов. Добавьте агронома через найм персонала.");
        return false;
    }

    bool ok = false;
    const QString selected = QInputDialog::getItem(&window, "Назначение агронома",
        "Выберите агронома из загруженного персонала:", agronomists, 0, false, &ok);
    if (!ok || selected.isEmpty()) return false;

    if (selected_name) *selected_name = selected.section(" (", 0, 0);
    if (window.state().model.act_log_) window.state().model.act_log_->log_action("Агроном", selected.toUtf8().toStdString(), "Назначен ответственным за действие");
    window.log("Действие выполняет агроном: " + selected);
    return true;
}

void StaffController::on_switch_operator_clicked(MainWindowCore& window) {
    if (StaffController::select_operator_dialog(window, false)) {
        if (window.state().model.act_log_) window.state().model.act_log_->log_action("Система", "Все", "Смена оператора на: " + window.state().model.current_operator_name_.toUtf8().toStdString());
        window.log("Смена оператора. Вы вошли как: " + window.state().model.current_operator_name_);
        if (window.state().model.sys_log_) window.state().model.sys_log_->log("Смена активного пользователя: " + window.state().model.current_operator_name_.toUtf8().toStdString());
        PersistenceController::save_current_data(window, false);
    }
}

void StaffController::on_add_human_clicked(MainWindowCore& window) {
    const bool current_user_is_admin = is_current_operator_admin(
        window.state().model.humans_, window.state().model.current_operator_name_);
    if (window.state().model.current_operator_name_.isEmpty()) {
        QMessageBox::warning(&window, "Требуется вход", "Сначала выполните вход под учётной записью оператора.");
        return;
    }

    QDialog dialog(&window);
    dialog.setWindowTitle("Найм нового сотрудника");
    dialog.setMinimumWidth(420);
    const NewEmployeeWidgets widgets = build_new_employee_dialog(dialog, current_user_is_admin);
    if (dialog.exec() != QDialog::Accepted) return;

    persist_new_employee(window, window.state(), {current_user_is_admin, widgets.role,
        widgets.first, widgets.last, widgets.middle, widgets.gender, widgets.shift,
        widgets.access, widgets.birth, widgets.start, widgets.experience,
        widgets.login, widgets.password});
}

void StaffController::on_edit_human_clicked(MainWindowCore& window, int human_index) {
    if (!is_current_operator_admin(window.state().model.humans_,
            window.state().model.current_operator_name_)) {
        QMessageBox::warning(&window, "Недостаточно прав",
            "Редактировать персонал может только администратор с высшим уровнем доступа (5).");
        return;
    }
    if (human_index < 0 || static_cast<std::size_t>(human_index) >= window.state().model.humans_.size()) return;
    Human* person = window.state().model.humans_[static_cast<std::size_t>(human_index)].get();
    if (!person) return;

    auto* operator_person = dynamic_cast<Operator*>(person);
    auto* agronomist_person = dynamic_cast<Agronomist*>(person);
    QDialog dialog(&window);
    dialog.setWindowTitle("Изменение данных сотрудника");
    const EmployeeEditWidgets widgets = build_employee_edit_dialog(
        dialog, person, operator_person, agronomist_person);
    if (dialog.exec() != QDialog::Accepted) return;

    QString proposed_full_name;
    if (const EmployeeEditData edit_data{human_index, person, operator_person, agronomist_person,
            widgets.first, widgets.last, widgets.middle, widgets.birth,
            widgets.start_year, widgets.experience, widgets.access};
        !validate_employee_edit(window, window.state(), edit_data, &proposed_full_name)) return;

    const std::string old_full_name = person->get_full_name();
    if (const std::string new_full_name = proposed_full_name.toUtf8().toStdString();
        operator_person && !update_operator_account(window, window.state(), operator_person,
            widgets.account_login, widgets.account_password, old_full_name, new_full_name)) return;

    persist_employee_profile(window, window.state(), {person, agronomist_person, operator_person,
        widgets.first, widgets.last, widgets.middle, widgets.gender, widgets.birth,
        widgets.start_year, widgets.experience, widgets.shift, widgets.access});
}

void StaffController::on_remove_human_clicked(MainWindowCore& window, int human_index) {
    if (const bool is_admin = is_current_operator_admin(
            window.state().model.humans_, window.state().model.current_operator_name_); !is_admin) {
        QMessageBox::warning(&window, "Недостаточно прав", "Удалять сотрудников может только администратор (уровень доступа 5).");
        return;
    }
    if (human_index < 0 || static_cast<std::size_t>(human_index) >= window.state().model.humans_.size()) return;
    Human* person = window.state().model.humans_[static_cast<std::size_t>(human_index)].get();
    QString full_name;
    if (!validate_employee_removal(&window, window.state(), person, full_name)) return;
    try {
        if (dynamic_cast<Operator*>(person)) {
            Authorization_manager authorization(QDir(window.state().paths.farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
            std::string auth_error;
            if (authorization.has_account(person->get_full_name()) &&
                !authorization.remove_account(person->get_full_name(), &auth_error)) {
                QMessageBox::warning(&window, "Учётная запись", QString::fromStdString(auth_error));
                return;
            }
        }
        if (person->get_role() == "Agronomist") {
            const std::string removed_name = person->get_full_name();
            clear_agronomist_bed_assignments(window.state().model.greenhouse_manager_, removed_name);
            const auto previous_order_count = window.state().runtime.procurement_orders_.size();
            cancel_agronomist_orders(window.state(), removed_name);
            if (window.state().runtime.procurement_orders_.size() != previous_order_count)
                window.log("Незавершённые заказы удалённого агронома отменены.");
        }
        window.state().model.humans_.erase(window.state().model.humans_.begin() + human_index);
        Human_loader::save(window.state().paths.farm_humans_path_.toUtf8().toStdString(), window.state().model.humans_);
        window.state().runtime.agronomist_fatigue_points_.erase(full_name.toUtf8().toStdString());
        window.state().runtime.agronomist_rest_until_.erase(full_name.toUtf8().toStdString());
        window.refresh_humans_view();
        PersistenceController::save_current_data(window, false);
        window.log(QString("Сотрудник удалён администратором: %1").arg(full_name));
        window.log_business_action(QString("Удаление сотрудника: %1").arg(full_name), "Администратор");
    } catch (const Greenhouse_exception& error) {
        window.handle_exception(error, "Удаление сотрудника");
    } catch (const std::filesystem::filesystem_error& error) {
        window.handle_exception(error, "Удаление сотрудника: ошибка пути");
    }
}
