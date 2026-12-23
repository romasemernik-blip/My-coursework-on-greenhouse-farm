#pragma once

#include <QDialog>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QLabel>
#include <QDir>
#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/Manager/Authorization/Header/Authorization_manager.h"
#include <QString>
#include <cstddef>
#include <utility>

template <typename RefreshList>
void MainWindowCore::delete_greenhouse_from_catalog(
        const QListWidget* list, RefreshList&& refresh_list) {
    const QListWidgetItem* item = list != nullptr ? list->currentItem() : nullptr;
    if (item == nullptr) {
        QMessageBox::information(this, "Каталог теплиц", "Сначала выберите теплицу.");
        return;
    }
    const auto index = static_cast<std::size_t>(item->data(Qt::UserRole).toULongLong());
    const auto& entries = state().model.greenhouse_manager_.all();
    if (index >= entries.size()) return;
    if (index == state().model.greenhouse_manager_.active_index()) {
        QMessageBox::warning(this, "Нельзя удалить текущую теплицу", "Сначала переключитесь на другую теплицу.");
        return;
    }
    const QString name = QString::fromStdString(entries[index].name);
    const Greenhouse_entry& target_entry = entries[index];
    if (target_entry.owner_operator.empty()) {
        QMessageBox::warning(this, "Не назначен оператор теплицы",
            "Удаление запрещено: за выбранной теплицей не закреплён оператор.");
        return;
    }
    QDialog credentials_dialog(this);
    credentials_dialog.setWindowTitle("Подтверждение удаления теплицы");
    credentials_dialog.setMinimumWidth(390);
    auto* credentials_form = make_parent_owned<QFormLayout>(&credentials_dialog);
    auto* credentials_hint = make_parent_owned<QLabel>(
        QString("Введите логин и пароль оператора, закреплённого за теплицей «%1». ")
            .arg(name.toHtmlEscaped()), &credentials_dialog);
    credentials_hint->setWordWrap(true);
    auto* login_edit = make_parent_owned<QLineEdit>(&credentials_dialog);
    auto* password_edit = make_parent_owned<QLineEdit>(&credentials_dialog);
    password_edit->setEchoMode(QLineEdit::Password);
    login_edit->setPlaceholderText("Логин оператора");
    password_edit->setPlaceholderText("Пароль оператора");
    credentials_form->addRow(credentials_hint);
    credentials_form->addRow("Логин:", login_edit);
    credentials_form->addRow("Пароль:", password_edit);
    auto* credentials_buttons = make_parent_owned<QDialogButtonBox>(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &credentials_dialog);
    credentials_buttons->button(QDialogButtonBox::Ok)->setText("Удалить из каталога");
    credentials_buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    credentials_form->addRow(credentials_buttons);
    QObject::connect(credentials_buttons, &QDialogButtonBox::accepted,
        &credentials_dialog, &QDialog::accept);
    QObject::connect(credentials_buttons, &QDialogButtonBox::rejected,
        &credentials_dialog, &QDialog::reject);
    if (credentials_dialog.exec() != QDialog::Accepted) return;
    const QString credentials_path = QDir(QString::fromStdString(target_entry.data_directory))
        .filePath("auth.txt");
    const Authorization_manager authorization(credentials_path.toUtf8().toStdString());
    if (!authorization.authenticate(target_entry.owner_operator,
            login_edit->text().trimmed().toUtf8().toStdString(),
            password_edit->text().toUtf8().toStdString())) {
        QMessageBox::warning(this, "Авторизация не пройдена",
            "Логин или пароль не принадлежат оператору, закреплённому за выбранной теплицей. Удаление отменено.");
        return;
    }
    const bool removed = state().model.greenhouse_manager_.remove_greenhouse(index);
    if (const bool saved = removed && state().model.greenhouse_manager_.save_manifest(
            state().paths.greenhouse_registry_path_.toUtf8().toStdString());
        !saved) {
        QMessageBox::warning(this, "Ошибка", "Не удалось обновить каталог теплиц.");
        return;
    }
    if (state().model.sys_log_) {
        state().model.sys_log_->log("Теплица удалена из каталога: " + name.toUtf8().toStdString());
    }
    log("Теплица удалена из каталога: " + name);
    refresh_list();
}

template <typename LoadFolder, typename SelectOperator>
void MainWindowCore::select_greenhouse_from_catalog(
        const QListWidget* list, QDialog* dialog,
        LoadFolder&& load_folder, SelectOperator&& select_operator) {
    const QListWidgetItem* item = list != nullptr ? list->currentItem() : nullptr;
    if (item == nullptr) {
        QMessageBox::information(this, "Каталог теплиц", "Сначала выберите теплицу.");
        return;
    }
    const auto index = static_cast<std::size_t>(item->data(Qt::UserRole).toULongLong());
    const auto entries = state().model.greenhouse_manager_.all();
    if (index >= entries.size()) return;
    const QString directory = QString::fromStdString(entries[index].data_directory);
    if (directory == state().paths.current_save_folder_) {
        dialog->accept();
        return;
    }

    const QString previous_directory = state().paths.current_save_folder_;
    const QString previous_operator = state().model.current_operator_name_;
    const std::size_t previous_active = state().model.greenhouse_manager_.active_index();
    if (!load_folder(directory)) return;
    // Важно: проверка владельца при авторизации должна выполняться для
    // выбранной целевой теплицы, а не для ранее активной записи каталога.
    state().model.greenhouse_manager_.set_active(index);
    const bool existing_session_restored = !previous_operator.isEmpty() &&
        state().model.current_operator_name_ == previous_operator;
    if (!existing_session_restored && !select_operator(false)) {
        if (!previous_directory.isEmpty()) {
            load_folder(previous_directory);
            if (previous_active < state().model.greenhouse_manager_.all().size())
                state().model.greenhouse_manager_.set_active(previous_active);
            state().model.current_operator_name_ = previous_operator;
            state().widgets.operator_label_->setText("Текущий оператор: " + previous_operator);
        }
        QMessageBox::information(this, "Переключение отменено",
            "Возвращены предыдущая теплица и оператор.");
        return;
    }

    state().model.greenhouse_manager_.set_active(index);
    if (!state().model.greenhouse_manager_.save_manifest(
            state().paths.greenhouse_registry_path_.toUtf8().toStdString())) {
        QMessageBox::warning(this, "Ошибка сохранения каталога", "Теплица открыта, но не удалось сохранить выбор активной теплицы.");
    }
    log("Выполнено переключение на теплицу: " + QString::fromStdString(entries[index].name));
    if (state().model.sys_log_) {
        state().model.sys_log_->log("Выбрана теплица: " + directory.toUtf8().toStdString());
    }
    dialog->accept();
}
