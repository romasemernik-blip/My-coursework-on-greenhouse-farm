#include "Class/Manager/Authorization/Header/Authorization_manager.h"
#include <QFile>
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
    if (const bool valid_login = QRegularExpression("^[A-Za-z0-9_.-]{3,32}$")
            .match(QString::fromUtf8(login.data(), static_cast<int>(login.size()))).hasMatch();
        valid_login && password.size() >= 8) {
        return true;
    }
    assign_error(error, "Логин должен содержать 3–32 латинских символа/цифры/._-; пароль — не менее 8 символов.");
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
    QFile file(QString::fromStdString(credentials_file_));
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
    if (!validate_credentials(login, password, error)) {
        return false;
    }
    if (!ensure_credentials_directory(credentials_file_, error)) {
        return false;
    }

    QFile file(QString::fromStdString(credentials_file_));
    if (!file.open(QIODevice::ReadWrite | QIODevice::Text)) {
        assign_error(error, "Не удалось открыть файл учётных записей.");
        return false;
    }
    if (has_conflicting_account(file, operator_name, login, error)) {
        return false;
    }

    const QString salt = create_salt();
    const std::string password_value(password);
    const std::string encoded = password_hasher_->hash_password(password_value, salt.toStdString());
    if (encoded.empty()) {
        assign_error(error, "Не удалось сформировать проверочную запись пароля.");
        return false;
    }
    if (!file.seek(file.size())) {
        assign_error(error, "Не удалось перейти в конец файла учётных записей.");
        return false;
    }

    QTextStream output(&file);
    output << QString::fromUtf8(operator_name.data(), static_cast<int>(operator_name.size())) << '|' << QString::fromUtf8(login.data(), static_cast<int>(login.size())) << '|'
           << salt << '|' << QString::fromStdString(encoded) << '\n';
    output.flush();
    if (output.status() != QTextStream::Ok) {
        assign_error(error, "Ошибка записи учётной записи.");
        return false;
    }
    return true;
}

bool Authorization_manager::update_account(std::string_view operator_name,
        std::string_view login, std::string_view password, std::string* error) const {
    const QString qlogin = QString::fromUtf8(login.data(), static_cast<int>(login.size()));
    if (operator_name.empty() || password.size() < 8 ||
        !QRegularExpression("^[A-Za-z0-9_.-]{3,32}$").match(qlogin).hasMatch()) {
        if (error) *error = "Логин: 3–32 латинских символа/цифры/._-; пароль — не менее 8 символов.";
        return false;
    }
    QFile file(QString::fromStdString(credentials_file_));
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
            line = fields[0] + '|' + qlogin + '|' + salt + '|' + QString::fromStdString(hash);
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
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        if (error) *error = "Не удалось сохранить файл учётных записей.";
        return false;
    }
    QTextStream out(&file); for (const QString& line : lines) out << line << '\n';
    out.flush(); return out.status() == QTextStream::Ok;
}

bool Authorization_manager::authenticate(std::string_view operator_name,
        std::string_view login, std::string_view password) const {
    QFile file(QString::fromStdString(credentials_file_));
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
    QFile file(QString::fromStdString(credentials_file_));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QStringList fields = in.readLine().split('|');
        if (fields.size() != 4 || fields[1] != QString::fromUtf8(login.data(), static_cast<int>(login.size()))) continue;
        if (const std::string password_value(password);
            !password_hasher_->verify_password(password_value, fields[2].toStdString(), fields[3].toStdString())) {
            return false;
        }
        if (operator_name) *operator_name = fields[0].toStdString();
        return true;
    }
    return false;
}
