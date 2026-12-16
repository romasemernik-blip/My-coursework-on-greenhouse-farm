#include <QApplication>
#include <QMessageBox>
#include <QDir>
#include <QFileInfo>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDebug>

#include <exception>
#include <filesystem>
#include <stdexcept>
#include <string>

#include "Class/UI/Header/MainWindow.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Manager/Authorization/Header/Authorization_manager.h"

namespace {

int report_fatal(const QString& title, const QString& text) {
    QMessageBox::critical(nullptr, title, text);
    return 1;
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("GreenhouseSimulator");
    QCoreApplication::setApplicationName("GreenhouseSimulator");

    try {
        MainWindow window;

        if (!StartupController::initialize_startup(window)) {
            // Пользователь отказался от запуска/создания теплицы — это не ошибка.
            return 0;
        }

        window.show();
        return QApplication::exec();
    }
    // 1. Самое конкретное исключение проекта: переполнение теплицы/склада.
    catch (const Greenhouse_full_exception& error) {
        qCritical() << "Greenhouse_full_exception:" << error.what();
        return report_fatal("Теплица переполнена",
            QString("Недостаточно свободного места для запуска.\n\n%1").arg(error.what()));
    }
    // 2. Все остальные исключения предметной области (Invalid_argument, Storage_overflow и т.д.).
    catch (const Greenhouse_exception& error) {
        qCritical() << "Greenhouse_exception:" << error.what();
        return report_fatal("Ошибка тепличного хозяйства",
            QString("Не удалось запустить симулятор.\n\n%1").arg(error.what()));
    }
    // 3. Ошибки файловой системы (отсутствует каталог, нет прав, повреждён путь).
    catch (const std::filesystem::filesystem_error& error) {
        qCritical() << "filesystem_error:" << error.what();
        return report_fatal("Ошибка файловой системы",
            QString("Не удалось получить доступ к файлам данных.\n\n%1").arg(error.what()));
    }
    // 4. Стандартные ошибки времени выполнения (например, из Qt/STL при загрузке).
    catch (const std::invalid_argument& error) {
        qCritical() << "std::invalid_argument:" << error.what();
        return report_fatal("Некорректные данные",
            QString("Проверьте файлы данных: обнаружено недопустимое значение.\n\n%1").arg(error.what()));
    }
    catch (const std::runtime_error& error) {
        qCritical() << "std::runtime_error:" << error.what();
        return report_fatal("Ошибка выполнения",
            QString("Непредвиденная ошибка при запуске.\n\n%1").arg(error.what()));
    }
    // 5. Прочие стандартные исключения (std::exception).
    catch (const std::exception& error) {
        qCritical() << "std::exception:" << error.what();
        return report_fatal("Критическая ошибка",
            QString("Симулятор не может быть запущен.\n\n%1").arg(error.what()));
    }
    // 6. Последний рубеж: неизвестные исключения (например, из Qt-плагинов).
    catch (...) {
        qCritical() << "Unknown exception during startup.";
        return report_fatal("Неизвестная ошибка",
            "Произошла неизвестная ошибка при запуске симулятора. "
            "Подробности записаны в системный журнал.");
    }
}