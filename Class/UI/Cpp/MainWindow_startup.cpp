#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/MainWindow.h"
#include "Class/Manager/File_manager/Header/Storage_loader.h"
#include "Class/Manager/File_manager/Header/Human_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Weather/Header/Clear.h"
#include "Class/Inheritor/Weather/Header/Rain.h"
#include "Class/Inheritor/Weather/Header/Storm.h"
#include "Class/Inheritor/Weather/Header/Snow.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Ventilation_Equipment.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Light_sensor.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_sensor.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Watering_Equipment.h"
#include "Class/Inheritor/Inheritor2/Single_use_Equipment/Header/Fertilizer_Equipment.h"
#include "Class/Inheritor/Operation/Header/Auto_Operation.h"
#include "Class/Inheritor/Human/Header/Agronomist.h"
#include "Class/Inheritor/Human/Header/Operator.h"
#include "Class/Manager/Authorization/Header/Authorization_manager.h"
#include "Class/Manager/Visual_loader/Header/Visual_asset_loader.h"
#include "Class/Manager/Planting/Header/Planting_service.h"
#include "Class/Manager/Equipment_service/Header/Equipment_repair_service.h"
#include "Class/Manager/Bed_care/Header/Bed_care_service.h"
#include "Class/Manager/Bed_management/Header/Bed_management_service.h"
#include "Class/Manager/Simulation/Header/Simulation_service.h"
#include "Class/Manager/Factory/Header/Equipment_factory.h"
#include "Class/Manager/Factory/Header/Human_factory.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QComboBox>
#include <QMap>
#include <QFileDialog>
#include <QMessageBox>
#include <QSplitter>
#include <QInputDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QDate>
#include <QFileInfo>
#include <QFile>
#include <QLabel>
#include <QPixmap>
#include <QMenu>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QTimer>
#include <QCloseEvent>
#include <cmath>
#include <QDateTime>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDir>
#include <QDebug>
#include <QColor>
#include <QFont>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <random>
#include <stdexcept>
#include <QStringList>
#include <QTextStream>

