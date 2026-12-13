#include "Class/Manager/Authorization/Header/Authorization_manager.h"
#include <QFile>
#include <QSaveFile>
#include <QTextStream>
#include <QRandomGenerator>
#include <QStringList>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <utility>
#include <string_view>

namespace {
void assign_error(std::string* error, const char* message) {
    if (error) {
        *error = message;
    }
}

bool validate_credentials(std::string_view login,
                          std::string_view password,
                          std::string* error) {
    const QString password_text = QString::fromUtf8(password.data(), static_cast<int>(password.size()));
    if (const bool valid_login = QRegularExpression("^[A-Za-z0-9_.-]{3,20}$")
            .match(QString::fromUtf8(login.data(), static_cast<int>(login.size()))).hasMatch();
        valid_login && QRegularExpression("^[A-Za-z0-9!@#$%^&*()_+=.,:;?-]{8,50}$")
            .match(password_text).hasMatch()) {
        return true;
    }
    assign_error(error, "Логин: 3–20 символов (латинские буквы, цифры, точка, дефис, подчёркивание). Пароль: 8–50 символов; допустимы латинские буквы, цифры и знаки !@#$%^&*()_+-=.,:;?. Пробелы и другие символы не допускаются.");
    return false;
}

bool ensure_credentials_directory(std::string_view credentials_path,
                                  std::string* error) {
    if (const QFileInfo info(QString::fromUtf8(credentials_path.data(), static_cast<int>(credentials_path.size())));
        QDir().mkpath(info.absolutePath())) {
        return true;
    }
    assign_error(error, "Не удалось создать каталог учётных записей.");
    return false;
}

bool has_conflicting_account(QFile& file,
                             std::string_view operator_name,
                             std::string_view login,
                             std::string* error) {
    QTextStream input(&file);
    const QString expected_operator = QString::fromUtf8(operator_name.data(), static_cast<int>(operator_name.size()));
    const QString expected_login = QString::fromUtf8(login.data(), static_cast<int>(login.size()));
    while (!input.atEnd()) {
        if (const QStringList fields = input.readLine().split('|'); fields.size() < 4) {
            continue;
        } else if (fields[0] == expected_operator || fields[1] == expected_login) {
            assign_error(error, "Для сотрудника уже создана учётная запись или логин занят.");
            return true;
        }
    }
    return false;
}

QString create_salt() {
    auto* generator = QRandomGenerator::system();
    return QString::number(generator->generate64(), 16) +
           QString::number(generator->generate64(), 16);
}
}

Authorization_manager::Authorization_manager(std::string path)
    : credentials_file_(std::move(path)) {}

bool Authorization_manager::has_account(std::string_view operator_name) const {
    QFile file(QString::fromUtf8(credentials_file_.data(), static_cast<int>(credentials_file_.size())));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QStringList fields = in.readLine().split('|');
        if (fields.size() == 4 && fields[0] == QString::fromUtf8(operator_name.data(), static_cast<int>(operator_name.size())) &&
            !fields[1].trimmed().isEmpty() && !fields[2].isEmpty() && !fields[3].isEmpty()) return true;
    }
    return false;
}

bool Authorization_manager::create_account(std::string_view operator_name,
        std::string_view login, std::string_view password, std::string* error) const {
    if (error) error->clear();
    if (operator_name.empty()) {
        assign_error(error, "Не удалось определить сотрудника для учётной записи.");
        return false;
    }
    if (!validate_credentials(login, password, error)) {
        return false;
    }
    if (!ensure_credentials_directory(credentials_file_, error)) {
        return false;
    }

    const QString file_path = QString::fromUtf8(credentials_file_.data(),
                                                static_cast<int>(credentials_file_.size()));
    QFile existing(file_path);
    if (existing.exists()) {
        if (!existing.open(QIODevice::ReadOnly | QIODevice::Text)) {
            assign_error(error, "Не удалось прочитать файл учётных записей.");
            return false;
        }
        if (has_conflicting_account(existing, operator_name, login, error)) {
            return false;
        }
        existing.close();
    }

    const QString salt = create_salt();
    const std::string password_value(password);
    const std::string encoded = password_hasher_->hash_password(password_value, salt.toStdString());
    if (encoded.empty()) {
        assign_error(error, "Не удалось вычислить хеш пароля. Проверьте поддержку SHA-256 в сборке Qt.");
        return false;
    }
    if (!password_hasher_->verify_password(password_value, salt.toStdString(), encoded)) {
        assign_error(error, "Контрольная проверка вычисленного хеша не пройдена. Учётная запись не сохранена.");
        return false;
    }

    QSaveFile file(file_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        assign_error(error, "Не удалось безопасно открыть файл учётных записей для записи.");
        return false;
    }
    if (existing.exists()) {
        QFile previous(file_path);
        if (!previous.open(QIODevice::ReadOnly | QIODevice::Text)) {
            file.cancelWriting();
            assign_error(error, "Не удалось повторно прочитать файл учётных записей.");
            return false;
        }
        const QByteArray old_data = previous.readAll();
        if (previous.error() != QFileDevice::NoError || file.write(old_data) != old_data.size()) {
            file.cancelWriting();
            assign_error(error, "Не удалось сохранить прежние учётные записи.");
            return false;
        }
        if (!old_data.isEmpty() && !old_data.endsWith('\n')) {
            if (file.write("\n") != 1) {
                file.cancelWriting();
                assign_error(error, "Не удалось подготовить новую запись учётной записи.");
                return false;
            }
        }
    }

    const QByteArray record = QString::fromUtf8(operator_name.data(), static_cast<int>(operator_name.size())).toUtf8()
        + '|' + QString::fromUtf8(login.data(), static_cast<int>(login.size())).toUtf8()
        + '|' + salt.toUtf8() + '|' + QByteArray::fromStdString(encoded) + '\n';
    if (file.write(record) != record.size()) {
        file.cancelWriting();
        if (error) *error = std::string("Не удалось записать учётную запись: ") + file.errorString().toStdString();
        return false;
    }
    if (!file.commit()) {
        if (error) *error = std::string("Не удалось завершить сохранение учётной записи: ") + file.errorString().toStdString();
        return false;
    }
    return true;
}

