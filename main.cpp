#include "Class/UI/Header/MainWindow.h"
#include <QApplication>
#include <QMessageBox>
#include <QWidget>
#include <QTranslator>
#include <QHash>
#include <exception>


class RussianUiTranslator final : public QTranslator {
public:
    QString translate(const char*, const char* sourceText,
                      const char* = nullptr, int = -1) const override {
        if (!sourceText) return {};
        static const QHash<QString, QString> words = {
            {"OK", "ОК"}, {"&OK", "ОК"}, {"Cancel", "Отмена"}, {"&Cancel", "Отмена"},
            {"Yes", "Да"}, {"&Yes", "Да"}, {"No", "Нет"}, {"&No", "Нет"},
            {"Close", "Закрыть"}, {"&Close", "Закрыть"}, {"Apply", "Применить"},
            {"Save", "Сохранить"}, {"&Save", "Сохранить"}, {"Discard", "Не сохранять"},
            {"Don't Save", "Не сохранять"}, {"Retry", "Повторить"}, {"Abort", "Прервать"},
            {"Ignore", "Игнорировать"}, {"Help", "Справка"}, {"Restore Defaults", "По умолчанию"},
            {"Open", "Открыть"}, {"&Open", "Открыть"}, {"Browse...", "Обзор..."},
            {"Select All", "Выбрать всё"}, {"Clear", "Очистить"}, {"Reset", "Сбросить"},
            {"Yes to All", "Да для всех"}, {"No to All", "Нет для всех"}, {"Save All", "Сохранить всё"},
            {"New Folder", "Новая папка"}, {"Delete", "Удалить"}, {"Rename", "Переименовать"},
            {"Show Details", "Показать подробности"}, {"Hide Details", "Скрыть подробности"},
            {"Choose", "Выбрать"}, {"Select", "Выбрать"}, {"Connect", "Подключить"},
            {"Disconnect", "Отключить"}, {"Add", "Добавить"}, {"Remove", "Удалить"}
        };
        return words.value(QString::fromUtf8(sourceText));
    }
};

class SafeApplication final : public QApplication {
public:
    using QApplication::QApplication;

    bool notify(QObject* receiver, QEvent* event) override {
        try {
            return QApplication::notify(receiver, event);
        } catch (const std::runtime_error& error) {
            recover(QString::fromUtf8(error.what()));
            return false;
        } catch (...) {
            // Последняя граница защиты Qt event loop: неизвестные исключения
            // не должны покидать QApplication::notify и завершать процесс.
            recover(QStringLiteral("Неизвестная ошибка при обработке события интерфейса."));
            return false;
        }
    }

private:
    void recover(const QString& message) const {
        static bool recovery_in_progress = false;
        if (recovery_in_progress) return;
        recovery_in_progress = true;
        for (QWidget* widget : topLevelWidgets()) {
            if (auto* window = qobject_cast<MainWindow*>(widget)) {
                window->recover_after_unhandled_error(message);
                recovery_in_progress = false;
                return;
            }
        }
        QMessageBox::warning(nullptr, "Ошибка обработана",
            "Произошла ошибка до открытия главного окна. Программа не будет аварийно завершена.\n\n" + message);
        recovery_in_progress = false;
    }
};

int main(int argc, char *argv[]) {
    SafeApplication app(argc, argv);
    RussianUiTranslator russian_ui_translator;
    QCoreApplication::installTranslator(&russian_ui_translator);
    try {
        MainWindow window;
        // Рабочее окно не показывается и игровой таймер не запускается,
        // пока не загружены исходные файлы и не выбран оператор.
        if (!window.initialize_startup()) {
            return 0;
        }
        window.show();
        return QApplication::exec();
    } catch (const std::runtime_error& error) {
        QMessageBox::critical(nullptr, "Ошибка запуска",
            "Не удалось запустить программу. Ошибка обработана: " + QString::fromUtf8(error.what()));
        return 1;
    } catch (...) {
        // Граница запуска приложения: сообщаем об неизвестном исключении,
        // не позволяя ему выйти из main().
        QMessageBox::critical(nullptr, "Ошибка запуска",
            "Не удалось запустить программу из-за неизвестной ошибки.");
        return 1;
    }
}
