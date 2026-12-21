#include "Class/Manager/File_manager/Header/Path_utils.h"
#include "Class/Logger/Header/System_logger.h"
#include <QDateTime>
#include <QDebug>
#include <QFileInfo>
#include <QFile>
#include <QDir>
#include <QCoreApplication>
#include <QTextStream>
#include <filesystem>

System_logger* System_logger::active_logger_ = nullptr;

System_logger::System_logger(const std::string& filepath) {
    active_logger_ = this;
    const QString path = QString::fromUtf8(filepath.data(), static_cast<int>(filepath.size()));
    if (const QString parent = QFileInfo(path).absolutePath(); !QDir().mkpath(parent)) {
        qWarning() << "System_logger: не удалось создать каталог" << parent;
    }
    file_.open(path_from_utf8(filepath), std::ios::out | std::ios::app);
    if (!file_.is_open()) {
        qWarning() << "System_logger: не удалось открыть файл журнала" << path;
    }
}

System_logger::~System_logger() noexcept {
    if (active_logger_ == this) active_logger_ = nullptr;
    try {
        if (file_.is_open()) {
            file_.flush();
            file_.close();
        }
    } catch (const std::ios_base::failure& error) {
        // Деструктор не передаёт ошибку записи вызывающему коду, но фиксирует её.
        qWarning() << "System_logger: ошибка закрытия журнала:" << error.what();
    }
}

void System_logger::log(const std::string& message) {
    if (!file_.is_open()) {
        qWarning() << "System_logger: запись пропущена — файл не открыт";
        return;
    }
    const QString time = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    file_ << "[" << time.toStdString() << "] " << message << '\n';
    file_.flush();
    if (!file_) {
        qWarning() << "System_logger: ошибка записи или сброса журнала";
    }
}

void System_logger::log_dialog_error(const std::string& title, const std::string& message,
                                     const std::string& level) {
    const std::string entry = "[" + level + "] Окно сообщения: " + title + " | " + message;
    if (active_logger_) {
        active_logger_->log(entry);
        return;
    }

    // Ранние окна (например, во время начальной настройки) могут появиться
    // до создания MainWindow и System_logger. Не теряем такие ошибки.
#ifdef GREENHOUSE_PROJECT_DIR
    const QString root = QString::fromUtf8(GREENHOUSE_PROJECT_DIR);
#else
    const QString root = QCoreApplication::applicationDirPath();
#endif
    const QString log_dir = QDir(root).filePath("logs");
    if (!QDir().mkpath(log_dir)) return;
    QFile file(QDir(log_dir).filePath("system_log.txt"));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;
    QTextStream stream(&file);
    stream << "[" << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz")
           << "] " << QString::fromUtf8(entry.data(), static_cast<int>(entry.size())) << "\n";
    stream.flush();
}