bool Authorization_manager::update_account(std::string_view operator_name,
        std::string_view login, std::string_view password, std::string* error) const {
    const QString qlogin = QString::fromUtf8(login.data(), static_cast<int>(login.size()));
    const QString password_text = QString::fromUtf8(password.data(), static_cast<int>(password.size()));
    if (operator_name.empty() ||
        !QRegularExpression("^[A-Za-z0-9!@#$%^&*()_+=.,:;?-]{8,50}$").match(password_text).hasMatch() ||
        !QRegularExpression("^[A-Za-z0-9_.-]{3,20}$").match(qlogin).hasMatch()) {
        if (error) *error = "Логин: 3–20 символов. Пароль: 8–50 символов; латинские буквы, цифры и знаки !@#$%^&*()_+-=.,:;?. Без пробелов.";
        return false;
    }
    QFile file(QString::fromUtf8(credentials_file_.data(), static_cast<int>(credentials_file_.size())));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = "Не удалось прочитать файл учётных записей.";
        return false;
    }
    QStringList lines; bool found = false;
    QTextStream in(&file);
    while (!in.atEnd()) {
        QString line = in.readLine();
        if (const QStringList fields = line.split('|');
            fields.size() == 4 && fields[0] == QString::fromUtf8(operator_name.data(), static_cast<int>(operator_name.size()))) {
            const QString salt = create_salt();
            const std::string password_value(password);
            const std::string hash = password_hasher_->hash_password(password_value, salt.toStdString());
            if (hash.empty() || !password_hasher_->verify_password(password_value, salt.toStdString(), hash)) {
                if (error) *error = "Не удалось сформировать контрольный хеш нового пароля.";
                return false;
            }
            line = fields[0] + '|' + qlogin + '|' + salt + '|' + QString::fromUtf8(hash.data(), static_cast<int>(hash.size()));
            found = true;
        } else if (fields.size() == 4 && fields[1] == qlogin) {
            if (error) *error = "Этот логин уже занят другим сотрудником.";
            return false;
        }
        lines << line;
    }
    file.close();
    if (!found) {
        if (error) {
            *error = "Учётная запись сотрудника не найдена.";
        }
        return false;
    }
    QSaveFile replacement(file.fileName());
    if (!replacement.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error) *error = std::string("Не удалось открыть файл для безопасного обновления: ") + replacement.errorString().toStdString();
        return false;
    }
    QTextStream out(&replacement);
    for (const QString& line : lines) out << line << '\n';
    out.flush();
    if (out.status() != QTextStream::Ok || !replacement.commit()) {
        if (error) *error = std::string("Не удалось сохранить изменения учётной записи: ") + replacement.errorString().toStdString();
        return false;
    }
    return true;
}

