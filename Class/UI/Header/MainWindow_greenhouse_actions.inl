#pragma once

#include <QDialog>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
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
    if (const auto answer = QMessageBox::question(this, "Удалить из каталога",
            "Убрать теплицу «" + name + "» из списка переключения?\nФайлы и папка на диске останутся без изменений.",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        answer != QMessageBox::Yes) {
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
    if (!select_operator(false)) {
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
