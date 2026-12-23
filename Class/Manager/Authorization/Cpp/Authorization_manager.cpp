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

QString normalized_person_name(const QString& value);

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
        } else if (normalized_person_name(fields[0]) == normalized_person_name(expected_operator) ||
                   fields[1].trimmed().compare(expected_login.trimmed(), Qt::CaseInsensitive) == 0) {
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

bool read_existing_account_data(const QString& file_path, std::string_view operator_name,
                                std::string_view login, QByteArray* old_data,
                                std::string* error) {
    QFile existing(file_path);
    if (!existing.exists()) return true;
    if (!existing.open(QIODevice::ReadOnly | QIODevice::Text)) {
        assign_error(error, "Не удалось прочитать файл учётных записей.");
        return false;
    }
    if (has_conflicting_account(existing, operator_name, login, error)) return false;
    existing.close();

    QFile previous(file_path);
    if (!previous.open(QIODevice::ReadOnly | QIODevice::Text)) {
        assign_error(error, "Не удалось повторно прочитать файл учётных записей.");
        return false;
    }
    *old_data = previous.readAll();
    if (previous.error() != QFileDevice::NoError) {
        assign_error(error, "Не удалось сохранить прежние учётные записи.");
        return false;
    }
    return true;
}

bool build_account_record(std::string_view operator_name, std::string_view login,
                          std::string_view password, const Password_hasher& hasher,
                          QByteArray* record, std::string* error) {
    const QString salt = create_salt();
    const std::string password_value(password);
    const std::string salt_value = salt.toStdString();
    const std::string encoded = hasher.hash_password(password_value, salt_value);
    if (encoded.empty()) {
        assign_error(error, "Не удалось вычислить хеш пароля. Проверьте поддержку SHA-256 в сборке Qt.");
        return false;
    }
    if (!hasher.verify_password(password_value, salt_value, encoded)) {
        assign_error(error, "Контрольная проверка вычисленного хеша не пройдена. Учётная запись не сохранена.");
        return false;
    }
    *record = QString::fromUtf8(operator_name.data(), static_cast<int>(operator_name.size())).toUtf8()
        + '|' + QString::fromUtf8(login.data(), static_cast<int>(login.size())).toUtf8()
        + '|' + salt.toUtf8() + '|' + QByteArray::fromStdString(encoded) + '\n';
    return true;
}

bool write_account_record(const QString& file_path, const QByteArray& old_data,
                          const QByteArray& record, std::string* error) {
    QSaveFile file(file_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        assign_error(error, "Не удалось безопасно открыть файл учётных записей для записи.");
        return false;
    }
    if (!old_data.isEmpty() &&
        (file.write(old_data) != old_data.size() ||
         (!old_data.endsWith('\n') && file.write("\n") != 1))) {
        file.cancelWriting();
        assign_error(error, "Не удалось сохранить прежние учётные записи.");
        return false;
    }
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

struct Account_update_request {
    std::string_view operator_name;
    const QString& login;
    std::string_view password;
    const Password_hasher& hasher;
};

bool update_account_lines(QTextStream& input, const Account_update_request& request,
                          QStringList* lines, bool* found, std::string* error) {
    const QString expected_operator = QString::fromUtf8(
        request.operator_name.data(), static_cast<int>(request.operator_name.size()));
    const std::string password_value(request.password);
    while (!input.atEnd()) {
        QString line = input.readLine();
        const QStringList fields = line.split('|');
        if (fields.size() != 4) {
            lines->append(line);
            continue;
        }
        if (normalized_person_name(fields[0]) == normalized_person_name(expected_operator)) {
            const QString salt = create_salt();
            const std::string salt_value = salt.toStdString();
            const std::string hash = request.hasher.hash_password(password_value, salt_value);
            if (hash.empty() || !request.hasher.verify_password(password_value, salt_value, hash)) {
                assign_error(error, "Не удалось сформировать контрольный хеш нового пароля.");
                return false;
            }
            line = fields[0] + '|' + request.login + '|' + salt +
                '|' + QString::fromUtf8(hash.data(), static_cast<int>(hash.size()));
            *found = true;
        } else if (fields[1].trimmed().compare(request.login.trimmed(), Qt::CaseInsensitive) == 0) {
            assign_error(error, "Этот логин уже занят другим сотрудником.");
            return false;
        }
        lines->append(line);
    }
    return true;
}

struct Rename_account_request {
    const QString& old_name;
    const QString& new_name;
    std::string_view login;
    std::string_view password;
    bool update_login;
    bool update_password;
    const Password_hasher& hasher;
};

QString normalized_person_name(const QString& value) {
    return value.simplified().toCaseFolded();
}

bool update_renamed_account_line(const QString& source_line,
                                 const Rename_account_request& request,
                                 QString* output_line, bool* is_target,
                                 std::string* error) {
    const QStringList fields = source_line.split('|');
    *is_target = false;
    if (fields.size() != 4) {
        *output_line = source_line;
        return true;
    }
    const QString stored_name = normalized_person_name(fields[0]);
    const QString old_name = normalized_person_name(request.old_name);
    if (const QString new_name = normalized_person_name(request.new_name);
        stored_name == new_name && stored_name != old_name) {
        assign_error(error, "Оператор с таким ФИО уже существует в учётных записях.");
        return false;
    }
    if (stored_name != old_name) {
        if (const QString requested_login = QString::fromUtf8(
                request.login.data(), static_cast<int>(request.login.size()));
            request.update_login && fields[1].compare(requested_login, Qt::CaseInsensitive) == 0) {
            assign_error(error, "Этот логин уже занят другим сотрудником.");
            return false;
        }
        *output_line = source_line;
        return true;
    }

    QString updated_login = fields[1];
    QString salt = fields[2];
    QString hash = fields[3];
    if (request.update_login) {
        updated_login = QString::fromUtf8(request.login.data(), static_cast<int>(request.login.size()));
    }
    if (request.update_password) {
        salt = create_salt();
        const std::string password_value(request.password);
        const std::string salt_value = salt.toStdString();
        const std::string encoded_hash = request.hasher.hash_password(password_value, salt_value);
        if (encoded_hash.empty() ||
            !request.hasher.verify_password(password_value, salt_value, encoded_hash)) {
            assign_error(error, "Не удалось сформировать контрольный хеш нового пароля.");
            return false;
        }
        hash = QString::fromUtf8(encoded_hash.data(), static_cast<int>(encoded_hash.size()));
    }
    *output_line = request.new_name + '|' + updated_login + '|' + salt + '|' + hash;
    *is_target = true;
    return true;
}

}

Authorization_manager::Authorization_manager(std::string path)
    : credentials_file_(std::move(path)) {}

bool Authorization_manager::has_account(std::string_view operator_name) const {
    QFile file(QString::fromUtf8(credentials_file_.data(), static_cast<int>(credentials_file_.size())));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream in(&file);
    while (!in.atEnd()) {
        QString line = in.readLine();
        if (!line.isEmpty() && line.front() == QChar::ByteOrderMark) line.remove(0, 1);
        const QStringList fields = line.split('|');
        if (fields.size() == 4 && normalized_person_name(fields[0]) == normalized_person_name(
                QString::fromUtf8(operator_name.data(), static_cast<int>(operator_name.size()))) &&
            !fields[1].trimmed().isEmpty() && !fields[2].trimmed().isEmpty() && !fields[3].trimmed().isEmpty()) return true;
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
    if (!validate_credentials(login, password, error) ||
        !ensure_credentials_directory(credentials_file_, error)) {
        return false;
    }

    const QString file_path = QString::fromUtf8(
        credentials_file_.data(), static_cast<int>(credentials_file_.size()));
    QByteArray old_data;
    if (!read_existing_account_data(file_path, operator_name, login, &old_data, error)) {
        return false;
    }

    QByteArray record;
    if (!build_account_record(operator_name, login, password, *password_hasher_, &record, error)) {
        return false;
    }
    return write_account_record(file_path, old_data, record, error);
}

bool Authorization_manager::update_account(std::string_view operator_name,
        std::string_view login, std::string_view password, std::string* error) const {
    if (error) error->clear();
    const QString qlogin = QString::fromUtf8(login.data(), static_cast<int>(login.size()));
    if (operator_name.empty() || !validate_credentials(login, password, error)) {
        return false;
    }

    QFile file(QString::fromUtf8(
        credentials_file_.data(), static_cast<int>(credentials_file_.size())));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        assign_error(error, "Не удалось прочитать файл учётных записей.");
        return false;
    }

    QStringList lines;
    bool found = false;
    if (QTextStream input(&file); !update_account_lines(input,
            Account_update_request{operator_name, qlogin, password, *password_hasher_},
            &lines, &found, error)) {
        return false;
    }
    const QString file_name = file.fileName();
    file.close();
    if (!found) {
        assign_error(error, "Учётная запись сотрудника не найдена.");
        return false;
    }

    QSaveFile replacement(file_name);
    if (!replacement.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error) *error = std::string("Не удалось открыть файл для безопасного обновления: ") +
            replacement.errorString().toStdString();
        return false;
    }
    QTextStream output(&replacement);
    for (const QString& line : lines) output << line << '\n';
    output.flush();
    if (output.status() != QTextStream::Ok || !replacement.commit()) {
        if (error) *error = std::string("Не удалось сохранить изменения учётной записи: ") +
            replacement.errorString().toStdString();
        return false;
    }
    return true;
}

