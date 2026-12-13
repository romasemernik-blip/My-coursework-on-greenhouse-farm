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

void MainWindow::on_add_human_clicked() {
    bool current_user_is_admin = false;
    for (const auto& person : state_.model.humans_) {
        if (person && QString::fromStdString(person->get_full_name()) == state_.model.current_operator_name_) {
            const auto* op = dynamic_cast<const Operator*>(person.get());
            current_user_is_admin = op && op->get_access_level() >= 5;
            break;
        }
    }
    if (state_.model.current_operator_name_.isEmpty()) {
        QMessageBox::warning(this, "Требуется вход", "Сначала выполните вход под учётной записью оператора.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Найм нового сотрудника");
    dialog.setMinimumWidth(420);

    auto* form = make_parent_owned<QFormLayout>(&dialog);
    auto* role_box = make_parent_owned<QComboBox>(&dialog);
    if (current_user_is_admin) role_box->addItem("Оператор", "Operator");
    role_box->addItem("Агроном", "Agronomist");

    auto* first_name = make_parent_owned<QLineEdit>(&dialog);
    auto* last_name = make_parent_owned<QLineEdit>(&dialog);
    auto* middle_name = make_parent_owned<QLineEdit>(&dialog);
    const QRegularExpression russian_text("^[А-Яа-яЁё\\s-]*$");
    first_name->setValidator(make_parent_owned<QRegularExpressionValidator>(russian_text, first_name));
    last_name->setValidator(make_parent_owned<QRegularExpressionValidator>(russian_text, last_name));
    middle_name->setValidator(make_parent_owned<QRegularExpressionValidator>(russian_text, middle_name));
    auto* birth_year = make_parent_owned<QSpinBox>(&dialog);
    birth_year->setRange(1, 9999);
    birth_year->setToolTip(QString("Возраст не менее 18 лет. Год рождения: не позже %1.").arg(QDate::currentDate().year() - 18));
    birth_year->setValue(1990);
    auto* gender_box = make_parent_owned<QComboBox>(&dialog);
    gender_box->addItem("Мужской", "M");
    gender_box->addItem("Женский", "F");

    auto* shift_box = make_parent_owned<QComboBox>(&dialog);
    shift_box->addItem("Дневная", "Day");
    shift_box->addItem("Вечерняя", "Evening");
    shift_box->addItem("Ночная", "Night");
    auto* access_level = make_parent_owned<QSpinBox>(&dialog);
    access_level->setRange(0, 5);
    access_level->setValue(1);

    auto* start_year = make_parent_owned<QSpinBox>(&dialog);
    start_year->setRange(1, 9999);
    start_year->setValue(QDate::currentDate().year());
    auto* experience = make_parent_owned<QSpinBox>(&dialog);
    experience->setRange(0, 100);
    experience->setValue(0);
    update_agronomist_ranges();
    auto* login_edit = make_parent_owned<QLineEdit>(&dialog);
    login_edit->setValidator(make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[A-Za-z0-9_.-]{3,20}$"), login_edit));
    login_edit->setPlaceholderText("Только латинские буквы и цифры");
    auto* password_edit = make_parent_owned<QLineEdit>(&dialog);
    password_edit->setEchoMode(QLineEdit::Password);
    auto* confirm_password_edit = make_parent_owned<QLineEdit>(&dialog);
    confirm_password_edit->setEchoMode(QLineEdit::Password);
    login_edit->setMaxLength(20);
    const QRegularExpression password_pattern("^[A-Za-z0-9!@#$%^&*()_+=.,:;?-]{8,50}$");
    password_edit->setValidator(make_parent_owned<QRegularExpressionValidator>(password_pattern, password_edit));
    password_edit->setMaxLength(50);
    confirm_password_edit->setValidator(make_parent_owned<QRegularExpressionValidator>(password_pattern, confirm_password_edit));
    confirm_password_edit->setMaxLength(50);
    login_edit->setPlaceholderText("Логин оператора (до 20 символов)");
    login_edit->setToolTip("3–20 символов: латиница, цифры, точка, дефис, подчёркивание.");
    password_edit->setPlaceholderText("От 8 до 50 символов");
    password_edit->setToolTip("8–50 символов: латиница, цифры и !@#$%^&*()_+=.,:;?- . Без пробелов.");
    confirm_password_edit->setPlaceholderText("Повторите пароль");
    confirm_password_edit->setToolTip("Значение должно полностью совпадать с паролем.");
    first_name->setToolTip("Обязательное поле. Только русские буквы, пробел и дефис.");
    last_name->setToolTip("Обязательное поле. Только русские буквы, пробел и дефис.");
    middle_name->setToolTip("Необязательное поле. Только русские буквы, пробел и дефис.");
    start_year->setToolTip("Год начала работы — не раньше 18-летия и не позже текущего года.");
    experience->setToolTip("Стаж не может превышать количество лет с начала работы.");

    form->addRow("Тип сотрудника:", role_box);
    form->addRow("Имя:", first_name);
    form->addRow("Фамилия:", last_name);
    form->addRow("Отчество:", middle_name);
    form->addRow("Год рождения:", birth_year);
    form->addRow("Пол:", gender_box);
    form->addRow("Смена:", shift_box);
    form->addRow("Уровень доступа (0–5):", access_level);
    form->addRow("Год начала работы:", start_year);
    form->addRow("Стаж (лет):", experience);
    form->addRow("Логин:", login_edit);
    form->addRow("Пароль:", password_edit);
    form->addRow("Повтор пароля:", confirm_password_edit);

    auto update_role_fields = [role_box, shift_box, access_level, start_year, experience, login_edit, password_edit, confirm_password_edit, birth_year]() {
        const bool is_operator = role_box->currentData().toString() == "Operator";
        shift_box->setVisible(is_operator);
        access_level->setVisible(is_operator);
        start_year->setVisible(!is_operator);
        experience->setVisible(!is_operator);
        login_edit->setVisible(is_operator);
        password_edit->setVisible(is_operator);
        confirm_password_edit->setVisible(is_operator);
        // Скрываем и подписи полей, а не только сами виджеты.
        if (const auto* layout = qobject_cast<const QFormLayout*>(shift_box->parentWidget()->layout())) {
            if (QWidget* label = layout->labelForField(shift_box)) label->setVisible(is_operator);
            if (QWidget* label = layout->labelForField(access_level)) label->setVisible(is_operator);
            if (QWidget* label = layout->labelForField(start_year)) label->setVisible(!is_operator);
            if (QWidget* label = layout->labelForField(experience)) label->setVisible(!is_operator);
            if (QWidget* label = layout->labelForField(login_edit)) label->setVisible(is_operator);
            if (QWidget* label = layout->labelForField(password_edit)) label->setVisible(is_operator);
            if (QWidget* label = layout->labelForField(confirm_password_edit)) label->setVisible(is_operator);
        }
    };
    QObject::connect(role_box, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     &dialog, [update_role_fields](int) { update_role_fields(); });
    update_role_fields();

    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog,
        [&dialog, first_name, last_name, role_box, login_edit, password_edit, confirm_password_edit, birth_year, start_year, experience, password_pattern]() {
        if (first_name->text().trimmed().isEmpty() || last_name->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Не заполнены данные", "Имя и фамилия обязательны.");
            return;
        }
        if (role_box->currentData().toString() == "Operator" &&
            (!QRegularExpression("^[A-Za-z0-9_.-]{3,20}$").match(login_edit->text().trimmed()).hasMatch() ||
             login_edit->text().trimmed().isEmpty() || !password_pattern.match(password_edit->text()).hasMatch() ||
             password_edit->text() != confirm_password_edit->text())) {
            QMessageBox::warning(&dialog, "Данные учётной записи", "Логин — 3–20 допустимых символов; пароль — 8–50 символов (латиница, цифры, !@#$%^&*()_+=.,:;?-). Пробелы не допускаются.");
            return;
        }
        if (birth_year->value() < 1950 || birth_year->value() > QDate::currentDate().year() - 18) {
            QMessageBox::warning(&dialog, "Неверный год рождения", QString("Введите год от 1950 до %1. Значение не будет исправлено автоматически.").arg(QDate::currentDate().year() - 18));
            birth_year->setFocus(); return;
        }
        if (role_box->currentData().toString() == "Agronomist" &&
            (start_year->value() < birth_year->value() + 18 ||
             start_year->value() > QDate::currentDate().year() ||
             experience->value() < 0 || experience->value() > 100)) {
            QMessageBox::warning(&dialog, "Некорректные данные агронома",
                "Начало работы должно быть не раньше 18-летия и не позже текущего года. Стаж не может превышать количество лет с начала работы. Исправьте значения.");
            return;
        }
        dialog.accept();
    });

    if (dialog.exec() != QDialog::Accepted) return;

    try {
        const std::string first = first_name->text().trimmed().toUtf8().toStdString();
        const std::string last = last_name->text().trimmed().toUtf8().toStdString();
        const std::string middle = middle_name->text().trimmed().toUtf8().toStdString();
        const std::string gender = gender_box->currentData().toString().toUtf8().toStdString();
        const auto birth = static_cast<std::size_t>(birth_year->value());

        Human_factory human_factory;
        std::unique_ptr<Human> new_person;
        if (role_box->currentData().toString() == "Operator") {
            if (!current_user_is_admin) {
                QMessageBox::warning(this, "Недостаточно прав", "Добавлять операторов может только оператор-администратор (уровень доступа 5).");
                return;
            }
            new_person = human_factory.create_operator(first, last, middle, birth, gender,
                shift_box->currentData().toString().toUtf8().toStdString(), access_level->value());
        } else {
            new_person = human_factory.create_agronomist(first, last, middle, birth, gender,
                start_year->value(), experience->value());
        }

        const QString hired_name = QString::fromStdString(new_person->get_full_name());
        const QString hired_role = role_box->currentText();
        if (new_person->get_role() == "Operator") {
            Authorization_manager authorization(QDir(state_.paths.farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
            if (std::string auth_error; !authorization.create_account(
                    hired_name.toUtf8().toStdString(),
                    login_edit->text().trimmed().toUtf8().toStdString(),
                    password_edit->text().toUtf8().toStdString(), &auth_error)) {
                QMessageBox::warning(this, "Ошибка учётной записи", QString::fromStdString(auth_error));
                return;
            }
        }
        state_.model.humans_.push_back(std::move(new_person));

        // Сразу сохраняем список кадров в тот же humans.txt, откуда он был загружен.
        if (!state_.paths.current_save_folder_.isEmpty()) {
            Human_loader::save(state_.paths.farm_humans_path_.toUtf8().toStdString(), state_.model.humans_);
        }

        log(QString("Нанят новый сотрудник: %1 (%2). Данные сохранены.").arg(hired_name, hired_role));
        log_business_action(QString("Найм сотрудника: %1 (%2)").arg(hired_name, hired_role), "Администратор");
        if (state_.model.act_log_) state_.model.act_log_->log_action("Оператор", state_.model.current_operator_name_.toUtf8().toStdString(),
            "Найм нового сотрудника: " + hired_name.toUtf8().toStdString() + " (" + hired_role.toUtf8().toStdString() + ")");
        if (state_.model.sys_log_) state_.model.sys_log_->log("В штат добавлен сотрудник: " + hired_name.toUtf8().toStdString() + " / " + hired_role.toUtf8().toStdString());
        refresh_humans_view();
        save_current_data(false);
    } catch (const Greenhouse_exception& error) {
        QMessageBox::critical(this, "Ошибка найма", QString("Не удалось создать или сохранить сотрудника: %1").arg(error.what()));
        handle_exception(error, "Найм нового сотрудника");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Найм нового сотрудника: ошибка пути");
    }
}

void MainWindow::on_edit_human_clicked(int human_index) {
    bool is_admin = false;
    for (const auto& person : state_.model.humans_) {
        if (person && QString::fromStdString(person->get_full_name()) == state_.model.current_operator_name_) {
            const auto* op = dynamic_cast<const Operator*>(person.get());
            is_admin = op && op->get_access_level() >= 5;
            break;
        }
    }
    if (!is_admin) {
        QMessageBox::warning(this, "Недостаточно прав", "Редактировать персонал может только администратор с высшим уровнем доступа (5).");
        return;
    }
    if (human_index < 0 || static_cast<std::size_t>(human_index) >= state_.model.humans_.size()) return;
    Human* person = state_.model.humans_[static_cast<std::size_t>(human_index)].get();
    if (!person) return;

    QDialog dialog(this);
    dialog.setWindowTitle("Изменение данных сотрудника");
    auto* form = make_parent_owned<QFormLayout>(&dialog);
    auto* first = make_parent_owned<QLineEdit>(QString::fromStdString(person->get_first_name()), &dialog);
    auto* last = make_parent_owned<QLineEdit>(QString::fromStdString(person->get_last_name()), &dialog);
    auto* middle = make_parent_owned<QLineEdit>(QString::fromStdString(person->get_middle_name()), &dialog);
    const auto* russian_name_validator = make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[А-Яа-яЁё\\s-]*$"), &dialog);
    first->setValidator(russian_name_validator); last->setValidator(russian_name_validator); middle->setValidator(russian_name_validator);
    first->setPlaceholderText("Имя на русском языке");
    last->setPlaceholderText("Фамилия на русском языке");
    middle->setPlaceholderText("Отчество (необязательно)");
    auto* birth = make_parent_owned<QSpinBox>(&dialog); birth->setRange(1, 9999); birth->setToolTip("Сотрудник должен быть не младше 18 лет."); birth->setValue(static_cast<int>(person->get_birth_date()));
    auto* gender = make_parent_owned<QComboBox>(&dialog); gender->addItem("Мужской", "M"); gender->addItem("Женский", "F"); gender->setCurrentIndex(person->get_gender() == "F" ? 1 : 0);
    form->addRow("Имя:", first); form->addRow("", make_parent_owned<QLabel>("Только русские буквы, пробел и дефис.", &dialog));
    form->addRow("Фамилия:", last); form->addRow("", make_parent_owned<QLabel>("Только русские буквы, пробел и дефис.", &dialog));
    form->addRow("Отчество:", middle); form->addRow("", make_parent_owned<QLabel>("Необязательное поле.", &dialog));
    form->addRow("Год рождения:", birth); form->addRow("", make_parent_owned<QLabel>(QString("Возраст — не менее 18 лет; не позже %1 года рождения.").arg(QDate::currentDate().year() - 18), &dialog));
    form->addRow("Пол:", gender);
    auto* operator_person = dynamic_cast<Operator*>(person);
    auto* agronomist_person = dynamic_cast<Agronomist*>(person);
    QComboBox* shift = nullptr; QSpinBox* access = nullptr; QSpinBox* start_year = nullptr; QSpinBox* experience = nullptr;
    if (operator_person) {
        shift = make_parent_owned<QComboBox>(&dialog); shift->addItem("Дневная", "Day"); shift->addItem("Вечерняя", "Evening"); shift->addItem("Ночная", "Night");
        if (const int shift_index = shift->findData(QString::fromStdString(operator_person->get_shift()));
            shift_index >= 0) {
            shift->setCurrentIndex(shift_index);
        }
        access = make_parent_owned<QSpinBox>(&dialog); access->setRange(0, 5); access->setValue(operator_person->get_access_level());
        form->addRow("Смена:", shift); form->addRow("Уровень доступа (0–5):", access);
    } else if (agronomist_person) {
        start_year = make_parent_owned<QSpinBox>(&dialog); start_year->setRange(1, 9999); start_year->setValue(agronomist_person->get_start_year());
        experience = make_parent_owned<QSpinBox>(&dialog);
        experience->setRange(0, 100);
        experience->setValue(agronomist_person->get_experience_years());
        form->addRow("Год начала работы:", start_year); form->addRow("Стаж (лет):", experience);
    }
    QLineEdit* account_login = nullptr;
    QLineEdit* account_password = nullptr;
    if (operator_person) {
        account_login = make_parent_owned<QLineEdit>(&dialog);
        account_password = make_parent_owned<QLineEdit>(&dialog); account_password->setEchoMode(QLineEdit::Password);
        account_login->setPlaceholderText("Оставьте пустым, чтобы не менять логин");
        account_login->setToolTip("Если меняете учётные данные, заполните оба поля. Логин: 3–20 символов латиницей.");
        account_login->setMaxLength(20); account_password->setMaxLength(50);
        const QRegularExpression account_password_pattern("^[A-Za-z0-9!@#$%^&*()_+=.,:;?-]{8,50}$");
        account_password->setValidator(make_parent_owned<QRegularExpressionValidator>(account_password_pattern, account_password));
        account_password->setPlaceholderText("8–50 символов: латиница, цифры и !@#$%^&*()_+=.,:;?-");
        account_login->setValidator(make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[A-Za-z0-9_.-]{3,20}$"), account_login));
        form->addRow("Новый логин:", account_login);
        form->addRow("", make_parent_owned<QLabel>("3–20 символов: латиница, цифры, точка, дефис, подчёркивание.", &dialog));
        form->addRow("Новый пароль:", account_password);
        form->addRow("", make_parent_owned<QLabel>("8–50 символов. Оба поля можно оставить пустыми, чтобы сохранить учётные данные.", &dialog));
    }
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, birth, start_year, experience, agronomist_person]() {
        if (birth->value() < 1950 || birth->value() > QDate::currentDate().year() - 18) {
            QMessageBox::warning(&dialog, "Неверный год рождения", QString("Введите год от 1950 до %1. Исправьте значение вручную.").arg(QDate::currentDate().year() - 18));
            birth->setFocus(); return;
        }
        if (agronomist_person && (start_year->value() < birth->value() + 18 ||
            start_year->value() > QDate::currentDate().year() ||
            experience->value() < 0 || experience->value() > 100)) {
            QMessageBox::warning(&dialog, "Некорректные данные агронома",
                "Год начала работы должен быть не раньше 18-летия и не позже текущего года. Стаж должен быть от 0 до 100 лет. Исправьте данные.");
            return;
        }
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    if (first->text().trimmed().isEmpty() || last->text().trimmed().isEmpty()) { QMessageBox::warning(this, "Проверка данных", "Имя и фамилия обязательны."); return; }
    if (agronomist_person && (start_year->value() < birth->value() + 18 ||
        start_year->value() > QDate::currentDate().year() ||
        experience->value() > QDate::currentDate().year() - start_year->value())) {
        QMessageBox::warning(this, "Некорректные данные агронома",
            "Год начала работы должен быть не раньше 18-летия и не позже текущего года. Стаж должен быть от 0 до количества лет с начала работы по текущий год. Исправьте данные.");
        return;
    }
    const std::string old_full_name = person->get_full_name();
    const QString proposed_full_name = (first->text().trimmed() + " " + last->text().trimmed() +
        (middle->text().trimmed().isEmpty() ? QString() : " " + middle->text().trimmed())).simplified();
    for (std::size_t other_index = 0; other_index < state_.model.humans_.size(); ++other_index) {
        if (static_cast<int>(other_index) == human_index || !state_.model.humans_[other_index]) continue;
        if (QString::fromStdString(state_.model.humans_[other_index]->get_full_name()).compare(proposed_full_name, Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(this, "Сотрудник уже существует", "Сотрудник с таким ФИО уже есть в списке.");
            return;
        }
    }
    if (operator_person && QString::fromStdString(old_full_name) == state_.model.current_operator_name_ && access && access->value() < 5) {
        QMessageBox::warning(this, "Ограничение прав", "Нельзя понизить уровень доступа текущего главного оператора ниже 5.");
        return;
    }
    const std::string new_full_name = proposed_full_name.toUtf8().toStdString();
    if (operator_person) {
        Authorization_manager authorization(QDir(state_.paths.farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
        if (QString::fromStdString(old_full_name) == state_.model.current_operator_name_) {
            bool login_ok = false;
            const QString current_login = QInputDialog::getText(this, "Подтверждение владельца теплицы",
                "Введите текущий логин этого оператора:", QLineEdit::Normal, QString(), &login_ok).trimmed();
            if (!login_ok || current_login.isEmpty()) return;
            bool password_ok = false;
            const QString current_password = QInputDialog::getText(this, "Подтверждение владельца теплицы",
                "Введите текущий пароль этого оператора:", QLineEdit::Password, QString(), &password_ok);
            if (!password_ok || current_password.isEmpty()) return;
            if (!authorization.authenticate(old_full_name, current_login.toUtf8().toStdString(),
                                            current_password.toUtf8().toStdString())) {
                QMessageBox::warning(this, "Проверка не пройдена",
                    "Пароль текущего оператора не подтверждён. Данные оператора и владелец теплицы не изменены.");
                return;
            }
        }
        const std::string new_login = account_login ? account_login->text().trimmed().toUtf8().toStdString() : std::string();
        const std::string new_password = account_password ? account_password->text().toUtf8().toStdString() : std::string();
        if (authorization.has_account(old_full_name) &&
            (old_full_name != new_full_name || !new_login.empty() || !new_password.empty())) {
            if (std::string auth_error; !authorization.rename_account(old_full_name, new_full_name,
                    new_login, new_password, &auth_error)) {
                QMessageBox::warning(this, "Учётная запись не изменена", QString::fromStdString(auth_error));
                return;
            }
        } else if (!authorization.has_account(old_full_name) && (!new_login.empty() || !new_password.empty())) {
            if (std::string auth_error; !authorization.create_account(new_full_name, new_login, new_password, &auth_error)) {
                QMessageBox::warning(this, "Учётная запись не создана", QString::fromStdString(auth_error));
                return;
            }
        }
        if (old_full_name != new_full_name) {
            state_.model.greenhouse_manager_.rename_owner(old_full_name, new_full_name);
            state_.model.greenhouse_manager_.save_manifest(state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
            if (state_.model.current_operator_name_ == QString::fromStdString(old_full_name))
                state_.model.current_operator_name_ = QString::fromStdString(new_full_name);
        }
    }
    person->set_first_name(first->text().trimmed().toUtf8().toStdString());
    person->set_last_name(last->text().trimmed().toUtf8().toStdString());
    person->set_middle_name(middle->text().trimmed().toUtf8().toStdString());
    person->set_gender(gender->currentData().toString().toUtf8().toStdString());
    if (agronomist_person) {
        agronomist_person->set_agronomist_data(static_cast<std::size_t>(birth->value()), start_year->value(), experience->value());
    } else {
        person->set_birth_date(static_cast<std::size_t>(birth->value()));
    }
    if (operator_person) { operator_person->set_shift(shift->currentData().toString().toUtf8().toStdString()); operator_person->set_access_level(access->value()); }
    try {
        Human_loader::save(state_.paths.farm_humans_path_.toUtf8().toStdString(), state_.model.humans_);
        if (state_.widgets.operator_label_ && operator_person)
            state_.widgets.operator_label_->setText("Текущий оператор: " + state_.model.current_operator_name_ + " (Администратор)");
        refresh_humans_view();
        log("Кадровые данные сотрудника изменены администратором.");
        log_business_action("Изменены кадровые данные сотрудника", "Администратор");
        save_current_data(false);
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Сохранение кадровых изменений");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Сохранение кадровых изменений: ошибка пути");
    }
}



void MainWindow::on_remove_human_clicked(int human_index) {
    bool is_admin = false;
    for (const auto& candidate : state_.model.humans_) {
        if (candidate && QString::fromStdString(candidate->get_full_name()) == state_.model.current_operator_name_) {
            const auto* op = dynamic_cast<const Operator*>(candidate.get());
            is_admin = op && op->get_access_level() >= 5;
            break;
        }
    }
    if (!is_admin) {
        QMessageBox::warning(this, "Недостаточно прав", "Удалять сотрудников может только администратор (уровень доступа 5).");
        return;
    }
    if (human_index < 0 || static_cast<std::size_t>(human_index) >= state_.model.humans_.size()) return;
    Human* person = state_.model.humans_[static_cast<std::size_t>(human_index)].get();
    if (!person) return;
    const QString full_name = QString::fromStdString(person->get_full_name());
    if (full_name == state_.model.current_operator_name_) {
        QMessageBox::warning(this, "Нельзя удалить себя", "Нельзя удалить учётную запись администратора, под которой выполнен вход.");
        return;
    }
    for (const auto& greenhouse_entry : state_.model.greenhouse_manager_.all()) {
        if (greenhouse_entry.owner_operator == full_name.toUtf8().toStdString()) {
            QMessageBox::warning(this, "Оператор владеет теплицей",
                "Нельзя удалить оператора, за которым закреплена теплица «" +
                QString::fromStdString(greenhouse_entry.name) +
                "». Владелец теплицы не меняется.");
            return;
        }
    }
    if (person->get_role() == "Agronomist") {
        const std::string employee_name = person->get_full_name();
        for (std::size_t greenhouse_index = 0; greenhouse_index < state_.model.greenhouse_manager_.all().size(); ++greenhouse_index) {
            const Greenhouse* greenhouse = state_.model.greenhouse_manager_.model_at(greenhouse_index);
            if (!greenhouse) continue;
            for (std::size_t equipment_index = 0; equipment_index < greenhouse->get_equipment_count(); ++equipment_index) {
                const Equipment* equipment = greenhouse->get_equipment(equipment_index);
                if (equipment && equipment->get_repair_in_progress() &&
                    std::find(equipment->get_repair_agronomists().begin(), equipment->get_repair_agronomists().end(), employee_name) != equipment->get_repair_agronomists().end()) {
                    QMessageBox::warning(this, "Сотрудник занят",
                        "Нельзя удалить агронома во время ремонта оборудования. Дождитесь завершения ремонта.");
                    return;
                }
            }
        }
    }
    if (QMessageBox::question(this, "Удаление сотрудника",
        QString("Удалить сотрудника «%1»? Это действие нельзя отменить.").arg(full_name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    try {
        if (dynamic_cast<Operator*>(person)) {
            Authorization_manager authorization(QDir(state_.paths.farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
            std::string auth_error;
            if (authorization.has_account(person->get_full_name()) &&
                !authorization.remove_account(person->get_full_name(), &auth_error)) {
                QMessageBox::warning(this, "Учётная запись", QString::fromStdString(auth_error));
                return;
            }
        }
        if (person->get_role() == "Agronomist") {
            const std::string removed_name = person->get_full_name();
            for (std::size_t greenhouse_index = 0; greenhouse_index < state_.model.greenhouse_manager_.all().size(); ++greenhouse_index) {
                Greenhouse* greenhouse = state_.model.greenhouse_manager_.model_at(greenhouse_index);
                if (!greenhouse) continue;
                for (std::size_t bed_index = 0; bed_index < greenhouse->get_bed_count(); ++bed_index) {
                    Bed* bed = greenhouse->get_bed(bed_index);
                    if (bed && bed->get_agronomist_name() == removed_name) bed->set_agronomist_name("");
                }
            }
            const auto previous_order_count = state_.runtime.procurement_orders_.size();
            state_.runtime.procurement_orders_.erase(
                std::remove_if(state_.runtime.procurement_orders_.begin(), state_.runtime.procurement_orders_.end(),
                    [&removed_name](const auto& order) { return order.agronomist == removed_name; }),
                state_.runtime.procurement_orders_.end());
            if (state_.runtime.procurement_orders_.size() != previous_order_count)
                log("Незавершённые заказы удалённого агронома отменены.");
        }
        state_.model.humans_.erase(state_.model.humans_.begin() + human_index);
        Human_loader::save(state_.paths.farm_humans_path_.toUtf8().toStdString(), state_.model.humans_);
        state_.runtime.agronomist_action_times_.erase(full_name.toUtf8().toStdString());
        state_.runtime.agronomist_rest_until_.erase(full_name.toUtf8().toStdString());
        refresh_humans_view();
        save_current_data(false);
        log(QString("Сотрудник удалён администратором: %1").arg(full_name));
        log_business_action(QString("Удаление сотрудника: %1").arg(full_name), "Администратор");
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Удаление сотрудника");
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Удаление сотрудника: ошибка пути");
    }
}
