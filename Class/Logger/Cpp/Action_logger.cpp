#include "Class/Manager/File_manager/Header/Path_utils.h"
#include "Class/Logger/Header/Action_logger.h"
#include <QDateTime>
#include <QDebug>
#include <QFileInfo>
#include <QDir>
#include <filesystem>

Action_logger::Action_logger(const std::string& filepath) {
    const QString path = QString::fromUtf8(filepath.data(), static_cast<int>(filepath.size()));
    if (const QString parent = QFileInfo(path).absolutePath(); !QDir().mkpath(parent)) {
        qWarning() << "Action_logger: не удалось создать каталог" << parent;
    }
    file_.open(path_from_utf8(filepath), std::ios::out | std::ios::app);
    if (!file_.is_open()) {
        qWarning() << "Action_logger: не удалось открыть файл журнала" << path;
    }
}

Action_logger::~Action_logger() noexcept {
    try {
        if (file_.is_open()) {
            file_.flush();
            file_.close();
        }
    } catch (const std::ios_base::failure& error) {
        // Деструктор не передаёт ошибку записи вызывающему коду, но фиксирует её.
        qWarning() << "Action_logger: ошибка закрытия журнала:" << error.what();
    }
}

void Action_logger::log_action(const std::string& role, const std::string& name, const std::string& action) {
    if (!file_.is_open()) {
        qWarning() << "Action_logger: запись пропущена — файл не открыт";
        return;
    }
    const QString time = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    file_ << "[" << time.toStdString() << "] "
          << "[" << role << ": " << name << "] "
          << action << '\n';
    file_.flush();
}