bool Authorization_manager::rename_account(std::string_view old_operator_name,
        std::string_view new_operator_name, std::string_view login,
        std::string_view password, std::string* error) const {
    if (error) error->clear();
    const QString old_name = QString::fromUtf8(
        old_operator_name.data(), static_cast<int>(old_operator_name.size()));
    const QString new_name = QString::fromUtf8(
        new_operator_name.data(), static_cast<int>(new_operator_name.size()));
    if (old_name.trimmed().isEmpty() || new_name.trimmed().isEmpty()) {
        assign_error(error, "ФИО оператора не может быть пустым.");
        return false;
    }

    const bool update_login = !login.empty();
    const bool update_password = !password.empty();
    if (update_login && !QRegularExpression("^[A-Za-z0-9_.-]{3,20}$")
            .match(QString::fromUtf8(login.data(), static_cast<int>(login.size()))).hasMatch()) {
        assign_error(error, "Новый логин должен содержать 3–20 символов: латинские буквы, цифры, точку, дефис или подчёркивание.");
        return false;
    }
    if (update_password && !QRegularExpression("^[A-Za-z0-9!@#$%^&*()_+=.,:;?-]{8,50}$")
            .match(QString::fromUtf8(password.data(), static_cast<int>(password.size()))).hasMatch()) {
        assign_error(error, "Новый пароль должен содержать 8–50 допустимых символов без пробелов.");
        return false;
    }

    QFile source(QString::fromUtf8(
        credentials_file_.data(), static_cast<int>(credentials_file_.size())));
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text)) {
        assign_error(error, "Не удалось прочитать файл учётных записей.");
        return false;
    }

    QStringList lines;
    bool found = false;
    QTextStream input(&source);
    while (!input.atEnd()) {
        const QString source_line = input.readLine();
        QString updated_line;
        bool is_target = false;
        if (!update_renamed_account_line(source_line,
                Rename_account_request{old_name, new_name, login, password,
                                       update_login, update_password, *password_hasher_},
                &updated_line, &is_target, error)) {
            return false;
        }
        lines.append(updated_line);
        found = found || is_target;
    }

    const QString file_name = source.fileName();
    source.close();
    if (!found) {
        assign_error(error, "Учётная запись оператора не найдена.");
        return false;
    }

    QSaveFile replacement(file_name);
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
    const QString expected_name = normalized_person_name(QString::fromUtf8(
        operator_name.data(), static_cast<int>(operator_name.size())));
    const QString expected_login = QString::fromUtf8(login.data(), static_cast<int>(login.size())).trimmed();
    const std::string password_value(password);
    QTextStream in(&file);
    while (!in.atEnd()) {
        QString line = in.readLine();
        if (!line.isEmpty() && line.front() == QChar::ByteOrderMark) line.remove(0, 1);
        const QStringList fields = line.split('|');
        if (fields.size() != 4 || normalized_person_name(fields[0]) != expected_name ||
            fields[1].trimmed().compare(expected_login, Qt::CaseInsensitive) != 0) continue;
        if (password_hasher_->verify_password(password_value,
                fields[2].trimmed().toStdString(), fields[3].trimmed().toStdString())) return true;
    }
    return false;
}

