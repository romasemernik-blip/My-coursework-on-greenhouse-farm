#include "Class/Logger/Header/System_logger.h"
#include <QDateTime>
#include <QDebug>
#include <QFileInfo>
#include <QDir>
#include <filesystem>

System_logger::System_logger(const std::string& filepath) {
    const QString path = QString::fromUtf8(filepath.data(), static_cast<int>(filepath.size()));
    const QString parent = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(parent)) {
        qWarning() << "System_logger: не удалось создать каталог" << parent;
    }
    file_.open(std::filesystem::u8path(filepath), std::ios::out | std::ios::app);
    if (!file_.is_open()) {
        qWarning() << "System_logger: не удалось открыть файл журнала" << path;
    }
}

System_logger::~System_logger() noexcept {
    try {
        if (file_.is_open()) {
            file_.flush();
            file_.close();
        }
    } catch (...) {
        // Ошибка финальной записи не должна прерывать уничтожение объекта.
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
}
