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
    const QRegularExpression russian_text("^[А-Яа-яЁё0-9 _-]*$");
    first_name->setValidator(make_parent_owned<QRegularExpressionValidator>(russian_text, first_name));
    last_name->setValidator(make_parent_owned<QRegularExpressionValidator>(russian_text, last_name));
    middle_name->setValidator(make_parent_owned<QRegularExpressionValidator>(russian_text, middle_name));
    auto* birth_year = make_parent_owned<QSpinBox>(&dialog);
    birth_year->setRange(1900, QDate::currentDate().year());
    birth_year->setMinimum(1900);
    birth_year->setToolTip("Допустимый диапазон: с 1900 года по текущий год включительно.");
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
    start_year->setRange(1970, QDate::currentDate().year());
    start_year->setValue(QDate::currentDate().year());
    auto* experience = make_parent_owned<QSpinBox>(&dialog);
    experience->setRange(0, 60);
    experience->setValue(0);
    auto* login_edit = make_parent_owned<QLineEdit>(&dialog);
    login_edit->setValidator(make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[A-Za-z0-9_.-]{3,32}$"), login_edit));
    login_edit->setPlaceholderText("Только латинские буквы и цифры");
    auto* password_edit = make_parent_owned<QLineEdit>(&dialog);
    password_edit->setEchoMode(QLineEdit::Password);
    auto* confirm_password_edit = make_parent_owned<QLineEdit>(&dialog);
    confirm_password_edit->setEchoMode(QLineEdit::Password);
    login_edit->setPlaceholderText("Логин оператора");
    password_edit->setPlaceholderText("Не менее 8 символов");
    confirm_password_edit->setPlaceholderText("Повторите пароль");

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

    auto update_role_fields = [role_box, shift_box, access_level, start_year, experience, login_edit, password_edit, confirm_password_edit]() {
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
        [&dialog, first_name, last_name, role_box, login_edit, password_edit, confirm_password_edit]() {
        if (first_name->text().trimmed().isEmpty() || last_name->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Не заполнены данные", "Имя и фамилия обязательны.");
            return;
        }
        if (role_box->currentData().toString() == "Operator" &&
            (!QRegularExpression("^[A-Za-z0-9_.-]{3,32}$").match(login_edit->text().trimmed()).hasMatch() ||
             login_edit->text().trimmed().isEmpty() || password_edit->text().size() < 8 ||
             password_edit->text() != confirm_password_edit->text())) {
            QMessageBox::warning(&dialog, "Данные учётной записи", "Укажите логин, пароль не короче 8 символов и повторите пароль без ошибок.");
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
        const std::size_t birth = static_cast<std::size_t>(birth_year->value());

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
    // Имя оператора используется как ключ его учётной записи в auth.txt.
    // Чтобы не потерять связь с логином, переименование оператора здесь запрещено.
    if (dynamic_cast<Operator*>(person)) {
        first->setReadOnly(true); last->setReadOnly(true); middle->setReadOnly(true);
        first->setToolTip("ФИО оператора связано с учётной записью и не переименовывается в этом окне.");
    }
    auto* birth = make_parent_owned<QSpinBox>(&dialog); birth->setRange(1900, QDate::currentDate().year()); birth->setMinimum(1900); birth->setToolTip("Допустимый диапазон: с 1900 года по текущий год включительно."); birth->setValue(static_cast<int>(person->get_birth_date()));
    auto* gender = make_parent_owned<QComboBox>(&dialog); gender->addItem("Мужской", "M"); gender->addItem("Женский", "F"); gender->setCurrentIndex(person->get_gender() == "F" ? 1 : 0);
    form->addRow("Имя:", first); form->addRow("Фамилия:", last); form->addRow("Отчество:", middle);
    form->addRow("Год рождения:", birth); form->addRow("Пол:", gender);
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
        start_year = make_parent_owned<QSpinBox>(&dialog); start_year->setRange(1970, QDate::currentDate().year()); start_year->setValue(agronomist_person->get_start_year());
        experience = make_parent_owned<QSpinBox>(&dialog); experience->setRange(0, 60); experience->setValue(agronomist_person->get_experience_years());
        form->addRow("Год начала работы:", start_year); form->addRow("Стаж (лет):", experience);
    }
    QLineEdit* account_login = nullptr;
    QLineEdit* account_password = nullptr;
    if (operator_person) {
        account_login = make_parent_owned<QLineEdit>(&dialog);
        account_password = make_parent_owned<QLineEdit>(&dialog); account_password->setEchoMode(QLineEdit::Password);
        account_login->setPlaceholderText("Новый логин (латиница)");
        account_password->setPlaceholderText("Новый пароль — от 8 символов");
        account_login->setValidator(make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[A-Za-z0-9_.-]{3,32}$"), account_login));
        form->addRow("Новый логин:", account_login);
        form->addRow("Новый пароль:", account_password);
    }
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons); connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    if (first->text().trimmed().isEmpty() || last->text().trimmed().isEmpty()) { QMessageBox::warning(this, "Проверка данных", "Имя и фамилия обязательны."); return; }
    person->set_first_name(first->text().trimmed().toUtf8().toStdString()); person->set_last_name(last->text().trimmed().toUtf8().toStdString());
    person->set_middle_name(middle->text().trimmed().toUtf8().toStdString()); person->set_birth_date(static_cast<std::size_t>(birth->value())); person->set_gender(gender->currentData().toString().toUtf8().toStdString());
    if (operator_person) { operator_person->set_shift(shift->currentData().toString().toUtf8().toStdString()); operator_person->set_access_level(access->value()); }
    if (agronomist_person) { agronomist_person->set_start_year(start_year->value()); agronomist_person->set_experience_years(experience->value()); }
    try {
        Human_loader::save(state_.paths.farm_humans_path_.toUtf8().toStdString(), state_.model.humans_);
        if (operator_person && account_login && account_password &&
            !account_login->text().trimmed().isEmpty() && !account_password->text().isEmpty()) {
            Authorization_manager authorization(QDir(state_.paths.farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
            if (std::string auth_error; !authorization.update_account(
                    person->get_full_name(), account_login->text().trimmed().toUtf8().toStdString(),
                    account_password->text().toUtf8().toStdString(), &auth_error)) {
                throw Invalid_argument_exception("account", auth_error);
            }
            log("Логин и пароль оператора обновлены администратором.");
            log_business_action("Обновлены учётные данные оператора", "Администратор");
        }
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