MainWindowCore::MainWindowCore(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("Симулятор управления теплицей");
    resize(1440, 920);
    setMinimumSize(1120, 720);
    setStyleSheet(R"(
        QMainWindow, QWidget { background: #f4f7fb; color: #243247; font-family: "Segoe UI"; font-size: 10pt; }
        QTabWidget::pane { border: 1px solid #d7e0ea; border-radius: 10px; background: #ffffff; top: -1px; }
        QTabBar::tab { background: #e8eef5; color: #40536b; padding: 10px 16px; margin-right: 3px; border-top-left-radius: 8px; border-top-right-radius: 8px; }
        QTabBar::tab:selected { background: #ffffff; color: #166534; font-weight: 700; border-bottom: 3px solid #16a34a; }
        QPushButton { background: #e7f3eb; color: #14532d; border: 1px solid #b7d9c0; border-radius: 8px; padding: 8px 12px; font-weight: 600; }
        QPushButton:hover { background: #d3ead9; border-color: #65a30d; }
        QPushButton:pressed { background: #b8ddc2; }
        QPushButton:disabled { background: #edf0f3; color: #9aa4b2; border-color: #d9dfe6; }
        QListWidget, QTreeWidget, QTableWidget, QTextEdit { background: #ffffff; border: 1px solid #d7e0ea; border-radius: 8px; padding: 5px; selection-background-color: #d9f3df; selection-color: #14532d; }
        QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox { background: #ffffff; border: 1px solid #cbd5e1; border-radius: 7px; padding: 6px; }
        QHeaderView::section { background: #edf3f8; color: #40536b; border: none; padding: 7px; font-weight: 700; }
        QScrollArea { border: none; background: transparent; }
    )");

    // Журналы всегда сохраняются в папку logs рядом с исполняемым файлом.
    // Раньше использовались относительные пути, поэтому Qt Creator записывал
    // файлы в текущую рабочую папку сборки, а пользователь искал их в корне проекта.
    const QString log_dir = QCoreApplication::applicationDirPath() + "/logs";
    if (!QDir().mkpath(log_dir)) {
        qWarning() << "Не удалось создать каталог журналов:" << log_dir;
    }
    const QString system_log_path = log_dir + "/system_log.txt";
    const QString actions_log_path = log_dir + "/actions_log.txt";
    state_.model.sys_log_ = std::make_unique<System_logger>(system_log_path.toUtf8().toStdString());
    state_.model.act_log_ = std::make_unique<Action_logger>(actions_log_path.toUtf8().toStdString());
    state_.model.sys_log_->log("=== ЗАПУСК ПРОГРАММЫ ===");
    const QString app_data_dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(app_data_dir);
    state_.paths.greenhouse_registry_path_ = QDir(app_data_dir).filePath("greenhouses_registry.txt");
    state_.paths.farm_data_directory_ = QDir(app_data_dir).filePath("farm_data");
    QDir().mkpath(state_.paths.farm_data_directory_);
    state_.paths.farm_humans_path_ = QDir(state_.paths.farm_data_directory_).filePath("employees/humans.txt");
    QDir().mkpath(QFileInfo(state_.paths.farm_humans_path_).absolutePath());
    state_.paths.farm_state_path_ = QDir(state_.paths.farm_data_directory_).filePath("farm_state.txt");
    state_.model.greenhouse_manager_.load_manifest(state_.paths.greenhouse_registry_path_.toUtf8().toStdString());

    state_.model.current_weather_ = std::make_unique<Clear>();

    setup_ui();
    // Загрузка исходных файлов и выбор оператора выполняются из main.cpp
    // до показа рабочего окна. До этого игровой таймер не запущен.
}

MainWindow::MainWindow(QWidget* parent) : MainWindowCore(parent) {
    // Connect derived-window slots only after MainWindowCore has built the widgets.
    connect_ui_signals();
}

bool MainWindow::initialize_startup() {
    QMessageBox choice(this);
    choice.setWindowTitle("Запуск тепличного хозяйства");
    choice.setText("Как вы хотите начать работу?");
    choice.setInformativeText(
        "С начала без загрузки — создать новое хозяйство и настроить администратора.\n"
        "С загрузкой — импортировать исходные файлы из выбранной папки.\n"
        "Продолжить работу — восстановить ранее сохранённое хозяйство и теплицу.");
    const QPushButton* fresh_button = choice.addButton("С начала без загрузки", QMessageBox::AcceptRole);
    const QPushButton* import_button = choice.addButton("С загрузкой", QMessageBox::ActionRole);
    const QPushButton* continue_button = choice.addButton("Продолжить работу", QMessageBox::YesRole);
    choice.addButton("Выход", QMessageBox::RejectRole);
    choice.exec();
    const QAbstractButton* selected = choice.clickedButton();

    if (selected == fresh_button) {
        if (!create_initial_farm_without_files()) return false;
        start_simulation_timer();
        state_.runtime.auto_save_manager_.start(5000, [this]() { save_current_data(false); });
        log("Новое тепличное хозяйство создано без импорта исходных файлов.");
        if (state_.model.sys_log_) state_.model.sys_log_->log("Первичная настройка завершена: хозяйство создано с нуля.");
        return true;
    }

    if (selected == continue_button) {
        state_.model.greenhouse_manager_.load_manifest(state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
        const auto entries = state_.model.greenhouse_manager_.all();
        if (entries.empty()) {
            QMessageBox::information(this, "Нет сохранённых теплиц",
                "В реестре пока нет теплиц. Выберите «С загрузкой» или создайте хозяйство с начала.");
            return false;
        }
        QStringList labels;
        for (const auto& entry : entries)
            labels << QString::fromUtf8(entry.name.c_str()) + " — " + QString::fromUtf8(entry.data_directory.c_str());
        bool ok = false;
        const QString selected_entry = QInputDialog::getItem(this, "Продолжить работу",
            "Выберите теплицу для восстановления:", labels, 0, false, &ok);
        if (!ok) return false;
        if (const int index = labels.indexOf(selected_entry);
            index < 0 || !load_source_folder(QString::fromUtf8(entries[static_cast<std::size_t>(index)].data_directory.c_str()))) {
            QMessageBox::warning(this, "Не удалось продолжить работу",
                "Не удалось восстановить выбранную теплицу. Проверьте доступность папки и файлов, затем повторите запуск.");
            return false;
        }
        if (!select_operator_dialog(true)) return false;
        start_simulation_timer();
        state_.runtime.auto_save_manager_.start(5000, [this]() { save_current_data(false); });
        log("Работа продолжена из сохранённых данных.");
        if (state_.model.sys_log_) state_.model.sys_log_->log("Продолжена работа с ранее сохранённой теплицей.");
        return true;
    }

    if (selected != import_button) return false;
    while (true) {
        const QString dir = QFileDialog::getExistingDirectory(
            this, "Шаг 1 из 2 — выберите папку исходных данных", QString(),
            QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
        if (dir.isEmpty()) {
            if (state_.model.sys_log_) state_.model.sys_log_->log("Запуск отменён: папка исходных данных не выбрана.");
            return false;
        }
        if (!load_source_folder(dir)) {
            if (const auto retry = QMessageBox::question(this, "Не удалось загрузить исходные данные",
                    "Проверьте папку и обязательные файлы. Повторить выбор папки?",
                    QMessageBox::Retry | QMessageBox::Cancel, QMessageBox::Retry);
                retry != QMessageBox::Retry) {
                return false;
            }
            continue;
        }
        if (!select_operator_dialog(true)) {
            if (state_.model.sys_log_) state_.model.sys_log_->log("Запуск отменён: оператор не выбран.");
            return false;
        }
        start_simulation_timer();
        state_.runtime.auto_save_manager_.start(5000, [this]() { save_current_data(false); });
        log("Исходные данные загружены. Рабочая смена началась.");
        if (state_.model.sys_log_) state_.model.sys_log_->log("Запуск завершён успешно. Текущий оператор: " + state_.model.current_operator_name_.toUtf8().toStdString());
        return true;
    }
}

bool MainWindow::create_initial_farm_without_files() {
    QDialog dialog(this);
    dialog.setWindowTitle("Первичная настройка тепличного хозяйства");
    QFormLayout form(&dialog);
    QLineEdit first, last, middle, login, password, greenhouse_name;
    QLineEdit password_confirm;
    QDoubleSpinBox greenhouse_length, greenhouse_width;
    greenhouse_length.setRange(1.0, 10000.0); greenhouse_length.setDecimals(1); greenhouse_length.setValue(30.0); greenhouse_length.setSuffix(" м");
    greenhouse_width.setRange(1.0, 10000.0); greenhouse_width.setDecimals(1); greenhouse_width.setValue(12.0); greenhouse_width.setSuffix(" м");
    const QRegularExpressionValidator cyrillic_validator(QRegularExpression("^[А-Яа-яЁё\\s-]+$"), &dialog);
    first.setValidator(&cyrillic_validator); last.setValidator(&cyrillic_validator); middle.setValidator(&cyrillic_validator); greenhouse_name.setValidator(&cyrillic_validator);
    login.setValidator(make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[A-Za-z0-9_.-]{0,32}$"), &login));
    password.setEchoMode(QLineEdit::Password);
    password_confirm.setEchoMode(QLineEdit::Password);
    QSpinBox birth;
    birth.setRange(1900, QDate::currentDate().year());
    birth.setValue(1985);
    QDoubleSpinBox capacity;
    capacity.setRange(1.0, 100000000.0); capacity.setDecimals(1); capacity.setValue(1000.0); capacity.setSuffix(" кг");
    greenhouse_name.setText("Теплица 1");
    form.addRow("Имя администратора:", &first);
    form.addRow("Фамилия:", &last);
    form.addRow("Отчество:", &middle);
    form.addRow("Год рождения:", &birth);
    form.addRow("Логин:", &login);
    form.addRow("Пароль (минимум 8 символов):", &password);
    form.addRow("Повтор пароля:", &password_confirm);
    form.addRow("Название первой теплицы:", &greenhouse_name);
    form.addRow("Длина первой теплицы:", &greenhouse_length);
    form.addRow("Ширина первой теплицы:", &greenhouse_width);
    form.addRow("Начальная вместимость склада:", &capacity);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form.addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    while (dialog.exec() == QDialog::Accepted) {
    if (first.text().trimmed().isEmpty() || last.text().trimmed().isEmpty() || login.text().trimmed().isEmpty() ||
        password.text().size() < 8 || password.text() != password_confirm.text() || greenhouse_name.text().trimmed().isEmpty()) {
        QMessageBox::warning(this, "Недопустимый тип аргумента", "Проверьте русские поля, английский логин, название теплицы и пароль. Исправьте данные в этой же форме.");
        continue;
    }

    const QString farm_root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/greenhouses";
    const QString dir = QDir(farm_root).filePath("greenhouse_1");
    if (!QDir().mkpath(dir)) { QMessageBox::critical(this, "Ошибка", "Не удалось создать каталог теплицы."); return false; }
    const QStringList files = {"beds.txt", "equipment.txt", "progress.txt", "schedule.txt"};
    for (const QString& name : files) {
        QFile target(QDir(dir).filePath(name));
        if (!target.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
            QMessageBox::critical(this, "Ошибка", "Не удалось подготовить пустой файл: " + name); return false;
        }
        target.close();
    }

    Human_factory factory;
    std::vector<std::unique_ptr<Human>> initial_people;
    initial_people.push_back(factory.create_operator(first.text().trimmed().toUtf8().toStdString(),
        last.text().trimmed().toUtf8().toStdString(), middle.text().trimmed().toUtf8().toStdString(),
        static_cast<std::size_t>(birth.value()), "M", "Day", 5));
    try {
        Human_loader::save(state_.paths.farm_humans_path_.toUtf8().toStdString(), initial_people);
        QDir().mkpath(state_.paths.farm_data_directory_);
        Authorization_manager auth(QDir(state_.paths.farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
        const std::string full_name = initial_people.front()->get_full_name();
        if (std::string auth_error; !auth.create_account(
                full_name, login.text().trimmed().toUtf8().toStdString(),
                password.text().toUtf8().toStdString(), &auth_error)) {
            throw Invalid_argument_exception("account", auth_error);
        }
        if (!load_source_folder(dir)) { QMessageBox::warning(this, "Ошибка загрузки", "Проверьте файлы и повторите настройку."); continue; }
        state_.model.greenhouse_->set_name(greenhouse_name.text().trimmed().toUtf8().toStdString());
        state_.model.greenhouse_->set_length(greenhouse_length.value());
        state_.model.greenhouse_->set_width(greenhouse_width.value());
        state_.model.storage_.set_capacity(capacity.value());
        save_current_data(false);
        save_farm_shared_state();
        state_.model.greenhouse_manager_.save_manifest(state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
        if (!select_operator_dialog(true)) { QMessageBox::warning(this, "Вход не выполнен", "Вернитесь к входу и повторите попытку."); continue; }
        QMessageBox::information(this, "Хозяйство создано", "Создана первая теплица и учётная запись администратора. Вместимость общего склада сохранена.");
        return true;
    } catch (const Greenhouse_exception& error) {
        QMessageBox::warning(this, "Ошибка исходных данных",
            QString("Не удалось завершить действие: %1\nИсправьте данные и повторите.").arg(QString::fromUtf8(error.what())));
        continue;
    } catch (const std::filesystem::filesystem_error& error) {
        QMessageBox::warning(this, "Ошибка файловой системы",
            QString("Не удалось выполнить файловую операцию: %1\nИсправьте путь и повторите.").arg(QString::fromUtf8(error.what())));
        continue;
    }
    }
    return false;
}

bool MainWindow::load_source_folder(const QString& dir) {
    const QStringList required_files = {
        "beds.txt", "equipment.txt", "progress.txt"
    };
    QStringList missing;
    for (const QString& name : required_files) {
        const QFileInfo info(QDir(dir).filePath(name));
        if (!info.exists() || !info.isFile() || !info.isReadable()) missing << name;
    }
    if (!missing.isEmpty()) {
        QMessageBox::warning(this, "Неполный набор исходных данных",
            "В выбранной папке отсутствуют или недоступны файлы:\n- " + missing.join("\n- ") +
            "\n\nНужны beds.txt, equipment.txt и progress.txt. Файл humans.txt нужен только при первом запуске хозяйства.");
        return false;
    }
    // Кадровый состав принадлежит всему хозяйству. При первом запуске переносим
    // исходный humans.txt из первой выбранной теплицы в общий каталог хозяйства.
    if (!QFileInfo::exists(state_.paths.farm_humans_path_)) {
        const QString employees_file = QFileDialog::getOpenFileName(this, "Выберите файл общего персонала", QDir(dir).absolutePath(), "Файлы сотрудников (*.txt)");
        if (employees_file.isEmpty() || !QFile::copy(employees_file, state_.paths.farm_humans_path_)) {
            QMessageBox::warning(this, "Нет общего файла персонала",
                "Для первого запуска нужен humans.txt в папке первой теплицы. После переноса персонал будет общим для хозяйства.");
            return false;
        }
    }

    try {
        // Перед переключением сохраняем предыдущую теплицу.
        if (!state_.paths.current_save_folder_.isEmpty() && state_.paths.current_save_folder_ != dir) save_current_data(false);
        if (!state_.model.greenhouse_manager_.contains_directory(dir.toUtf8().toStdString())) {
            const QString default_name = QFileInfo(dir).fileName().isEmpty() ? "Теплица" : QFileInfo(dir).fileName();
            state_.model.greenhouse_manager_.add_greenhouse(default_name.toUtf8().toStdString(), dir.toUtf8().toStdString());
        }
        for (std::size_t index = 0; index < state_.model.greenhouse_manager_.all().size(); ++index) {
            if (state_.model.greenhouse_manager_.all()[index].data_directory == dir.toUtf8().toStdString()) {
                state_.model.greenhouse_manager_.set_active(index);
                break;
            }
        }
        state_.model.greenhouse_ = &state_.model.greenhouse_manager_.active_model();
        // Сначала удаляем автооперации: их callbacks могут ссылаться на старое оборудование/грядки.
        state_.model.schedule_.clear_operations();
        // Сброс модели перед повторной загрузкой, чтобы данные не дублировались.
        state_.model.greenhouse_->clear_beds();
        state_.model.greenhouse_->clear_equipment();
        state_.model.storage_.clear();
        state_.model.humans_.clear();
        state_.model.current_selected_bed_ = nullptr;
        state_.model.current_operator_name_.clear();

        const QString project_data_root = QCoreApplication::applicationDirPath() + "/project_data";
        const QString shared_plant_catalogue = QDir(project_data_root).filePath("cultures/plant_types.txt");
        if (!QFileInfo::exists(shared_plant_catalogue)) {
            throw File_open_exception(shared_plant_catalogue.toUtf8().toStdString(), "reading");
        }
        state_.model.file_manager_.load_plant_types(shared_plant_catalogue.toUtf8().toStdString());
        // Размеры и энергетический лимит, введённые в едином диалоге создания,
        // применяются до загрузки грядок, чтобы геометрия проверялась по реальным размерам.
        state_.model.greenhouse_->set_name(QFileInfo(dir).fileName().toUtf8().toStdString());
        state_.model.greenhouse_->set_length(20.0);
        state_.model.greenhouse_->set_width(10.0);
        state_.model.greenhouse_->set_height(4.0);
        state_.model.greenhouse_->set_max_energy(10000.0);
        state_.model.greenhouse_->set_current_energy(10000.0);
        QFile greenhouse_config(QDir(dir).filePath("greenhouse.txt"));
        if (greenhouse_config.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream config_in(&greenhouse_config);
            while (!config_in.atEnd()) {
                const QString line = config_in.readLine().trimmed();
                const int separator = line.indexOf('=');
                if (separator <= 0) continue;
                const QString key = line.left(separator).trimmed();
                bool ok = false;
                const double value = line.mid(separator + 1).trimmed().toDouble(&ok);
                if (!ok) continue;
                if (key == "length" && value > 0.0) state_.model.greenhouse_->set_length(value);
                else if (key == "width" && value > 0.0) state_.model.greenhouse_->set_width(value);
                else if (key == "height" && value > 0.0) state_.model.greenhouse_->set_height(value);
                else if (key == "max_energy" && value > 0.0) {
                    state_.model.greenhouse_->set_max_energy(value);
                    state_.model.greenhouse_->set_current_energy(value);
                }
            }
        }
        state_.model.file_manager_.load_all(dir.toUtf8().toStdString(), *state_.model.greenhouse_, state_.model.storage_, state_.model.time_manager_);
        load_farm_shared_state();
        state_.paths.current_save_folder_ = dir;
        // Восстанавливаем visual_id и световые параметры растений из справочника,
        // если открыта старая версия beds.txt без этих полей.
        for (std::size_t bi = 0; bi < state_.model.greenhouse_->get_bed_count(); ++bi) {
            Bed* bed = state_.model.greenhouse_->get_bed(bi);
            for (std::size_t pi = 0; pi < bed->get_plant_count(); ++pi) {
                Plant* plant = bed->get_plant(pi);
                if (!plant || !plant->get_visual_id().empty()) continue;
                for (const auto& type_data : state_.model.file_manager_.get_plant_types()) {
                    const QString stored_type = QString::fromStdString(plant->get_type());
                    const QString stored_visual_id = QString::fromStdString(type_data.get_visual_id());
                    if (type_data.get_type_name() == plant->get_type() || stored_visual_id.compare(stored_type, Qt::CaseInsensitive) == 0) {
                        plant->set_visual_id(type_data.get_visual_id());
                        plant->set_optimal_light_intensity(type_data.get_optimal_light_intensity());
                        break;
                    }
                }
            }
        }
        load_schedule_data();
        if (state_.widgets.bottom_panel_) state_.widgets.bottom_panel_->set_speed_multiplier(state_.model.time_manager_.get_speed_multiplier());
        if (state_.widgets.beds_widget_) {
            state_.widgets.beds_widget_->set_visual_root(QCoreApplication::applicationDirPath() + "/visuals");
            QStringList visual_ids;
            for (const auto& type_data : state_.model.file_manager_.get_plant_types())
                visual_ids << QString::fromStdString(type_data.get_visual_id());
            state_.widgets.beds_widget_->preload_plant_visuals(visual_ids);
            state_.widgets.beds_widget_->set_greenhouse_available(true);
        }
        auto loaded_humans = Human_loader::load(state_.paths.farm_humans_path_.toUtf8().toStdString());
        for (auto& human : loaded_humans) {
            if (human) state_.model.humans_.push_back(std::move(human));
        }

        const auto operator_count = std::count_if(state_.model.humans_.begin(), state_.model.humans_.end(), [](const auto& person) {
            return person && person->get_role() == "Operator";
        });
        const auto agronomist_count = std::count_if(state_.model.humans_.begin(), state_.model.humans_.end(), [](const auto& person) {
            return person && person->get_role() == "Agronomist";
        });
        if (operator_count == 0) {
            QMessageBox::warning(this, "Нет операторов", "В humans.txt не найден ни один сотрудник с role=Operator.");
            return false;
        }

        state_.paths.current_save_folder_ = dir;
        state_.model.greenhouse_manager_.save_manifest(state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
        state_.widgets.operator_label_->setText("Текущий оператор: Не выбран");
        refresh_all_views();
        if (state_.model.sys_log_) {
            state_.model.sys_log_->log("Загружена папка исходных данных: " + dir.toUtf8().toStdString());
            state_.model.sys_log_->log("Загружено сотрудников: " + std::to_string(state_.model.humans_.size()) +
                          ", операторов: " + std::to_string(operator_count) +
                          ", агрономов: " + std::to_string(agronomist_count));
        }
        log(QString("Исходные данные загружены. Персонал: %1, операторы: %2, агрономы: %3.")
            .arg(state_.model.humans_.size()).arg(operator_count).arg(agronomist_count));
        return true;
    } catch (const Greenhouse_exception& error) {
        handle_exception(error, "Загрузка исходных данных из " + dir);
        return false;
    } catch (const std::filesystem::filesystem_error& error) {
        handle_exception(error, "Загрузка исходных данных из " + dir);
        return false;
    }
}

void MainWindow::start_simulation_timer() {
    if (state_.runtime.game_timer_) return;
    state_.runtime.game_timer_ = make_parent_owned<QTimer>(this);
    connect(state_.runtime.game_timer_, &QTimer::timeout, this, &MainWindow::on_game_tick);
    state_.runtime.game_timer_->start(1000);
}

MainWindowCore::~MainWindowCore() {
    if (state_.model.sys_log_) state_.model.sys_log_->log("=== ЗАВЕРШЕНИЕ ПРОГРАММЫ ===");
}

void MainWindow::closeEvent(QCloseEvent *event) {
    state_.runtime.auto_save_manager_.stop();
    save_current_data(false);
    state_.model.greenhouse_manager_.save_manifest(state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
    if (state_.model.sys_log_) state_.model.sys_log_->log("Пользователь закрыл окно программы.");
    event->accept();
}

void MainWindow::connect_ui_signals() {
    // Derived-class handlers are connected from MainWindow itself, where private slots are accessible.
    auto connect_button = [this](const char* name, auto slot) {
        if (auto* button = findChild<QPushButton*>(QString::fromLatin1(name))) {
            connect(button, &QPushButton::clicked, this, slot);
        } else {
            qWarning() << "Не найдена кнопка UI:" << name;
        }
    };
    connect_button("btn_load_all", &MainWindow::on_load_all_clicked);
    connect_button("btn_create_greenhouse", &MainWindow::on_create_greenhouse_clicked);
    connect_button("btn_switch_greenhouse", &MainWindow::on_switch_greenhouse_clicked);
    connect_button("btn_switch_operator", &MainWindow::on_switch_operator_clicked);
    connect_button("btn_export_storage", &MainWindow::on_export_storage_clicked);
    connect_button("btn_add_equipment", &MainWindow::on_add_equipment_clicked);
    connect_button("btn_repair_equipment", &MainWindow::on_repair_equipment_clicked);
    connect_button("btn_add_human", &MainWindow::on_add_human_clicked);
    connect_button("btn_add_schedule_operation", &MainWindow::on_add_schedule_operation_clicked);

    if (state_.widgets.tree_widget_) connect(state_.widgets.tree_widget_, &QTreeWidget::itemClicked, this, &MainWindow::on_tree_item_clicked);
    if (state_.widgets.beds_widget_) {
        connect(state_.widgets.beds_widget_, &BedsWidget::add_bed_clicked, this, &MainWindow::on_add_bed_clicked);
        connect(state_.widgets.beds_widget_, &BedsWidget::remove_bed_clicked, this, &MainWindow::on_remove_bed_clicked);
        connect(state_.widgets.beds_widget_, &BedsWidget::plant_clicked, this, &MainWindow::on_plant_clicked);
        connect(state_.widgets.beds_widget_, &BedsWidget::collect_clicked, this, &MainWindow::on_collect_to_storage_clicked);
        connect(state_.widgets.beds_widget_, &BedsWidget::water_clicked, this, &MainWindow::on_water_clicked);
        connect(state_.widgets.beds_widget_, &BedsWidget::fertilize_clicked, this, &MainWindow::on_fertilize_clicked);
        connect(state_.widgets.beds_widget_, &BedsWidget::toggle_light_clicked, this, &MainWindow::on_toggle_bed_light_clicked);
        connect(state_.widgets.beds_widget_, &BedsWidget::remove_dead_clicked, this, &MainWindow::on_remove_dead_clicked);
        connect(state_.widgets.beds_widget_, &BedsWidget::change_agronomist_clicked, this, &MainWindow::on_change_bed_agronomist_clicked);
        connect(state_.widgets.beds_widget_, &BedsWidget::plant_context_action, this, &MainWindow::on_plant_context_action);
    }
    if (state_.widgets.bottom_panel_) connect(state_.widgets.bottom_panel_, &BottomPanelWidget::speed_changed, this, &MainWindow::on_speed_changed);
}