bool Authorization_manager::authenticate_by_login(std::string_view login,
        std::string_view password, std::string* operator_name) const {
    QFile file(QString::fromUtf8(credentials_file_.data(), static_cast<int>(credentials_file_.size())));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    const QString expected_login = QString::fromUtf8(
        login.data(), static_cast<int>(login.size())).trimmed();
    const std::string password_value(password);
    QTextStream in(&file);
    while (!in.atEnd()) {
        QString line = in.readLine();
        if (!line.isEmpty() && line.front() == QChar::ByteOrderMark) line.remove(0, 1);
        if (line.trimmed().isEmpty()) continue;
        const QStringList fields = line.split('|');
        if (fields.size() != 4 || fields[1].trimmed().compare(
                expected_login, Qt::CaseInsensitive) != 0) continue;
        // Не прекращаем поиск после первой записи с таким логином:
        // повреждённые/старые дубликаты не должны блокировать корректную запись.
        if (!password_hasher_->verify_password(password_value,
                fields[2].trimmed().toStdString(), fields[3].trimmed().toStdString())) continue;
        if (operator_name) *operator_name = fields[0].trimmed().toUtf8().toStdString();
        return true;
    }
    return false;
}

bool Authorization_manager::remove_account(std::string_view operator_name, std::string* error) const {
    if (error) error->clear();
    QFile file(QString::fromUtf8(credentials_file_.data(), static_cast<int>(credentials_file_.size())));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        assign_error(error, "Не удалось прочитать файл учётных записей.");
        return false;
    }
    const QString target = normalized_person_name(QString::fromUtf8(
        operator_name.data(), static_cast<int>(operator_name.size())));
    QStringList retained;
    bool removed = false;
    QTextStream input(&file);
    while (!input.atEnd()) {
        const QString line = input.readLine();
        if (const QStringList fields = line.split('|');
            fields.size() == 4 && normalized_person_name(fields[0]) == target) {
            removed = true;
            continue;
        }
        retained << line;
    }
    const QString file_name = file.fileName();
    file.close();
    if (!removed) {
        assign_error(error, "Учётная запись сотрудника не найдена.");
        return false;
    }
    QSaveFile replacement(file_name);
    if (!replacement.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error) *error = std::string("Не удалось безопасно открыть файл учётных записей: ") +
            replacement.errorString().toStdString();
        return false;
    }
    QTextStream output(&replacement);
    for (const QString& line : retained) output << line << '\n';
    output.flush();
    if (output.status() != QTextStream::Ok || !replacement.commit()) {
        if (error) *error = std::string("Не удалось безопасно сохранить файл учётных записей: ") +
            replacement.errorString().toStdString();
        return false;
    }
    return true;
}
