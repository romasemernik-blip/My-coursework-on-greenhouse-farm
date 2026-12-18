#include "Class/UI/Header/MainWindow.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/UI/Controller/Header/PersistenceController.h"
#include "Class/Manager/Visual_loader/Header/Visual_asset_loader.h"

#include <QCoreApplication>
#include <QDir>
#include <QPixmap>
#include <QMessageBox>

#include <string>

void MainWindowCore::refresh_weather_visual() {
    if (!state().widgets.weather_visual_label_ || !state().model.current_weather_) return;
    const QString name = QString::fromStdString(state().model.current_weather_->get_name()).toLower();
    QString key = "clear";
    if (name.contains("rain") || name.contains("дожд")) key = "rain";
    else if (name.contains("storm") || name.contains("гроз")) key = "storm";
    else if (name.contains("snow") || name.contains("снег")) key = "snow";
    QString path = Weather_visual_loader::image_path(QDir(state().paths.current_save_folder_).filePath("visuals"), key);
    if (path.isEmpty()) path = Weather_visual_loader::image_path(QCoreApplication::applicationDirPath() + "/visuals", key);
    QPixmap pixmap(path);
    if (!pixmap.isNull()) {
        state().widgets.weather_visual_label_->setPixmap(pixmap.scaled(150, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        state().widgets.weather_visual_label_->setToolTip(QString("Погода: %1").arg(QString::fromStdString(state().model.current_weather_->get_name())));
    } else {
        state().widgets.weather_visual_label_->setPixmap(QPixmap());
        state().widgets.weather_visual_label_->setText(QString("Погода: %1\n(изображение %2.jpg не найдено)")
            .arg(QString::fromStdString(state().model.current_weather_->get_name()), key));
    }
}

void MainWindowCore::handle_exception(const std::exception& e, const QString& action_name) {
    const auto* domain_error = dynamic_cast<const Greenhouse_exception*>(&e);
    const QString reason = domain_error
        ? QString::fromUtf8(domain_error->what())
        : QStringLiteral("Внутренняя ошибка при выполнении операции. Технические подробности записаны в системный журнал.");
    if (state().model.sys_log_) {
        state().model.sys_log_->log("ИСКЛЮЧЕНИЕ: " + std::string(e.what()) + " (при " + action_name.toUtf8().toStdString() + ")");
    }
    const bool restored = recovery_callback_ ? recovery_callback_() : false;
    if (state().widgets.bottom_panel_) {
        state().widgets.bottom_panel_->log_message(QString("Ошибка: %1. %2")
            .arg(action_name, restored ? "Восстановлена последняя контрольная точка." : "Программа продолжает работу."));
    }
    QMessageBox::warning(this, "Ошибка операции",
        QString("Действие: %1\nПричина: %2\n\n%3")
            .arg(action_name, reason, restored
                ? "Операция отменена. Состояние восстановлено из последней сохранённой контрольной точки."
                : "Операция не выполнена. Программа продолжит работу; сохранённая контрольная точка недоступна."));
    refresh_all_views();
}

void MainWindowCore::log(const QString& message) {
    if (state().widgets.bottom_panel_) state().widgets.bottom_panel_->log_message(message);
    // Изменения, сопровождаемые пользовательским событием, сразу фиксируются на диске.
    // Периодический таймер и closeEvent служат дополнительной страховкой.
    if (!state().paths.current_save_folder_.isEmpty()) PersistenceController::save_current_data(*this, false);
}

void MainWindowCore::log_business_action(const QString& action, const QString& role) {
    if (!state().model.act_log_) return;
    const QString actor_role = role.isEmpty() ? QStringLiteral("Оператор") : role;
    const QString actor_name = state().model.current_operator_name_.isEmpty()
        ? QStringLiteral("Не указан") : state().model.current_operator_name_;
    state().model.act_log_->log_action(actor_role.toUtf8().toStdString(),
                         actor_name.toUtf8().toStdString(),
                         action.toUtf8().toStdString());
}