bool Authorization_manager::rename_account(std::string_view old_operator_name,
        std::string_view new_operator_name, std::string_view login,
        std::string_view password, std::string* error) const {
    if (error) error->clear();
    const QString old_name = QString::fromUtf8(old_operator_name.data(), static_cast<int>(old_operator_name.size()));
    const QString new_name = QString::fromUtf8(new_operator_name.data(), static_cast<int>(new_operator_name.size()));
    if (old_name.trimmed().isEmpty() || new_name.trimmed().isEmpty()) {
        assign_error(error, "ФИО оператора не может быть пустым.");
        return false;
    }
    const bool update_credentials = !login.empty() || !password.empty();
    if (update_credentials && !validate_credentials(login, password, error)) return false;
    QFile source(QString::fromUtf8(credentials_file_.data(), static_cast<int>(credentials_file_.size())));
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text)) {
        assign_error(error, "Не удалось прочитать файл учётных записей.");
        return false;
    }
    QStringList lines;
    bool found = false;
    QTextStream input(&source);
    while (!input.atEnd()) {
        QString line = input.readLine();
        const QStringList fields = line.split('|');
        if (fields.size() != 4) { lines << line; continue; }
        if (fields[0] == new_name && fields[0] != old_name) {
            assign_error(error, "Оператор с таким ФИО уже существует в учётных записях.");
            return false;
        }
        if (fields[0] != old_name) {
            if (update_credentials && fields[1] == QString::fromUtf8(login.data(), static_cast<int>(login.size()))) {
                assign_error(error, "Этот логин уже занят другим сотрудником.");
                return false;
            }
            lines << line;
            continue;
        }
        QString updated_login = fields[1];
        QString salt = fields[2];
        QString hash = fields[3];
        if (update_credentials) {
            updated_login = QString::fromUtf8(login.data(), static_cast<int>(login.size()));
            salt = create_salt();
            const std::string password_value(password);
            hash = QString::fromStdString(password_hasher_->hash_password(password_value, salt.toStdString()));
            if (hash.isEmpty() || !password_hasher_->verify_password(password_value, salt.toStdString(), hash.toStdString())) {
                assign_error(error, "Не удалось сформировать контрольный хеш нового пароля.");
                return false;
            }
        }
        lines << (new_name + '|' + updated_login + '|' + salt + '|' + hash);
        found = true;
    }
    source.close();
    if (!found) {
        assign_error(error, "Учётная запись оператора не найдена.");
        return false;
    }
    QSaveFile replacement(source.fileName());
    if (!replacement.open(QIODevice::WriteOnly | QIODevice::Text)) {
        assign_error(error, "Не удалось безопасно открыть файл учётных записей для записи.");
        return false;
    }
    QTextStream output(&replacement);
    for (const QString& line : lines) output << line << '\n';
    output.flush();
    if (output.status() != QTextStream::Ok || !replacement.commit()) {
        assign_error(error, "Не удалось сохранить обновлённую учётную запись.");
        return false;
    }
    return true;
}

bool Authorization_manager::authenticate(std::string_view operator_name,
        std::string_view login, std::string_view password) const {
    QFile file(QString::fromUtf8(credentials_file_.data(), static_cast<int>(credentials_file_.size())));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QStringList fields = in.readLine().split('|');
        if (fields.size() != 4) continue;
        if (fields[0] == QString::fromUtf8(operator_name.data(), static_cast<int>(operator_name.size())) &&
            fields[1] == QString::fromUtf8(login.data(), static_cast<int>(login.size()))) {
            const std::string password_value(password);
            return password_hasher_->verify_password(password_value, fields[2].toStdString(), fields[3].toStdString());
        }
    }
    return false;
}


bool Authorization_manager::authenticate_by_login(std::string_view login,
        std::string_view password, std::string* operator_name) const {
    QFile file(QString::fromUtf8(credentials_file_.data(), static_cast<int>(credentials_file_.size())));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;
        const QStringList fields = line.split('|');
        if (fields.size() != 4 || fields[1].trimmed() != QString::fromUtf8(login.data(), static_cast<int>(login.size())).trimmed()) continue;
        if (const std::string password_value(password);
            !password_hasher_->verify_password(password_value, fields[2].trimmed().toStdString(), fields[3].trimmed().toStdString())) {
            return false;
        }
        if (operator_name) *operator_name = fields[0].toUtf8().toStdString();
        return true;
    }
    return false;
}

bool Authorization_manager::remove_account(std::string_view operator_name, std::string* error) const {
    QFile file(QString::fromUtf8(credentials_file_.data(), static_cast<int>(credentials_file_.size())));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        assign_error(error, "Не удалось прочитать файл учётных записей.");
        return false;
    }
    const QString target = QString::fromUtf8(operator_name.data(), static_cast<int>(operator_name.size()));
    QStringList retained;
    bool removed = false;
    QTextStream input(&file);
    while (!input.atEnd()) {
        const QString line = input.readLine();
        const QStringList fields = line.split('|');
        if (fields.size() == 4 && fields[0] == target) { removed = true; continue; }
        retained << line;
    }
    file.close();
    if (!removed) { assign_error(error, "Учётная запись сотрудника не найдена."); return false; }
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        assign_error(error, "Не удалось сохранить файл учётных записей.");
        return false;
    }
    QTextStream output(&file);
    for (const QString& line : retained) output << line << '\n';
    output.flush();
    if (output.status() != QTextStream::Ok) { assign_error(error, "Ошибка сохранения учётных записей."); return false; }
    return true;
}
