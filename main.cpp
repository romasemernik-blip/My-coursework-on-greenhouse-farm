#include <QApplication>
#include <QMessageBox>
#include <QDir>
#include <QFileInfo>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDebug>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>
#include <QFile>
#include <QDateTime>
#include <QTextStream>
#include <QDir>

#include <exception>
#include <filesystem>
#include <stdexcept>
#include <string>

#include "Class/UI/Header/MainWindow.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Manager/Authorization/Header/Authorization_manager.h"
#include "Class/Logger/Header/System_logger.h"

#include <QEvent>
#include <QObject>

namespace {

class MessageBoxLoggingFilter final : public QObject {
private:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() != QEvent::Show) return QObject::eventFilter(watched, event);
        auto* message_box = qobject_cast<QMessageBox*>(watched);
        if (!message_box || message_box->property("systemErrorLogged").toBool()) {
            return QObject::eventFilter(watched, event);
        }

        const QMessageBox::Icon icon = message_box->icon();
        const QString title = message_box->windowTitle().trimmed();
        const QString message = (message_box->text() + " " + message_box->informativeText() + " " +
                                 message_box->detailedText()).simplified();
        const QString searchable = (title + " " + message).toLower();
        const bool warning_or_critical = icon == QMessageBox::Warning || icon == QMessageBox::Critical;
        if (const bool informational_error = icon == QMessageBox::Information &&
            (searchable.contains("ошиб") || searchable.contains("недостат") ||
             searchable.contains("не удалось") || searchable.contains("не доступ") ||
             searchable.contains("не выбран") || searchable.contains("не назнач") ||
             searchable.contains("нет ") || searchable.contains("не хватает") ||
             searchable.contains("недостат") || searchable.contains("невозможно") ||
             searchable.contains("запрещ") || searchable.contains("заблок") ||
             searchable.contains("требуется") || searchable.contains("отсутств") ||
             searchable.contains("не найден") || searchable.contains("не готов") ||
             searchable.contains("не доступ") || searchable.contains("недоступ") ||
             searchable.contains("не установлен") || searchable.contains("не исправ") ||
             searchable.contains("неисправ") || searchable.contains("не подходит") ||
             searchable.contains("не хватает") || searchable.contains("превыш") ||
             searchable.contains("некоррект") || searchable.contains("неверн") ||
             searchable.contains("ошиб") || searchable.contains("invalid") ||
             searchable.contains("error") || searchable.contains("failed") ||
             searchable.contains("unavailable") || searchable.contains("insufficient"));
            warning_or_critical || informational_error) {
            const QString level = icon == QMessageBox::Critical ? "CRITICAL" : "WARNING";
            System_logger::log_dialog_error(title.toUtf8().toStdString(),
                message.toUtf8().toStdString(), level.toStdString());
            message_box->setProperty("systemErrorLogged", true);
        }
        return QObject::eventFilter(watched, event);
    }
};

void application_message_handler(QtMsgType type, const QMessageLogContext& context,
                                 const QString& message) {
    if (type == QtDebugMsg || type == QtInfoMsg) return;
#ifdef GREENHOUSE_PROJECT_DIR
    const QString project_root = QString::fromUtf8(GREENHOUSE_PROJECT_DIR);
#else
    const QString project_root = QCoreApplication::applicationDirPath();
#endif
    const QString log_dir = QDir(project_root).filePath("logs");
    QDir().mkpath(log_dir);
    QFile file(QDir(log_dir).filePath("system_log.txt"));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;
    QTextStream stream(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    stream.setCodec("UTF-8");
#endif
    QString level;
    switch (type) {
    case QtWarningMsg: level = "WARNING"; break;
    case QtCriticalMsg: level = "CRITICAL"; break;
    case QtFatalMsg: level = "FATAL"; break;
    default: level = "ERROR"; break;
    }
    stream << "[" << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz")
           << "] [" << level << "] " << message;
    if (context.file) stream << " | " << context.file << ":" << context.line;
    stream << "\n";
    stream.flush();
}

int report_fatal(const QString& title, const QString& text) {
    QMessageBox::critical(nullptr, title, text);
    return 1;
}

} // namespace

int main(int argc, char* argv[]) {
    // Используем диалоги Qt, чтобы их подписи также переводились на русский.
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    MessageBoxLoggingFilter message_box_logging_filter;
    app.installEventFilter(&message_box_logging_filter);
    qInstallMessageHandler(application_message_handler);
    QCoreApplication::setOrganizationName("GreenhouseSimulator");
    QCoreApplication::setApplicationName("GreenhouseSimulator");
    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));

    // Переводим стандартные диалоги Qt: «Открыть», «Сохранить», «Да», «Нет»,
    // «ОК», названия месяцев и системные подсказки. Объект живёт до завершения main().
    QTranslator qt_translator;
    const QString qt_translation_path = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    bool qt_translation_loaded = qt_translator.load("qtbase_ru", qt_translation_path);
    if (!qt_translation_loaded) {
        qt_translation_loaded = qt_translator.load(
            "qtbase_ru", QDir(QCoreApplication::applicationDirPath()).filePath("translations"));
    }
    if (qt_translation_loaded) {
        QApplication::installTranslator(&qt_translator);
    } else {
        qWarning() << "Не найден файл русской локализации Qt. Проверьте наличие qtbase_ru.qm в каталоге переводов.";
    }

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