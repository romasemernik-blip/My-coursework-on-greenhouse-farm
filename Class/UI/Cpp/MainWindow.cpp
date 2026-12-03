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
    resize(1300, 850);

    // Журналы всегда сохраняются в папку logs рядом с исполняемым файлом.
    // Раньше использовались относительные пути, поэтому Qt Creator записывал
    // файлы в текущую рабочую папку сборки, а пользователь искал их в корне проекта.
    const QString log_dir = QCoreApplication::applicationDirPath() + "/logs";
    if (!QDir().mkpath(log_dir)) {
        qWarning() << "Не удалось создать каталог журналов:" << log_dir;
    }
    const QString system_log_path = log_dir + "/system_log.txt";
    const QString actions_log_path = log_dir + "/actions_log.txt";
    sys_log_ = std::make_unique<System_logger>(system_log_path.toUtf8().toStdString());
    act_log_ = std::make_unique<Action_logger>(actions_log_path.toUtf8().toStdString());
    sys_log_->log("=== ЗАПУСК ПРОГРАММЫ ===");
    const QString app_data_dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(app_data_dir);
    greenhouse_registry_path_ = QDir(app_data_dir).filePath("greenhouses_registry.txt");
    farm_data_directory_ = QDir(app_data_dir).filePath("farm_data");
    QDir().mkpath(farm_data_directory_);
    farm_humans_path_ = QDir(farm_data_directory_).filePath("employees/humans.txt");
    QDir().mkpath(QFileInfo(farm_humans_path_).absolutePath());
    farm_state_path_ = QDir(farm_data_directory_).filePath("farm_state.txt");
    greenhouse_manager_.load_manifest(greenhouse_registry_path_.toUtf8().toStdString());

    current_weather_ = std::make_unique<Clear>();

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
        auto_save_manager_.start(5000, [this]() { save_current_data(false); });
        log("Новое тепличное хозяйство создано без импорта исходных файлов.");
        if (sys_log_) sys_log_->log("Первичная настройка завершена: хозяйство создано с нуля.");
        return true;
    }

    if (selected == continue_button) {
        greenhouse_manager_.load_manifest(greenhouse_registry_path_.toUtf8().toStdString());
        const auto entries = greenhouse_manager_.all();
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
        auto_save_manager_.start(5000, [this]() { save_current_data(false); });
        log("Работа продолжена из сохранённых данных.");
        if (sys_log_) sys_log_->log("Продолжена работа с ранее сохранённой теплицей.");
        return true;
    }

    if (selected != import_button) return false;
    while (true) {
        const QString dir = QFileDialog::getExistingDirectory(
            this, "Шаг 1 из 2 — выберите папку исходных данных", QString(),
            QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
        if (dir.isEmpty()) {
            if (sys_log_) sys_log_->log("Запуск отменён: папка исходных данных не выбрана.");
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
            if (sys_log_) sys_log_->log("Запуск отменён: оператор не выбран.");
            return false;
        }
        start_simulation_timer();
        auto_save_manager_.start(5000, [this]() { save_current_data(false); });
        log("Исходные данные загружены. Рабочая смена началась.");
        if (sys_log_) sys_log_->log("Запуск завершён успешно. Текущий оператор: " + current_operator_name_.toUtf8().toStdString());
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
    login.setValidator(new QRegularExpressionValidator(QRegularExpression("^[A-Za-z0-9_.-]{0,32}$"), &login));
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
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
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
        Human_loader::save(farm_humans_path_.toUtf8().toStdString(), initial_people);
        QDir().mkpath(farm_data_directory_);
        Authorization_manager auth(QDir(farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
        std::string auth_error;
        const std::string full_name = initial_people.front()->get_full_name();
        if (!auth.create_account(full_name, login.text().trimmed().toUtf8().toStdString(), password.text().toUtf8().toStdString(), &auth_error))
            throw std::runtime_error(auth_error);
        if (!load_source_folder(dir)) { QMessageBox::warning(this, "Ошибка загрузки", "Проверьте файлы и повторите настройку."); continue; }
        greenhouse_->set_name(greenhouse_name.text().trimmed().toUtf8().toStdString());
        greenhouse_->set_length(greenhouse_length.value());
        greenhouse_->set_width(greenhouse_width.value());
        storage_.set_capacity(capacity.value());
        save_current_data(false);
        save_farm_shared_state();
        greenhouse_manager_.save_manifest(greenhouse_registry_path_.toUtf8().toStdString());
        if (!select_operator_dialog(true)) { QMessageBox::warning(this, "Вход не выполнен", "Вернитесь к входу и повторите попытку."); continue; }
        QMessageBox::information(this, "Хозяйство создано", "Создана первая теплица и учётная запись администратора. Вместимость общего склада сохранена.");
        return true;
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Недопустимый тип аргумента", QString("Не удалось завершить действие: %1\nИсправьте данные и повторите.").arg(QString::fromUtf8(e.what())));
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
    if (!QFileInfo::exists(farm_humans_path_)) {
        const QString employees_file = QFileDialog::getOpenFileName(this, "Выберите файл общего персонала", QDir(dir).absolutePath(), "Файлы сотрудников (*.txt)");
        if (employees_file.isEmpty() || !QFile::copy(employees_file, farm_humans_path_)) {
            QMessageBox::warning(this, "Нет общего файла персонала",
                "Для первого запуска нужен humans.txt в папке первой теплицы. После переноса персонал будет общим для хозяйства.");
            return false;
        }
    }

    try {
        // Перед переключением сохраняем предыдущую теплицу.
        if (!current_save_folder_.isEmpty() && current_save_folder_ != dir) save_current_data(false);
        if (!greenhouse_manager_.contains_directory(dir.toUtf8().toStdString())) {
            const QString default_name = QFileInfo(dir).fileName().isEmpty() ? "Теплица" : QFileInfo(dir).fileName();
            greenhouse_manager_.add_greenhouse(default_name.toUtf8().toStdString(), dir.toUtf8().toStdString());
        }
        for (std::size_t index = 0; index < greenhouse_manager_.all().size(); ++index) {
            if (greenhouse_manager_.all()[index].data_directory == dir.toUtf8().toStdString()) {
                greenhouse_manager_.set_active(index);
                break;
            }
        }
        greenhouse_ = &greenhouse_manager_.active_model();
        // Сначала удаляем автооперации: их callbacks могут ссылаться на старое оборудование/грядки.
        schedule_.clear_operations();
        // Сброс модели перед повторной загрузкой, чтобы данные не дублировались.
        greenhouse_->clear_beds();
        greenhouse_->clear_equipment();
        storage_.clear();
        humans_.clear();
        current_selected_bed_ = nullptr;
        current_operator_name_.clear();

        const QString project_data_root = QCoreApplication::applicationDirPath() + "/project_data";
        const QString shared_plant_catalogue = QDir(project_data_root).filePath("cultures/plant_types.txt");
        if (!QFileInfo::exists(shared_plant_catalogue)) {
            throw std::runtime_error("Не найден общий каталог культур: " + shared_plant_catalogue.toUtf8().toStdString());
        }
        file_manager_.load_plant_types(shared_plant_catalogue.toUtf8().toStdString());
        // Размеры и энергетический лимит, введённые в едином диалоге создания,
        // применяются до загрузки грядок, чтобы геометрия проверялась по реальным размерам.
        greenhouse_->set_name(QFileInfo(dir).fileName().toUtf8().toStdString());
        greenhouse_->set_length(20.0);
        greenhouse_->set_width(10.0);
        greenhouse_->set_height(4.0);
        greenhouse_->set_max_energy(10000.0);
        greenhouse_->set_current_energy(10000.0);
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
                if (key == "length" && value > 0.0) greenhouse_->set_length(value);
                else if (key == "width" && value > 0.0) greenhouse_->set_width(value);
                else if (key == "height" && value > 0.0) greenhouse_->set_height(value);
                else if (key == "max_energy" && value > 0.0) {
                    greenhouse_->set_max_energy(value);
                    greenhouse_->set_current_energy(value);
                }
            }
        }
        file_manager_.load_all(dir.toUtf8().toStdString(), *greenhouse_, storage_, time_manager_);
        load_farm_shared_state();
        current_save_folder_ = dir;
        // Восстанавливаем visual_id и световые параметры растений из справочника,
        // если открыта старая версия beds.txt без этих полей.
        for (std::size_t bi = 0; bi < greenhouse_->get_bed_count(); ++bi) {
            Bed* bed = greenhouse_->get_bed(bi);
            for (std::size_t pi = 0; pi < bed->get_plant_count(); ++pi) {
                Plant* plant = bed->get_plant(pi);
                if (!plant || !plant->get_visual_id().empty()) continue;
                for (const auto& type_data : file_manager_.get_plant_types()) {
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
        if (bottom_panel_) bottom_panel_->set_speed_multiplier(time_manager_.get_speed_multiplier());
        if (beds_widget_) {
            beds_widget_->set_visual_root(QCoreApplication::applicationDirPath() + "/visuals");
            QStringList visual_ids;
            for (const auto& type_data : file_manager_.get_plant_types())
                visual_ids << QString::fromStdString(type_data.get_visual_id());
            beds_widget_->preload_plant_visuals(visual_ids);
            beds_widget_->set_greenhouse_available(true);
        }
        auto loaded_humans = Human_loader::load(farm_humans_path_.toUtf8().toStdString());
        for (auto& human : loaded_humans) {
            if (human) humans_.push_back(std::move(human));
        }

        const auto operator_count = std::count_if(humans_.begin(), humans_.end(), [](const auto& person) {
            return person && person->get_role() == "Operator";
        });
        const auto agronomist_count = std::count_if(humans_.begin(), humans_.end(), [](const auto& person) {
            return person && person->get_role() == "Agronomist";
        });
        if (operator_count == 0) {
            QMessageBox::warning(this, "Нет операторов", "В humans.txt не найден ни один сотрудник с role=Operator.");
            return false;
        }

        current_save_folder_ = dir;
        greenhouse_manager_.save_manifest(greenhouse_registry_path_.toUtf8().toStdString());
        operator_label_->setText("Текущий оператор: Не выбран");
        refresh_all_views();
        if (sys_log_) {
            sys_log_->log("Загружена папка исходных данных: " + dir.toUtf8().toStdString());
            sys_log_->log("Загружено сотрудников: " + std::to_string(humans_.size()) +
                          ", операторов: " + std::to_string(operator_count) +
                          ", агрономов: " + std::to_string(agronomist_count));
        }
        log(QString("Исходные данные загружены. Персонал: %1, операторы: %2, агрономы: %3.")
            .arg(humans_.size()).arg(operator_count).arg(agronomist_count));
        return true;
    } catch (const std::exception& e) {
        handle_exception(e, "Загрузка исходных данных из " + dir);
        return false;
    }
}

void MainWindow::start_simulation_timer() {
    if (game_timer_) return;
    game_timer_ = new QTimer(this);
    connect(game_timer_, &QTimer::timeout, this, &MainWindow::on_game_tick);
    game_timer_->start(1000);
}

MainWindowCore::~MainWindowCore() {
    if (sys_log_) sys_log_->log("=== ЗАВЕРШЕНИЕ ПРОГРАММЫ ===");
}

void MainWindow::closeEvent(QCloseEvent *event) {
    auto_save_manager_.stop();
    save_current_data(false);
    greenhouse_manager_.save_manifest(greenhouse_registry_path_.toUtf8().toStdString());
    if (sys_log_) sys_log_->log("Пользователь закрыл окно программы.");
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

    if (tree_widget_) connect(tree_widget_, &QTreeWidget::itemClicked, this, &MainWindow::on_tree_item_clicked);
    if (beds_widget_) {
        connect(beds_widget_, &BedsWidget::add_bed_clicked, this, &MainWindow::on_add_bed_clicked);
        connect(beds_widget_, &BedsWidget::remove_bed_clicked, this, &MainWindow::on_remove_bed_clicked);
        connect(beds_widget_, &BedsWidget::plant_clicked, this, &MainWindow::on_plant_clicked);
        connect(beds_widget_, &BedsWidget::collect_clicked, this, &MainWindow::on_collect_to_storage_clicked);
        connect(beds_widget_, &BedsWidget::water_clicked, this, &MainWindow::on_water_clicked);
        connect(beds_widget_, &BedsWidget::fertilize_clicked, this, &MainWindow::on_fertilize_clicked);
        connect(beds_widget_, &BedsWidget::toggle_light_clicked, this, &MainWindow::on_toggle_bed_light_clicked);
        connect(beds_widget_, &BedsWidget::remove_dead_clicked, this, &MainWindow::on_remove_dead_clicked);
        connect(beds_widget_, &BedsWidget::change_agronomist_clicked, this, &MainWindow::on_change_bed_agronomist_clicked);
        connect(beds_widget_, &BedsWidget::plant_context_action, this, &MainWindow::on_plant_context_action);
    }
    if (bottom_panel_) connect(bottom_panel_, &BottomPanelWidget::speed_changed, this, &MainWindow::on_speed_changed);
}

void MainWindowCore::setup_ui() {
    auto* main_splitter = new QSplitter(Qt::Horizontal, this);
    auto* left_panel = new QWidget(this);
    auto* left_layout = new QVBoxLayout(left_panel);

    auto* btn_load_all = new QPushButton("Загрузить новую теплицу", this);
    btn_load_all->setObjectName("btn_load_all");
    left_layout->addWidget(btn_load_all);
    auto* btn_create_greenhouse = new QPushButton("＋ Создать новую теплицу", this);
    btn_create_greenhouse->setObjectName("btn_create_greenhouse");
    left_layout->addWidget(btn_create_greenhouse);
    auto* btn_switch_greenhouse = new QPushButton("Выбрать теплицу", this);
    btn_switch_greenhouse->setObjectName("btn_switch_greenhouse");
    left_layout->addWidget(btn_switch_greenhouse);

    operator_label_ = new QLabel("Текущий оператор: Не выбран", this);
    operator_label_->setStyleSheet("font-weight: bold; color: #2c3e50;");
    auto* btn_switch_operator = new QPushButton("Сменить оператора", this);
    btn_switch_operator->setObjectName("btn_switch_operator");
    left_layout->addWidget(operator_label_);
    weather_visual_label_ = new QLabel("Погода не определена", this);
    weather_visual_label_->setMinimumHeight(72);
    weather_visual_label_->setAlignment(Qt::AlignCenter);
    weather_visual_label_->setScaledContents(false);
    left_layout->addWidget(weather_visual_label_);
    left_layout->addWidget(btn_switch_operator);

    tree_widget_ = new QTreeWidget(this);
    tree_widget_->setObjectName("tree_widget");
    tree_widget_->setHeaderLabel("Структура теплицы");
    left_layout->addWidget(tree_widget_, 1);

    // Компактная панель времени и журнала теперь находится слева, под деревом.
    bottom_panel_ = new BottomPanelWidget(this);
    bottom_panel_->setMinimumHeight(145);
    bottom_panel_->setMaximumHeight(190);
    left_layout->addWidget(bottom_panel_, 0);

    environment_indicators_ = new EnvironmentIndicatorsWidget(this);
    auto* right_panel = new QWidget(this);
    auto* right_layout = new QVBoxLayout(right_panel);
    right_layout->setContentsMargins(0,0,0,0);
    right_layout->addWidget(environment_indicators_);
    tab_widget_ = new QTabWidget(this);
    right_layout->addWidget(tab_widget_,1);

    beds_widget_ = new BedsWidget(this);
    tab_widget_->addTab(beds_widget_, "Грядки");

    auto* plant_tab = new QWidget(this);
    auto* plant_tab_layout = new QHBoxLayout(plant_tab);
    plant_catalog_widget_ = new QListWidget(plant_tab);
    plant_catalog_widget_->setMinimumWidth(220);
    plant_catalog_widget_->setAlternatingRowColors(true);
    plant_catalog_widget_->setSpacing(4);
    auto* plant_info_panel = new QWidget(plant_tab);
    auto* plant_info_layout = new QVBoxLayout(plant_info_panel);
    plant_visual_label_ = new QLabel("Выберите растение", plant_info_panel);
    plant_visual_label_->setAlignment(Qt::AlignCenter);
    plant_visual_label_->setMinimumSize(380, 300);
    plant_visual_label_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    plant_visual_label_->setStyleSheet("QLabel { background: #edf5ed; border: 1px solid #c8d9c8; border-radius: 14px; padding: 10px; color: #456; }");
    plant_visual_label_->setScaledContents(false);
    plant_details_label_ = new QLabel("<h2>Карточка растения</h2><p>Выберите растение в списке, чтобы увидеть его состояние, параметры и рекомендации.</p>", plant_info_panel);
    plant_details_label_->setWordWrap(true);
    plant_details_label_->setTextFormat(Qt::RichText);
    plant_details_label_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    plant_details_label_->setStyleSheet("QLabel { background: #f7faf7; border: 1px solid #dce8dc; border-radius: 12px; padding: 14px; color: #24352b; }");
    auto* plant_actions = new QHBoxLayout();
    plant_collect_button_ = new QPushButton("Собрать урожай", plant_info_panel);
    plant_remove_button_ = new QPushButton("Удалить сгнившее", plant_info_panel);
    plant_collect_button_->setEnabled(false);
    plant_remove_button_->setEnabled(false);
    plant_collect_button_->setStyleSheet("QPushButton { background: #347b4b; color: white; padding: 9px 16px; border-radius: 8px; font-weight: 600; } QPushButton:disabled { background: #aab8ad; }");
    plant_remove_button_->setStyleSheet("QPushButton { background: #a64b45; color: white; padding: 9px 16px; border-radius: 8px; font-weight: 600; } QPushButton:disabled { background: #c6b1af; }");
    plant_actions->addWidget(plant_collect_button_);
    plant_actions->addWidget(plant_remove_button_);
    plant_actions->addStretch(1);
    plant_info_layout->addWidget(plant_visual_label_, 3);
    plant_info_layout->addWidget(plant_details_label_, 2);
    plant_info_layout->addLayout(plant_actions);
    plant_tab_layout->addWidget(plant_catalog_widget_, 1);
    plant_tab_layout->addWidget(plant_info_panel, 3);
    tab_widget_->addTab(plant_tab, "Растения");
    connect(plant_catalog_widget_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!greenhouse_ || row < 0) return;
        auto* item = plant_catalog_widget_->item(row);
        if (!item) return;
        const int bed_index = item->data(Qt::UserRole).toInt();
        const int plant_index = item->data(Qt::UserRole + 1).toInt();
        if (bed_index < 0 || plant_index < 0 ||
            static_cast<std::size_t>(bed_index) >= greenhouse_->get_bed_count()) return;
        const Bed* bed = greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
        const Plant* plant = bed ? bed->get_plant(static_cast<std::size_t>(plant_index)) : nullptr;
        if (!plant) return;
        const QString state = plant->get_is_dead() ? "Сгнило" :
            (plant->get_is_mature() ? "Готово к сбору" : QString::fromStdString(growth_stage_to_string(plant->get_stage())));
        const QString culture_name = QString::fromStdString(plant->get_type()).toHtmlEscaped();
        const QString stage_name = QString::fromStdString(growth_stage_to_string(plant->get_stage())).toHtmlEscaped();
        const QString state_color = plant->get_is_dead() ? "#a64b45" : (plant->get_is_mature() ? "#347b4b" : "#477da5");
        const QString progress = QString::number(std::clamp(plant->get_stage_progress() * 100.0, 0.0, 100.0), 'f', 1);
        plant_details_label_->setText(QString(
            "<div style='font-size:19px;font-weight:700;color:#203b2a'>%1</div>"
            "<div style='margin:5px 0 12px;color:%2;font-weight:700'>● %3</div>"
            "<table width='100%' cellspacing='7'>"
            "<tr><td><b>Здоровье</b><br><span style='font-size:16px'>%4%</span></td><td><b>Высота</b><br><span style='font-size:16px'>%5 см</span></td><td><b>Прогресс стадии</b><br><span style='font-size:16px'>%6%</span></td></tr>"
            "<tr><td colspan='3'><div style='height:8px;background:#dce8dc;border-radius:4px'><div style='height:8px;width:%6%;background:#5b9b68;border-radius:4px'></div></div></td></tr>"
            "<tr><td><b>Стадия</b><br>%7</td><td><b>До созревания</b><br>%8 ч</td><td><b>Требование к воде</b><br>%9%</td></tr>"
            "</table><hr style='border:0;border-top:1px solid #dce8dc'>"
            "<b>Оптимальные условия выращивания</b><br>"
            "Температура: %10 °C&nbsp;&nbsp; · &nbsp;&nbsp;Влажность: %11%<br>"
            "Кислотность почвы (pH): %12&nbsp;&nbsp; · &nbsp;&nbsp;CO₂: %13 ppm<br>"
            "Скорость роста: %14<br>Занимаемая площадь: %15 м²")
            .arg(culture_name, state_color, state)
            .arg(plant->get_current_health(), 0, 'f', 1)
            .arg(plant->get_height(), 0, 'f', 1).arg(progress).arg(stage_name)
            .arg(plant->get_hours_until_mature(), 0, 'f', 1)
            .arg(plant->get_water_requirement(), 0, 'f', 1)
            .arg(plant->get_optimal_temperature(), 0, 'f', 1)
            .arg(plant->get_optimal_humidity(), 0, 'f', 1)
            .arg(plant->get_optimal_ph(), 0, 'f', 1)
            .arg(plant->get_optimal_co2(), 0, 'f', 0)
            .arg(plant->get_culture_growth_speed(), 0, 'f', 2)
            .arg(plant->get_occupied_area(), 0, 'f', 2));
        if (plant_collect_button_) plant_collect_button_->setEnabled(plant->get_is_mature() && !plant->get_is_dead());
        if (plant_remove_button_) plant_remove_button_->setEnabled(plant->get_is_dead());
        const QString visual_id = QString::fromStdString(plant->get_visual_id());
        QString suffix = plant->get_is_dead() ? "_died.jpg" :
            (plant->get_is_mature() ? "_adult.jpg" : "_begin.jpg");
        QString image_path = QDir(current_save_folder_).filePath("visuals/plants/" + visual_id + "/" + visual_id + suffix);
        if (!QFileInfo::exists(image_path))
            image_path = QDir(QCoreApplication::applicationDirPath()).filePath("visuals/plants/" + visual_id + "/" + visual_id + suffix);
        QPixmap pixmap(image_path);
        if (!pixmap.isNull()) plant_visual_label_->setPixmap(pixmap.scaled(640, 480, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        else { plant_visual_label_->setPixmap(QPixmap()); plant_visual_label_->setText("Изображение растения не найдено"); }
    });

    connect(plant_collect_button_, &QPushButton::clicked, this, [this]() {
        const auto* item = plant_catalog_widget_ ? plant_catalog_widget_->currentItem() : nullptr;
        if (!greenhouse_ || !item) return;
        const int bed_index = item->data(Qt::UserRole).toInt();
        const int plant_index = item->data(Qt::UserRole + 1).toInt();
        if (bed_index < 0 || plant_index < 0 || static_cast<std::size_t>(bed_index) >= greenhouse_->get_bed_count()) return;
        Bed* bed = greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
        Plant* plant = bed ? bed->get_plant(static_cast<std::size_t>(plant_index)) : nullptr;
        if (!plant || !plant->get_is_mature() || plant->get_is_dead()) return;
        if (bed->get_agronomist_name().empty()) { QMessageBox::warning(this, "Не назначен агроном", "Назначьте агронома этой грядке перед сбором урожая."); return; }
        if (is_agronomist_repairing(bed->get_agronomist_name())) { QMessageBox::warning(this, "Агроном занят", "Ответственный агроном сейчас ремонтирует оборудование."); return; }
        const QString type = QString::fromStdString(plant->get_type());
        try {
            Bed_care_service{}.collect_plant(*bed, static_cast<std::size_t>(plant_index), storage_, 1.5, [](Plant*) {});
            log(QString("Собрано растение «%1» из вкладки «Растения».").arg(type));
            log_business_action(QString("Сбор растения «%1» из карточки культуры").arg(type), "Агроном");
            refresh_all_views();
            save_current_data(false);
        } catch (const std::exception& e) { handle_exception(e, "Сбор растения"); }
    });
    connect(plant_remove_button_, &QPushButton::clicked, this, [this]() {
        const auto* item = plant_catalog_widget_ ? plant_catalog_widget_->currentItem() : nullptr;
        if (!greenhouse_ || !item) return;
        const int bed_index = item->data(Qt::UserRole).toInt();
        const int plant_index = item->data(Qt::UserRole + 1).toInt();
        if (bed_index < 0 || plant_index < 0 || static_cast<std::size_t>(bed_index) >= greenhouse_->get_bed_count()) return;
        Bed* bed = greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
        Plant* plant = bed ? bed->get_plant(static_cast<std::size_t>(plant_index)) : nullptr;
        if (!plant || !plant->get_is_dead()) return;
        const QString type = QString::fromStdString(plant->get_type());
        if (QMessageBox::question(this, "Удаление сгнившего растения",
                QString("Удалить сгнившее растение «%1» с грядки %2?").arg(type).arg(bed_index + 1),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
        bed->remove_plant(static_cast<std::size_t>(plant_index));
        log(QString("Сгнившее растение «%1» удалено из вкладки «Растения».").arg(type));
        log_business_action(QString("Удаление сгнившего растения «%1» из карточки культуры").arg(type));
        refresh_all_views();
        save_current_data(false);
    });

    auto* storage_tab = new QWidget();
    auto* storage_layout = new QVBoxLayout(storage_tab);
    storage_capacity_label_ = new QLabel("Склад: 0 / 0 кг", this);
    storage_list_widget_ = new QListWidget(this);
    auto* btn_export_storage = new QPushButton("Экспорт склада", this);
    btn_export_storage->setObjectName("btn_export_storage");
    auto* btn_add_warehouse = new QPushButton("＋ Добавить новый склад (администратор)", this);
    btn_add_warehouse->setObjectName("btn_add_warehouse");
    storage_layout->addWidget(storage_capacity_label_);
    storage_layout->addWidget(storage_list_widget_);
    storage_layout->addWidget(btn_export_storage);
    storage_layout->addWidget(btn_add_warehouse);
    connect(btn_add_warehouse, &QPushButton::clicked, this, [this]() {
        const Human* current = nullptr;
        for (const auto& person : humans_) if (person && QString::fromStdString(person->get_full_name()) == current_operator_name_) { current = person.get(); break; }
        const auto* op = dynamic_cast<const Operator*>(current);
        if (!op || op->get_access_level() < 5) {
            Warehouse_permission_exception error; handle_exception(error, "Создание склада"); return;
        }
        bool ok = false;
        const QString name = QInputDialog::getText(this, "Новый склад", "Название склада:", QLineEdit::Normal, QString(), &ok).trimmed();
        if (!ok || name.isEmpty()) return;
        const double capacity = QInputDialog::getDouble(this, "Новый склад", "Вместимость (кг):", 500.0, 1.0, 1000000.0, 1, &ok);
        if (!ok) return;
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/warehouses";
        QDir().mkpath(dir);
        QString safe = name; safe.replace(QRegularExpression("[^\\p{L}\\p{N}_-]"), "_");
        const QString path = QDir(dir).filePath(safe + ".txt");
        if (QFileInfo::exists(path)) { QMessageBox::warning(this, "Склад уже существует", "Склад с таким именем уже создан."); return; }
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) { QMessageBox::warning(this, "Ошибка склада", "Не удалось создать файл склада."); return; }
        QTextStream out(&file); out << "name=" << name << "\ncapacity=" << capacity << "\n"; file.close();
        log(QString("Администратор создал склад «%1» вместимостью %2 кг. Файл: %3").arg(name).arg(capacity).arg(path));
        QMessageBox::information(this, "Склад создан", "Создан отдельный файл склада. Текущий склад теплицы не изменён.");
    });
    tab_widget_->addTab(storage_tab, "Склад");

    auto* equip_tab = new QWidget();
    auto* equip_layout = new QVBoxLayout(equip_tab);
    equipment_list_widget_ = new QListWidget(this);
    auto* equip_btns = new QHBoxLayout();
    auto* btn_add_lamp = new QPushButton("Добавить оборудование", this);
    btn_add_lamp->setObjectName("btn_add_equipment");
    auto* btn_repair_all = new QPushButton("Начать ремонт выбранного", this);
    btn_repair_all->setObjectName("btn_repair_equipment");
    equip_btns->addWidget(btn_add_lamp);
    equip_btns->addWidget(btn_repair_all);
    equip_layout->addWidget(equipment_list_widget_);
    equip_layout->addLayout(equip_btns);
    tab_widget_->addTab(equip_tab, "Оборудование");

    auto* humans_tab = new QWidget();
    auto* humans_layout = new QVBoxLayout(humans_tab);
    humans_list_widget_ = new QListWidget(this);
    auto* btn_hire = new QPushButton("Нанять сотрудника", this);
    btn_hire->setObjectName("btn_add_human");
    humans_layout->addWidget(humans_list_widget_);
    humans_layout->addWidget(btn_hire);
    tab_widget_->addTab(humans_tab, "Персонал");

    auto* schedule_tab = new QWidget();
    auto* sched_layout = new QVBoxLayout(schedule_tab);
    schedule_table_widget_ = new QTableWidget(this);
    schedule_table_widget_->setColumnCount(8);
    schedule_table_widget_->setHorizontalHeaderLabels({"Название", "Тип", "Грядка", "Оборудование", "Первый запуск, ч", "Период, ч", "Приоритет", "Состояние"});
    schedule_table_widget_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    schedule_table_widget_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    auto* btn_add_task = new QPushButton("Создать автооперацию", this);
    btn_add_task->setObjectName("btn_add_schedule_operation");
    sched_layout->addWidget(schedule_table_widget_);
    sched_layout->addWidget(btn_add_task);
    tab_widget_->addTab(schedule_tab, "Расписание");

    main_splitter->addWidget(left_panel);
    main_splitter->addWidget(right_panel);
    main_splitter->setStretchFactor(0, 0);
    main_splitter->setStretchFactor(1, 1);
    main_splitter->setSizes({310, 990});
    setCentralWidget(main_splitter);
}

void MainWindow::on_game_tick() {
    const double previous_game_time = time_manager_.get_total_hours();
    time_manager_.tick(1.0);
    const double simulated_hours = time_manager_.get_total_hours() - previous_game_time;

    if (simulated_hours > 0.0) {
        weather_timer_ += simulated_hours;
        while (weather_timer_ >= 24.0) {
            weather_timer_ -= 24.0;

            static std::random_device rd;
            static std::mt19937 gen(rd());
            // Взвешенная модель: снег редок вне холодного сезона, гроза реже дождя.
            const int day = static_cast<int>(std::fmod(std::max(0.0, time_manager_.get_total_hours()) / 24.0, 360.0));
            const bool cold_season = day < 60 || day >= 300;
            std::discrete_distribution<> weather_pick = cold_season
                ? std::discrete_distribution<>({55, 22, 8, 15})
                : std::discrete_distribution<>({58, 30, 10, 2});
            const int r = weather_pick(gen);
            if (r == 0) current_weather_ = std::make_unique<Clear>();
            else if (r == 1) current_weather_ = std::make_unique<Rain>();
            else if (r == 2) current_weather_ = std::make_unique<Storm>();
            else current_weather_ = std::make_unique<Snow>();

            log("Погода изменилась на: " + QString::fromStdString(current_weather_->get_name()));
            refresh_weather_visual();
        }

        for (std::size_t bed_index = 0; bed_index < greenhouse_->get_bed_count(); ++bed_index) {
            Bed* bed = greenhouse_->get_bed(bed_index);
            if (!bed) continue;
            const double moisture_delta = current_weather_->get_moisture_effect() * simulated_hours;
            bed->set_moisture(std::clamp(bed->get_moisture() + moisture_delta, 0.0, 100.0));
            bed->set_soil_ph(std::clamp(bed->get_soil_ph() + current_weather_->get_ph_effect() * simulated_hours, 0.0, 14.0));
            bed->set_weather_growth_factor(current_weather_->get_growth_modifier());
        }

        Simulation_service simulation_service;
        const auto tick_result = simulation_service.advance(*greenhouse_, schedule_, simulated_hours,
            time_manager_.get_total_hours(), is_bed_light_on_);
        if (current_selected_bed_) is_bed_light_on_ = current_selected_bed_->get_lighting_on();
        if (tick_result.sensor_updated || tick_result.repair_state_changed) refresh_equipment_view();
        for (const auto& equipment_name : tick_result.completed_repairs) {
            log("Ремонт оборудования «" + QString::fromStdString(equipment_name) + "» завершён.");
            log_business_action("Завершён ремонт оборудования «" + QString::fromStdString(equipment_name) + "»", "Агроном");
        }
        save_schedule_data();
    }

    bottom_panel_->set_time_text(QString::fromStdString(time_manager_.get_formatted_time()));
    bottom_panel_->set_weather_text("Погода: " + QString::fromStdString(current_weather_->get_name()));
    refresh_weather_visual();

    if (current_selected_bed_) {
        beds_widget_->set_bed(current_selected_bed_, is_bed_light_on_, time_manager_.get_total_hours());
        if (environment_indicators_) environment_indicators_->set_values(
            current_selected_bed_->get_lighting_on() ? current_selected_bed_->get_light_intensity() : 0.0,
            current_selected_bed_->get_moisture(), current_selected_bed_->get_soil_ph(),
            current_selected_bed_->get_co2_level(), current_selected_bed_->get_readiness());
    }

    if (tab_widget_->currentIndex() == 5) {
        refresh_schedule_view();
    }
    schedule_auto_save();
}

void MainWindow::on_speed_changed(int index) {
    bool is_admin = false;
    for (const auto& person : humans_) {
        if (person && QString::fromStdString(person->get_full_name()) == current_operator_name_) {
            const auto* op = dynamic_cast<const Operator*>(person.get());
            is_admin = op && op->get_access_level() >= 5; break;
        }
    }
    if (!is_admin) { bottom_panel_->set_speed_multiplier(time_manager_.get_speed_multiplier()); return; }
    const double speeds[] = {0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 50.0, 100.0};
    if (index >= 0 && index < 10) {
        time_manager_.set_speed_multiplier(speeds[index]);
        bottom_panel_->set_speed_text(QString("Скорость: x%1").arg(speeds[index]));
    }
}

bool MainWindow::select_operator_dialog(bool is_startup) {
    const QString title = is_startup ? "Шаг 2 из 2 — вход оператора" : "Смена оператора";
    const QString credentials_path = QDir(farm_data_directory_).filePath("auth.txt");
    Authorization_manager authorization(credentials_path.toUtf8().toStdString());

    auto is_admin = [](const Human* person) {
        const auto* op = dynamic_cast<const Operator*>(person);
        return op && op->get_access_level() >= 5;
    };

    // Администратор считается настроенным только тогда, когда у оператора
    // с уровнем доступа 5 есть действующая запись логина и пароля.
    bool admin_account_exists = false;
    for (const auto& person : humans_) {
        if (person && is_admin(person.get()) &&
            authorization.has_account(person->get_full_name())) {
            admin_account_exists = true;
            break;
        }
    }

    QStringList operators;
    std::vector<std::size_t> indexes;
    for (std::size_t i = 0; i < humans_.size(); ++i) {
        const Human* person = humans_[i].get();
        if (!person || person->get_role() != "Operator") continue;
        const bool has_credentials = authorization.has_account(person->get_full_name());
        const bool may_bootstrap_admin = !admin_account_exists && is_admin(person);
        // Обычный оператор без учётной записи в список входа не попадает.
        // Единственное исключение — однократная первичная настройка администратора.
        if (has_credentials || may_bootstrap_admin) {
            operators << QString::fromStdString(person->get_full_name()) +
                (may_bootstrap_admin && !has_credentials ? " (первичная настройка администратора)" : "");
            indexes.push_back(i);
        }
    }

    if (operators.isEmpty()) {
        QMessageBox::warning(this, title,
            "Нет операторов с учётными записями. Администратор должен иметь access=5 в humans.txt "
            "и пройти первичную настройку логина и пароля.");
        return false;
    }

    bool ok = false;
    const QString selected = QInputDialog::getItem(
        this, title, "Выберите оператора для входа:", operators, 0, false, &ok);
    if (!ok || selected.isEmpty()) return false;

    const int selected_row = operators.indexOf(selected);
    if (selected_row < 0 || static_cast<std::size_t>(selected_row) >= indexes.size()) return false;
    Human* selected_person = humans_[indexes[static_cast<std::size_t>(selected_row)]].get();
    if (!selected_person) return false;

    const QString operator_name = QString::fromStdString(selected_person->get_full_name());
    bool authenticated = false;

    if (!authorization.has_account(operator_name.toUtf8().toStdString())) {
        // Одноразовая настройка только для оператора-администратора.
        if (admin_account_exists || !is_admin(selected_person)) return false;
        QMessageBox::information(this, "Первичная настройка администратора",
            "Для первого администратора необходимо создать учётную запись. "
            "После этого вход без логина и пароля будет невозможен.");
        bool login_ok = false;
        const QString login = QInputDialog::getText(this, "Создание администратора",
            "Логин администратора:", QLineEdit::Normal, QString(), &login_ok).trimmed();
        if (!login_ok) return false;
        if (!QRegularExpression("^[A-Za-z0-9_.-]{3,32}$").match(login).hasMatch()) { QMessageBox::warning(this, "Недопустимый тип аргумента", "Логин должен содержать 3–32 английских символа, цифры или . _ -."); return select_operator_dialog(is_startup); }
        bool password_ok = false;
        const QString password = QInputDialog::getText(this, "Создание администратора",
            "Пароль (не менее 8 символов):", QLineEdit::Password, QString(), &password_ok);
        if (!password_ok) return false;
        bool confirm_ok = false;
        const QString confirm = QInputDialog::getText(this, "Создание администратора",
            "Повторите пароль:", QLineEdit::Password, QString(), &confirm_ok);
        if (!confirm_ok || password != confirm) {
            QMessageBox::warning(this, "Ошибка", "Пароли не совпадают.");
            return false;
        }
        std::string error;
        if (!authorization.create_account(operator_name.toUtf8().toStdString(), login.toUtf8().toStdString(),
                                          password.toUtf8().toStdString(), &error)) {
            QMessageBox::warning(this, "Не удалось создать администратора", QString::fromStdString(error));
            return false;
        }
        authenticated = authorization.authenticate(operator_name.toUtf8().toStdString(), login.toUtf8().toStdString(), password.toUtf8().toStdString());
    } else {
        while (!authenticated) {
            bool login_ok = false;
            const QString login = QInputDialog::getText(this, "Авторизация оператора",
                "Логин:", QLineEdit::Normal, QString(), &login_ok).trimmed();
            if (!login_ok) return false;
            bool password_ok = false;
            const QString password = QInputDialog::getText(this, "Авторизация оператора",
                "Пароль:", QLineEdit::Password, QString(), &password_ok);
            if (!password_ok) return false;
            authenticated = authorization.authenticate(operator_name.toUtf8().toStdString(),
                                                       login.toUtf8().toStdString(), password.toUtf8().toStdString());
            if (!authenticated)
                QMessageBox::warning(this, "Ошибка авторизации",
                    "Неверный пароль или логин. Попробуйте ещё раз — вы останетесь в окне авторизации.");
        }
    }

    if (!authenticated) return false;
    current_operator_name_ = operator_name;
    if (bottom_panel_) bottom_panel_->set_speed_control_enabled(is_admin(selected_person));
    operator_label_->setText("Текущий оператор: " + current_operator_name_ +
        (is_admin(selected_person) ? " (Администратор)" : ""));
    if (sys_log_) sys_log_->log("Успешная авторизация оператора: " + current_operator_name_.toUtf8().toStdString());
    return true;
}

void MainWindow::on_switch_operator_clicked() {
    if (select_operator_dialog(false)) {
        if (act_log_) act_log_->log_action("Система", "Все", "Смена оператора на: " + current_operator_name_.toUtf8().toStdString());
        log("Смена оператора. Вы вошли как: " + current_operator_name_);
        if (sys_log_) sys_log_->log("Смена активного пользователя: " + current_operator_name_.toUtf8().toStdString());
        save_current_data(false);
    }
}

bool MainWindowCore::is_agronomist_repairing(const std::string& full_name) const {
    std::vector<Equipment*> equipment_items;
    for (std::size_t i = 0; greenhouse_ && i < greenhouse_->get_equipment_count(); ++i)
        equipment_items.push_back(greenhouse_->get_equipment(i));
    return Equipment_repair_service{}.is_agronomist_busy(full_name, equipment_items);
}

bool MainWindow::assign_agronomist_dialog(QString* selected_name) {
    QStringList agronomists;
    for (const auto& person : humans_) {
        if (person && person->get_role() == "Agronomist") {
            const std::string full_name = person->get_full_name();
            if (!is_agronomist_repairing(full_name)) agronomists << QString::fromStdString(full_name) + " (Агроном)";
        }
    }

    if (agronomists.isEmpty()) {
        QMessageBox::warning(this, "Нет агрономов",
            "В загруженных исходных данных нет агрономов. Добавьте агронома через найм персонала.");
        return false;
    }

    bool ok = false;
    const QString selected = QInputDialog::getItem(this, "Назначение агронома",
        "Выберите агронома из загруженного персонала:", agronomists, 0, false, &ok);
    if (!ok || selected.isEmpty()) return false;

    if (selected_name) *selected_name = selected.section(" (", 0, 0);
    if (act_log_) act_log_->log_action("Агроном", selected.toUtf8().toStdString(), "Назначен ответственным за действие");
    log("Действие выполняет агроном: " + selected);
    return true;
}

void MainWindow::on_add_bed_clicked() {
    bool ok = false;
    const double length = QInputDialog::getDouble(this, "Новая грядка", "Длина грядки (м):",
        5.0, 0.1, greenhouse_->get_length(), 2, &ok);
    if (!ok) return;
    const double width = QInputDialog::getDouble(this, "Новая грядка", "Ширина грядки (м):",
        2.0, 0.1, greenhouse_->get_width(), 2, &ok);
    if (!ok) return;
    QString agronomist_name;
    if (!assign_agronomist_dialog(&agronomist_name)) return;
    try {
        Bed_management_service bed_service;
        Bed& created_bed = bed_service.create_bed(*greenhouse_, length, width, agronomist_name.toUtf8().toStdString());
        log(QString("Добавлена грядка размером %1×%2 м.").arg(length).arg(width));
        log_business_action(QString("Добавлена грядка %1×%2 м; агроном: %3").arg(length).arg(width).arg(agronomist_name));
        if (act_log_) act_log_->log_action("Оператор", current_operator_name_.toUtf8().toStdString(), "Добавил грядку с проверкой геометрии");
        refresh_all_views();
    } catch (const Greenhouse_full_exception& e) {
        handle_exception(e, "Добавление грядки (недостаточно площади)");
    } catch (const std::exception& e) {
        handle_exception(e, "Добавление грядки (проверьте границы и пересечения)");
    }
}

void MainWindow::on_remove_bed_clicked() {
    if (!current_selected_bed_) {
        QMessageBox::warning(this, "Внимание", "Выберите грядку для удаления!");
        return;
    }
    try {
        Bed_management_service bed_service;
        const std::size_t index_to_remove = bed_service.index_of(*greenhouse_, current_selected_bed_);
        bed_service.remove_bed(*greenhouse_, index_to_remove);
        current_selected_bed_ = nullptr;
        log("Грядка удалена.");
        log_business_action("Удалена грядка");
        refresh_all_views();
    } catch (const std::exception& e) {
        handle_exception(e, "Удаление грядки");
    }
}

void MainWindow::on_plant_clicked(int slot_index) {
    if (!current_selected_bed_) return;
    Planting_service planting_service;
    constexpr double plant_cell_area = Planting_service::plant_footprint_area;
    const int total_slots = static_cast<int>(std::floor((current_selected_bed_->get_area() + 1e-9) / plant_cell_area));
    const int occupied_slots = static_cast<int>(current_selected_bed_->get_plant_count());
    const int max_count = std::max(0, total_slots - occupied_slots);
    Q_UNUSED(slot_index); // Любое свободное место на грядке доступно для посадки.
    if (max_count <= 0) {
        QMessageBox::warning(this, "Нет свободного места", QString("Свободная площадь: %1 м². Для одного растения требуется %2 м².")
            .arg(current_selected_bed_->get_free_plant_area(), 0, 'f', 2).arg(plant_cell_area, 0, 'f', 2));
        return;
    }
    const auto& types = file_manager_.get_plant_types();
    QStringList items;
    QMap<QString, const Plant_type_data*> available_types;
    for (const auto& type : types) {
        const QString visual_id = QString::fromStdString(type.get_visual_id());
        if (beds_widget_ && beds_widget_->has_plant_visuals(visual_id)) {
            const QString display = QString::fromStdString(type.get_type_name());
            items << display;
            available_types.insert(display, &type);
        }
    }
    if (items.isEmpty()) {
        QMessageBox::warning(this, "Нет доступных культур", "Для посадки добавьте все три изображения культуры в папку visuals/plants/<visual_id>.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Посадка культуры");
    dialog.setMinimumWidth(420);
    auto* form = new QFormLayout(&dialog);
    auto* crop_box = new QComboBox(&dialog);
    crop_box->addItems(items);
    auto* count_spin = new QSpinBox(&dialog);
    count_spin->setRange(1, max_count);
    count_spin->setValue(std::min(4, max_count));
    auto* agronomist_box = new QComboBox(&dialog);
    for (const auto& person : humans_) {
        if (person && person->get_role() == "Agronomist" && !is_agronomist_repairing(person->get_full_name()))
            agronomist_box->addItem(QString::fromStdString(person->get_full_name()));
    }
    if (!current_selected_bed_->get_agronomist_name().empty())
        agronomist_box->setCurrentText(QString::fromStdString(current_selected_bed_->get_agronomist_name()));
    auto* capacity_label = new QLabel(&dialog);
    auto update_capacity = [=]() {
        capacity_label->setText(QString("Максимум: %1 растений | Размер одного растения: %2 м² | Свободно: %3 м²")
            .arg(max_count).arg(plant_cell_area, 0, 'f', 2).arg(current_selected_bed_->get_free_plant_area(), 0, 'f', 2));
    };
    update_capacity();
    form->addRow("Культура:", crop_box);
    form->addRow("Количество:", count_spin);
    form->addRow("Ответственный агроном:", agronomist_box);
    form->addRow("Вместимость:", capacity_label);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (agronomist_box->count() == 0) {
        QMessageBox::warning(this, "Нет агрономов", "Сначала наймите агронома.");
        return;
    }
    if (dialog.exec() != QDialog::Accepted) return;
    const auto* selected_data = available_types.value(crop_box->currentText(), nullptr);
    if (!selected_data) return;
    const int count = count_spin->value();
    if (!current_selected_bed_->can_fit_plants(static_cast<std::size_t>(count), plant_cell_area)) {
        QMessageBox::warning(this, "Недостаточно места", QString("Можно посадить не более %1 растений.").arg(max_count));
        return;
    }
    try {
        const auto planted = planting_service.plant(*current_selected_bed_, *selected_data,
            static_cast<std::size_t>(count), agronomist_box->currentText().toUtf8().toStdString(),
            slot_index < 0 ? 0u : static_cast<std::size_t>(slot_index));
        log(QString("Посажено %1 растений культуры «%2». Агроном: %3.").arg(count).arg(crop_box->currentText()).arg(agronomist_box->currentText()));
        log_business_action(QString("Посадка: %1 растений культуры «%2», агроном: %3").arg(count).arg(crop_box->currentText()).arg(agronomist_box->currentText()), "Агроном");
        refresh_all_views();
        save_current_data(false);
    } catch (const std::exception& e) { handle_exception(e, "Посадка растений"); }
}

void MainWindow::on_change_bed_agronomist_clicked() {
    if (!current_selected_bed_) return;
    QStringList names;
    for (const auto& person : humans_) {
        if (person && person->get_role() == "Agronomist" &&
            !is_agronomist_repairing(person->get_full_name()))
            names << QString::fromStdString(person->get_full_name());
    }
    names.removeDuplicates();
    if (names.isEmpty()) {
        QMessageBox::warning(this, "Нет доступных агрономов", "Наймите агронома или дождитесь завершения ремонта оборудования.");
        return;
    }
    bool ok = false;
    const QString current = QString::fromStdString(current_selected_bed_->get_agronomist_name());
    const QString selected = QInputDialog::getItem(this, "Ответственный агроном",
        "Выберите агронома для грядки:", names, std::max(0, static_cast<int>(names.indexOf(current))), false, &ok);
    if (!ok || selected.isEmpty()) return;
    current_selected_bed_->set_agronomist_name(selected.toUtf8().toStdString());
    log("Для грядки назначен агроном: " + selected);
    log_business_action("Назначен агроном грядки: " + selected, "Администратор");
    refresh_all_views();
    save_current_data(false);
}

void MainWindow::on_water_clicked() {
    if (!current_selected_bed_) return;
    if (is_agronomist_repairing(current_selected_bed_->get_agronomist_name())) { QMessageBox::warning(this, "Агроном занят", "Ответственный агроном ремонтирует оборудование и временно не может выполнять полив."); return; }
    if (current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(this, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }
    Single_use_equipment* selected_equipment = nullptr;
    QStringList equipment_names;
    std::vector<Single_use_equipment*> watering_devices;
    for (std::size_t i = 0; greenhouse_ && i < greenhouse_->get_equipment_count(); ++i) {
        Equipment* equipment = greenhouse_->get_equipment(i);
        if (equipment && equipment->get_type() == "Watering_equipment") {
            if (auto* device = dynamic_cast<Single_use_equipment*>(equipment)) {
                watering_devices.push_back(device);
                equipment_names << QString::fromStdString(device->get_name());
            }
        }
    }
    if (watering_devices.size() > 1) {
        bool chosen = false;
        const QString name = QInputDialog::getItem(this, "Выбор системы полива",
            "Какое оборудование использовать для выбранной грядки?", equipment_names, 0, false, &chosen);
        if (!chosen) return;
        const int index = equipment_names.indexOf(name);
        if (index >= 0) selected_equipment = watering_devices[static_cast<std::size_t>(index)];
    } else if (!watering_devices.empty()) selected_equipment = watering_devices.front();
    try {
        if (selected_equipment && selected_equipment->get_resource_left() < selected_equipment->get_resource_consumption())
            throw Invalid_argument_exception("watering_resource", "В выбранной системе недостаточно воды");
        if (selected_equipment) selected_equipment->turn_on();
        Bed_care_service{}.water_bed(*current_selected_bed_, 15.0);
        if (selected_equipment) selected_equipment->use(selected_equipment->get_resource_consumption());
        log("Грядка полита.");
        log_business_action("Полив грядки; агроном: " + QString::fromStdString(current_selected_bed_->get_agronomist_name()), "Агроном");
        refresh_all_views();
    } catch (const std::exception& e) {
        if (selected_equipment) selected_equipment->turn_off();
        handle_exception(e, "Полив (влажность > 100% или проблема оборудования)");
    }
}

void MainWindow::on_fertilize_clicked() {
    if (!current_selected_bed_) return;
    if (is_agronomist_repairing(current_selected_bed_->get_agronomist_name())) { QMessageBox::warning(this, "Агроном занят", "Ответственный агроном ремонтирует оборудование и временно не может удобрять грядку."); return; }
    if (current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(this, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }
    Single_use_equipment* selected_equipment = nullptr;
    QStringList equipment_names;
    std::vector<Single_use_equipment*> fertilizer_devices;
    for (std::size_t i = 0; greenhouse_ && i < greenhouse_->get_equipment_count(); ++i) {
        Equipment* equipment = greenhouse_->get_equipment(i);
        if (equipment && equipment->get_type() == "Fertilizer_equipment") {
            if (auto* device = dynamic_cast<Single_use_equipment*>(equipment)) {
                fertilizer_devices.push_back(device);
                equipment_names << QString::fromStdString(device->get_name());
            }
        }
    }
    if (fertilizer_devices.size() > 1) {
        bool chosen = false;
        const QString name = QInputDialog::getItem(this, "Выбор дозатора удобрений",
            "Какое оборудование использовать для выбранной грядки?", equipment_names, 0, false, &chosen);
        if (!chosen) return;
        const int index = equipment_names.indexOf(name);
        if (index >= 0) selected_equipment = fertilizer_devices[static_cast<std::size_t>(index)];
    } else if (!fertilizer_devices.empty()) selected_equipment = fertilizer_devices.front();
    try {
        if (selected_equipment && selected_equipment->get_resource_left() < selected_equipment->get_resource_consumption())
            throw Invalid_argument_exception("fertilizer_resource", "В выбранном дозаторе недостаточно удобрения");
        if (selected_equipment) selected_equipment->turn_on();
        Bed_care_service{}.fertilize_bed(*current_selected_bed_, 0.5);
        if (selected_equipment) selected_equipment->use(selected_equipment->get_resource_consumption());
        log("Грядка удобрена.");
        log_business_action("Удобрение грядки; агроном: " + QString::fromStdString(current_selected_bed_->get_agronomist_name()), "Агроном");
        refresh_all_views();
    } catch (const std::exception& e) {
        if (selected_equipment) selected_equipment->turn_off();
        handle_exception(e, "Удобрение (pH вышел за пределы или проблема оборудования)");
    }
}

void MainWindow::on_toggle_bed_light_clicked() {
    if (!current_selected_bed_) return;
    is_bed_light_on_ = !current_selected_bed_->get_lighting_on();
    current_selected_bed_->set_lighting_on(is_bed_light_on_);
    if (is_bed_light_on_) {
        bool ok = false;
        const double intensity = QInputDialog::getDouble(this, "Освещённость грядки",
            "Интенсивность освещения (%):", current_selected_bed_->get_light_intensity(), 0.0, 100.0, 1, &ok);
        if (!ok) { is_bed_light_on_ = false; return; }
        current_selected_bed_->set_light_intensity(intensity);
    }
    log_business_action(QString("Освещение грядки: %1; интенсивность: %2%").arg(is_bed_light_on_ ? "ВКЛ" : "ВЫКЛ").arg(is_bed_light_on_ ? current_selected_bed_->get_light_intensity() : 0.0));
    log(QString("Свет на грядке: %1; интенсивность: %2%")
        .arg(is_bed_light_on_ ? "ВКЛ" : "ВЫКЛ").arg(is_bed_light_on_ ? current_selected_bed_->get_light_intensity() : 0.0));
    refresh_all_views();
}

void MainWindow::on_collect_to_storage_clicked() {
    if (!current_selected_bed_) return;
    if (is_agronomist_repairing(current_selected_bed_->get_agronomist_name())) { QMessageBox::warning(this, "Агроном занят", "Ответственный агроном ремонтирует оборудование и временно не может собирать урожай."); return; }
    if (current_selected_bed_->get_agronomist_name().empty()) { QMessageBox::warning(this, "Не назначен агроном", "Сначала назначьте агронома этой грядке."); return; }

    try {
        const auto harvested = Bed_care_service{}.collect_mature(*current_selected_bed_, storage_, 1.5,
            [](Plant*) {});
        if (harvested == 0) {
            log("Нет созревших растений.");
            return;
        }
        log(QString("Собрано растений: %1.").arg(harvested));
        log_business_action(QString("Сбор урожая: %1 растений со грядки").arg(harvested), "Агроном");
        refresh_all_views();
    } catch (const Storage_overflow_exception& e) {
        handle_exception(e, "Сбор урожая (склад переполнен)");
    }
}

void MainWindow::on_remove_dead_clicked() {
    if (!current_selected_bed_) return;
    try {
        const auto removed = static_cast<int>(Bed_care_service{}.remove_dead(*current_selected_bed_,
            [this](Plant*) {
                constexpr double fertilizer_yield = 0.25;
                if (storage_.get_free_space() >= fertilizer_yield) storage_.add("Удобрение", fertilizer_yield);
                for (std::size_t i = 0; i < greenhouse_->get_equipment_count(); ++i) {
                    Equipment* equipment = greenhouse_->get_equipment(i);
                    if (equipment && equipment->get_type() == "Fertilizer_equipment") {
                        if (auto* fertilizer = dynamic_cast<Single_use_equipment*>(equipment))
                            fertilizer->add_resource(fertilizer_yield);
                        break;
                    }
                }
            }));
        if (removed > 0) {
            log(QString("Собрано погибших растений: %1. Получено удобрения: %2 ед.").arg(removed).arg(removed * 0.25, 0, 'f', 2));
            log_business_action(QString("Удаление погибших растений: %1; получено удобрения: %2 ед.").arg(removed).arg(removed * 0.25, 0, 'f', 2), "Агроном");
            refresh_all_views();
        }
    } catch (const std::exception& e) {
        handle_exception(e, "Удаление мертвых растений");
    }
}

void MainWindow::on_add_equipment_clicked() {
    // В диалоге показываются только те типы оборудования, для которых в проекте
    // существуют конкретные (не абстрактные) классы и загрузчик файлов.
    QDialog dialog(this);
    dialog.setWindowTitle("Добавление оборудования");
    dialog.setMinimumWidth(460);

    auto* form = new QFormLayout(&dialog);
    auto* type_box = new QComboBox(&dialog);
    type_box->addItem("Осветительная лампа", "Lighting");
    type_box->addItem("Вентиляционная установка", "Ventilation_equipment");
    type_box->addItem("Датчик освещённости", "Light_sensor");
    type_box->addItem("Датчик CO2", "CO2_sensor");
    type_box->addItem("Система полива", "Watering_equipment");
    type_box->addItem("Система внесения удобрений", "Fertilizer_equipment");

    auto* name_edit = new QLineEdit(&dialog);
    name_edit->setPlaceholderText("Введите название оборудования");
    name_edit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[А-Яа-яЁё0-9 _-]*$"), name_edit));

    auto* energy_spin = new QDoubleSpinBox(&dialog);
    energy_spin->setRange(0.0, 1000000.0);
    energy_spin->setDecimals(2);
    energy_spin->setValue(50.0);
    energy_spin->setSuffix(" ед.");

    // Параметры осветительного оборудования.
    auto* brightness_spin = new QDoubleSpinBox(&dialog);
    brightness_spin->setRange(0.0, 100.0);
    brightness_spin->setDecimals(1);
    brightness_spin->setValue(80.0);
    brightness_spin->setSuffix(" %");

    auto* spectrum_spin = new QDoubleSpinBox(&dialog);
    spectrum_spin->setRange(380.0, 780.0);
    spectrum_spin->setDecimals(0);
    spectrum_spin->setValue(550.0);
    spectrum_spin->setSuffix(" нм");

    // Параметры устройств, расходующих запас воды или удобрений.
    auto* resource_spin = new QDoubleSpinBox(&dialog);
    resource_spin->setRange(0.0, 1000000000.0);
    resource_spin->setDecimals(2);
    resource_spin->setValue(100.0);

    auto* consumption_spin = new QDoubleSpinBox(&dialog);
    consumption_spin->setRange(0.01, 1000000.0);
    consumption_spin->setDecimals(2);
    consumption_spin->setValue(1.0);

    form->addRow("Тип оборудования:", type_box);
    form->addRow("Название:", name_edit);
    form->addRow("Энергопотребление:", energy_spin);
    form->addRow("Яркость:", brightness_spin);
    form->addRow("Спектр излучения:", spectrum_spin);
    form->addRow("Начальный запас:", resource_spin);
    form->addRow("Расход за операцию:", consumption_spin);

    auto set_field_visible = [form](QWidget* field, bool visible) {
        field->setVisible(visible);
        if (QWidget* label = form->labelForField(field)) {
            label->setVisible(visible);
        }
    };

    auto update_parameter_fields = [form, type_box, set_field_visible,
                                    brightness_spin, spectrum_spin,
                                    resource_spin, consumption_spin]() {
        const QString type = type_box->currentData().toString();
        const bool is_lighting = type == "Lighting";
        const bool is_consumable = type == "Watering_equipment" ||
                                  type == "Fertilizer_equipment";
        set_field_visible(brightness_spin, is_lighting);
        set_field_visible(spectrum_spin, is_lighting);
        set_field_visible(resource_spin, is_consumable);
        set_field_visible(consumption_spin, is_consumable);

        if (type == "Watering_equipment") {
            if (auto* label = qobject_cast<QLabel*>(form->labelForField(resource_spin)))
                label->setText("Запас воды (л):");
            if (auto* label = qobject_cast<QLabel*>(form->labelForField(consumption_spin)))
                label->setText("Расход воды (л):");
        } else if (type == "Fertilizer_equipment") {
            if (auto* label = qobject_cast<QLabel*>(form->labelForField(resource_spin)))
                label->setText("Запас удобрений (кг):");
            if (auto* label = qobject_cast<QLabel*>(form->labelForField(consumption_spin)))
                label->setText("Расход удобрений (кг):");
        }
    };
    connect(type_box, QOverload<int>::of(&QComboBox::currentIndexChanged),
            &dialog, [update_parameter_fields](int) { update_parameter_fields(); });
    update_parameter_fields();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         Qt::Horizontal, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Создать");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);

    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, name_edit]() {
        if (name_edit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Не указано название",
                                 "Введите название оборудования.");
            name_edit->setFocus();
            return;
        }
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    try {
        const QString type = type_box->currentData().toString();
        const std::string name = name_edit->text().trimmed().toUtf8().toStdString();
        const double energy = energy_spin->value();
        Equipment_factory equipment_factory;
        auto new_equipment = equipment_factory.create(type.toUtf8().toStdString(), name, energy,
            brightness_spin->value(), spectrum_spin->value(), resource_spin->value(), consumption_spin->value());

        const QString display_type = type_box->currentText();
        greenhouse_->add_equipment(std::move(new_equipment));
        refresh_equipment_view();
        log(QString("Добавлено оборудование: %1 (%2).").arg(name_edit->text().trimmed(), display_type));
        log_business_action(QString("Добавлено оборудование: %1 (%2)").arg(name_edit->text().trimmed(), display_type), "Администратор");
        if (sys_log_) {
            sys_log_->log("Добавлено оборудование: " + name + " (" + type.toUtf8().toStdString() + ").");
        }

        // Если исходная папка уже выбрана, обновляем equipment.txt сразу.
        // Изменение немедленно фиксируется в активной теплице.
        if (!current_save_folder_.isEmpty()) {
            file_manager_.save_equipment(
                QDir(current_save_folder_).filePath("equipment.txt").toUtf8().toStdString(),
                greenhouse_->get_equipment_collection());
        }
    } catch (const std::exception& e) {
        handle_exception(e, "Добавление оборудования");
    }
}

void MainWindow::on_add_human_clicked() {
    bool current_user_is_admin = false;
    for (const auto& person : humans_) {
        if (person && QString::fromStdString(person->get_full_name()) == current_operator_name_) {
            const auto* op = dynamic_cast<const Operator*>(person.get());
            current_user_is_admin = op && op->get_access_level() >= 5;
            break;
        }
    }
    if (current_operator_name_.isEmpty()) {
        QMessageBox::warning(this, "Требуется вход", "Сначала выполните вход под учётной записью оператора.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Найм нового сотрудника");
    dialog.setMinimumWidth(420);

    auto* form = new QFormLayout(&dialog);
    auto* role_box = new QComboBox(&dialog);
    if (current_user_is_admin) role_box->addItem("Оператор", "Operator");
    role_box->addItem("Агроном", "Agronomist");

    auto* first_name = new QLineEdit(&dialog);
    auto* last_name = new QLineEdit(&dialog);
    auto* middle_name = new QLineEdit(&dialog);
    const QRegularExpression russian_text("^[А-Яа-яЁё0-9 _-]*$");
    first_name->setValidator(new QRegularExpressionValidator(russian_text, first_name));
    last_name->setValidator(new QRegularExpressionValidator(russian_text, last_name));
    middle_name->setValidator(new QRegularExpressionValidator(russian_text, middle_name));
    auto* birth_year = new QSpinBox(&dialog);
    birth_year->setRange(1900, QDate::currentDate().year());
    birth_year->setMinimum(1900);
    birth_year->setToolTip("Допустимый диапазон: с 1900 года по текущий год включительно.");
    birth_year->setValue(1990);
    auto* gender_box = new QComboBox(&dialog);
    gender_box->addItem("Мужской", "M");
    gender_box->addItem("Женский", "F");

    auto* shift_box = new QComboBox(&dialog);
    shift_box->addItem("Дневная", "Day");
    shift_box->addItem("Вечерняя", "Evening");
    shift_box->addItem("Ночная", "Night");
    auto* access_level = new QSpinBox(&dialog);
    access_level->setRange(0, 5);
    access_level->setValue(1);

    auto* start_year = new QSpinBox(&dialog);
    start_year->setRange(1970, QDate::currentDate().year());
    start_year->setValue(QDate::currentDate().year());
    auto* experience = new QSpinBox(&dialog);
    experience->setRange(0, 60);
    experience->setValue(0);
    auto* login_edit = new QLineEdit(&dialog);
    login_edit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[A-Za-z0-9_.-]{3,32}$"), login_edit));
    login_edit->setPlaceholderText("Только латинские буквы и цифры");
    auto* password_edit = new QLineEdit(&dialog);
    password_edit->setEchoMode(QLineEdit::Password);
    auto* confirm_password_edit = new QLineEdit(&dialog);
    confirm_password_edit->setEchoMode(QLineEdit::Password);
    login_edit->setPlaceholderText("Логин оператора");
    password_edit->setPlaceholderText("Не менее 8 символов");
    confirm_password_edit->setPlaceholderText("Повторите пароль");

    form->addRow("Тип сотрудника:", role_box);
    form->addRow("Имя:", first_name);
    form->addRow("Фамилия:", last_name);
    form->addRow("Отчество:", middle_name);
    form->addRow("Год рождения:", birth_year);
    form->addRow("Пол:", gender_box);
    form->addRow("Смена:", shift_box);
    form->addRow("Уровень доступа (0–5):", access_level);
    form->addRow("Год начала работы:", start_year);
    form->addRow("Стаж (лет):", experience);
    form->addRow("Логин:", login_edit);
    form->addRow("Пароль:", password_edit);
    form->addRow("Повтор пароля:", confirm_password_edit);

    auto update_role_fields = [role_box, shift_box, access_level, start_year, experience, login_edit, password_edit, confirm_password_edit]() {
        const bool is_operator = role_box->currentData().toString() == "Operator";
        shift_box->setVisible(is_operator);
        access_level->setVisible(is_operator);
        start_year->setVisible(!is_operator);
        experience->setVisible(!is_operator);
        login_edit->setVisible(is_operator);
        password_edit->setVisible(is_operator);
        confirm_password_edit->setVisible(is_operator);
        // Скрываем и подписи полей, а не только сами виджеты.
        if (auto* layout = qobject_cast<QFormLayout*>(shift_box->parentWidget()->layout())) {
            if (QWidget* label = layout->labelForField(shift_box)) label->setVisible(is_operator);
            if (QWidget* label = layout->labelForField(access_level)) label->setVisible(is_operator);
            if (QWidget* label = layout->labelForField(start_year)) label->setVisible(!is_operator);
            if (QWidget* label = layout->labelForField(experience)) label->setVisible(!is_operator);
            if (QWidget* label = layout->labelForField(login_edit)) label->setVisible(is_operator);
            if (QWidget* label = layout->labelForField(password_edit)) label->setVisible(is_operator);
            if (QWidget* label = layout->labelForField(confirm_password_edit)) label->setVisible(is_operator);
        }
    };
    QObject::connect(role_box, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     &dialog, [update_role_fields](int) { update_role_fields(); });
    update_role_fields();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]() {
        if (first_name->text().trimmed().isEmpty() || last_name->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Не заполнены данные", "Имя и фамилия обязательны.");
            return;
        }
        if (role_box->currentData().toString() == "Operator") {
            if (!QRegularExpression("^[A-Za-z0-9_.-]{3,32}$").match(login_edit->text().trimmed()).hasMatch() || login_edit->text().trimmed().isEmpty() || password_edit->text().size() < 8 || password_edit->text() != confirm_password_edit->text()) {
                QMessageBox::warning(&dialog, "Данные учётной записи", "Укажите логин, пароль не короче 8 символов и повторите пароль без ошибок.");
                return;
            }
        }
        dialog.accept();
    });

    if (dialog.exec() != QDialog::Accepted) return;

    try {
        const std::string first = first_name->text().trimmed().toUtf8().toStdString();
        const std::string last = last_name->text().trimmed().toUtf8().toStdString();
        const std::string middle = middle_name->text().trimmed().toUtf8().toStdString();
        const std::string gender = gender_box->currentData().toString().toUtf8().toStdString();
        const std::size_t birth = static_cast<std::size_t>(birth_year->value());

        Human_factory human_factory;
        std::unique_ptr<Human> new_person;
        if (role_box->currentData().toString() == "Operator") {
            if (!current_user_is_admin) {
                QMessageBox::warning(this, "Недостаточно прав", "Добавлять операторов может только оператор-администратор (уровень доступа 5).");
                return;
            }
            new_person = human_factory.create_operator(first, last, middle, birth, gender,
                shift_box->currentData().toString().toUtf8().toStdString(), access_level->value());
        } else {
            new_person = human_factory.create_agronomist(first, last, middle, birth, gender,
                start_year->value(), experience->value());
        }

        const QString hired_name = QString::fromStdString(new_person->get_full_name());
        const QString hired_role = role_box->currentText();
        if (new_person->get_role() == "Operator") {
            Authorization_manager authorization(QDir(farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
            std::string auth_error;
            if (!authorization.create_account(hired_name.toUtf8().toStdString(), login_edit->text().trimmed().toUtf8().toStdString(), password_edit->text().toUtf8().toStdString(), &auth_error)) {
                QMessageBox::warning(this, "Ошибка учётной записи", QString::fromStdString(auth_error));
                return;
            }
        }
        humans_.push_back(std::move(new_person));

        // Сразу сохраняем список кадров в тот же humans.txt, откуда он был загружен.
        if (!current_save_folder_.isEmpty()) {
            Human_loader::save(farm_humans_path_.toUtf8().toStdString(), humans_);
        }

        log(QString("Нанят новый сотрудник: %1 (%2). Данные сохранены.").arg(hired_name, hired_role));
        log_business_action(QString("Найм сотрудника: %1 (%2)").arg(hired_name, hired_role), "Администратор");
        if (act_log_) act_log_->log_action("Оператор", current_operator_name_.toUtf8().toStdString(),
            "Найм нового сотрудника: " + hired_name.toUtf8().toStdString() + " (" + hired_role.toUtf8().toStdString() + ")");
        if (sys_log_) sys_log_->log("В штат добавлен сотрудник: " + hired_name.toUtf8().toStdString() + " / " + hired_role.toUtf8().toStdString());
        refresh_humans_view();
        save_current_data(false);
    } catch (const std::exception& e) {
        QMessageBox::critical(this, "Ошибка найма", QString("Не удалось создать или сохранить сотрудника: %1").arg(e.what()));
        handle_exception(e, "Найм нового сотрудника");
    }
}

void MainWindow::on_edit_human_clicked(int human_index) {
    bool is_admin = false;
    for (const auto& person : humans_) {
        if (person && QString::fromStdString(person->get_full_name()) == current_operator_name_) {
            const auto* op = dynamic_cast<const Operator*>(person.get());
            is_admin = op && op->get_access_level() >= 5;
            break;
        }
    }
    if (!is_admin) {
        QMessageBox::warning(this, "Недостаточно прав", "Редактировать персонал может только администратор с высшим уровнем доступа (5).");
        return;
    }
    if (human_index < 0 || static_cast<std::size_t>(human_index) >= humans_.size()) return;
    Human* person = humans_[static_cast<std::size_t>(human_index)].get();
    if (!person) return;

    QDialog dialog(this);
    dialog.setWindowTitle("Изменение данных сотрудника");
    auto* form = new QFormLayout(&dialog);
    auto* first = new QLineEdit(QString::fromStdString(person->get_first_name()), &dialog);
    auto* last = new QLineEdit(QString::fromStdString(person->get_last_name()), &dialog);
    auto* middle = new QLineEdit(QString::fromStdString(person->get_middle_name()), &dialog);
    auto* russian_name_validator = new QRegularExpressionValidator(QRegularExpression("^[А-Яа-яЁё\\s-]*$"), &dialog);
    first->setValidator(russian_name_validator); last->setValidator(russian_name_validator); middle->setValidator(russian_name_validator);
    // Имя оператора используется как ключ его учётной записи в auth.txt.
    // Чтобы не потерять связь с логином, переименование оператора здесь запрещено.
    if (dynamic_cast<Operator*>(person)) {
        first->setReadOnly(true); last->setReadOnly(true); middle->setReadOnly(true);
        first->setToolTip("ФИО оператора связано с учётной записью и не переименовывается в этом окне.");
    }
    auto* birth = new QSpinBox(&dialog); birth->setRange(1900, QDate::currentDate().year()); birth->setMinimum(1900); birth->setToolTip("Допустимый диапазон: с 1900 года по текущий год включительно."); birth->setValue(static_cast<int>(person->get_birth_date()));
    auto* gender = new QComboBox(&dialog); gender->addItem("Мужской", "M"); gender->addItem("Женский", "F"); gender->setCurrentIndex(person->get_gender() == "F" ? 1 : 0);
    form->addRow("Имя:", first); form->addRow("Фамилия:", last); form->addRow("Отчество:", middle);
    form->addRow("Год рождения:", birth); form->addRow("Пол:", gender);
    auto* operator_person = dynamic_cast<Operator*>(person);
    auto* agronomist_person = dynamic_cast<Agronomist*>(person);
    QComboBox* shift = nullptr; QSpinBox* access = nullptr; QSpinBox* start_year = nullptr; QSpinBox* experience = nullptr;
    if (operator_person) {
        shift = new QComboBox(&dialog); shift->addItem("Дневная", "Day"); shift->addItem("Вечерняя", "Evening"); shift->addItem("Ночная", "Night");
        const int shift_index = shift->findData(QString::fromStdString(operator_person->get_shift())); if (shift_index >= 0) shift->setCurrentIndex(shift_index);
        access = new QSpinBox(&dialog); access->setRange(0, 5); access->setValue(operator_person->get_access_level());
        form->addRow("Смена:", shift); form->addRow("Уровень доступа (0–5):", access);
    } else if (agronomist_person) {
        start_year = new QSpinBox(&dialog); start_year->setRange(1970, QDate::currentDate().year()); start_year->setValue(agronomist_person->get_start_year());
        experience = new QSpinBox(&dialog); experience->setRange(0, 60); experience->setValue(agronomist_person->get_experience_years());
        form->addRow("Год начала работы:", start_year); form->addRow("Стаж (лет):", experience);
    }
    QLineEdit* account_login = nullptr;
    QLineEdit* account_password = nullptr;
    if (operator_person) {
        account_login = new QLineEdit(&dialog);
        account_password = new QLineEdit(&dialog); account_password->setEchoMode(QLineEdit::Password);
        account_login->setPlaceholderText("Новый логин (латиница)");
        account_password->setPlaceholderText("Новый пароль — от 8 символов");
        account_login->setValidator(new QRegularExpressionValidator(QRegularExpression("^[A-Za-z0-9_.-]{3,32}$"), account_login));
        form->addRow("Новый логин:", account_login);
        form->addRow("Новый пароль:", account_password);
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons); connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    if (first->text().trimmed().isEmpty() || last->text().trimmed().isEmpty()) { QMessageBox::warning(this, "Проверка данных", "Имя и фамилия обязательны."); return; }
    person->set_first_name(first->text().trimmed().toUtf8().toStdString()); person->set_last_name(last->text().trimmed().toUtf8().toStdString());
    person->set_middle_name(middle->text().trimmed().toUtf8().toStdString()); person->set_birth_date(static_cast<std::size_t>(birth->value())); person->set_gender(gender->currentData().toString().toUtf8().toStdString());
    if (operator_person) { operator_person->set_shift(shift->currentData().toString().toUtf8().toStdString()); operator_person->set_access_level(access->value()); }
    if (agronomist_person) { agronomist_person->set_start_year(start_year->value()); agronomist_person->set_experience_years(experience->value()); }
    try {
        Human_loader::save(farm_humans_path_.toUtf8().toStdString(), humans_);
        if (operator_person && account_login && account_password &&
            !account_login->text().trimmed().isEmpty() && !account_password->text().isEmpty()) {
            Authorization_manager authorization(QDir(farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
            std::string auth_error;
            if (!authorization.update_account(person->get_full_name(), account_login->text().trimmed().toUtf8().toStdString(), account_password->text().toUtf8().toStdString(), &auth_error))
                throw std::runtime_error(auth_error);
            log("Логин и пароль оператора обновлены администратором.");
            log_business_action("Обновлены учётные данные оператора", "Администратор");
        }
        refresh_humans_view();
        log("Кадровые данные сотрудника изменены администратором.");
        log_business_action("Изменены кадровые данные сотрудника", "Администратор");
        save_current_data(false);
    } catch (const std::exception& e) { handle_exception(e, "Сохранение кадровых изменений"); }
}

void MainWindow::on_add_schedule_operation_clicked() {
    if (greenhouse_->get_bed_count() == 0) {
        QMessageBox::warning(this, "Нет грядок", "Сначала загрузите или создайте хотя бы одну грядку.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Создание автоматической операции");
    dialog.setMinimumWidth(500);

    auto* form = new QFormLayout(&dialog);
    auto* name_edit = new QLineEdit("Автоматическая операция", &dialog);
    name_edit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[А-Яа-яЁё0-9 _-]*$"), name_edit));

    auto* type_box = new QComboBox(&dialog);
    type_box->addItem("Автополив", "Watering");
    type_box->addItem("Автоудобрение", "Fertilizer");
    type_box->addItem("Автовключение освещения", "LightingOn");
    type_box->addItem("Автовыключение освещения", "LightingOff");
    type_box->addItem("Автовключение вентиляции", "VentilationOn");
    type_box->addItem("Автовыключение вентиляции", "VentilationOff");

    auto* bed_box = new QComboBox(&dialog);
    int selected_bed_index = 0;
    for (std::size_t i = 0; i < greenhouse_->get_bed_count(); ++i) {
        const Bed* bed = greenhouse_->get_bed(i);
        bed_box->addItem(QString("Грядка %1 (рядов: %2)")
                            .arg(static_cast<qulonglong>(i + 1))
                            .arg(bed ? bed->get_numb_row() : 0),
                        static_cast<int>(i));
        if (bed == current_selected_bed_) selected_bed_index = static_cast<int>(i);
    }
    bed_box->setCurrentIndex(selected_bed_index);

    auto* equipment_box = new QComboBox(&dialog);
    auto* first_run_spin = new QDoubleSpinBox(&dialog);
    first_run_spin->setRange(0.0, 1000000.0);
    first_run_spin->setDecimals(2);
    first_run_spin->setValue(0.0);
    first_run_spin->setSuffix(" ч после запуска");
    first_run_spin->setToolTip("Через сколько игровых часов выполнить операцию первый раз.");

    auto* interval_spin = new QDoubleSpinBox(&dialog);
    interval_spin->setRange(0.1, 1000000.0);
    interval_spin->setDecimals(2);
    interval_spin->setValue(24.0);
    interval_spin->setSuffix(" ч");
    interval_spin->setToolTip("Через сколько игровых часов повторять операцию после первого выполнения.");

    auto* priority_spin = new QSpinBox(&dialog);
    priority_spin->setRange(0, 100);
    priority_spin->setValue(1);

    auto* energy_spin = new QDoubleSpinBox(&dialog);
    energy_spin->setRange(0.0, 1000000.0);
    energy_spin->setDecimals(2);
    energy_spin->setValue(5.0);
    energy_spin->setSuffix(" ед.");

    auto* effect_spin = new QDoubleSpinBox(&dialog);
    effect_spin->setRange(0.1, 100.0);
    effect_spin->setDecimals(1);
    effect_spin->setValue(20.0);
    effect_spin->setSuffix(" %");

    form->addRow("Название:", name_edit);
    form->addRow("Тип операции:", type_box);
    form->addRow("Целевая грядка:", bed_box);
    form->addRow("Оборудование:", equipment_box);
    form->addRow("Первый запуск:", first_run_spin);
    form->addRow("Частота повторения:", interval_spin);
    form->addRow("Приоритет (0–100):", priority_spin);
    form->addRow("Затраты энергии:", energy_spin);
    form->addRow("Эффект операции:", effect_spin);

    auto update_equipment_options = [this, type_box, equipment_box, effect_spin, form]() {
        const QString operation_type = type_box->currentData().toString();
        QString required_type;
        QString effect_label;
        if (operation_type == "Watering") {
            required_type = "Watering_equipment";
            effect_label = "Увеличение влажности:";
            effect_spin->setValue(20.0);
            effect_spin->setToolTip("На сколько процентных пунктов увеличить влажность грядки.");
        } else if (operation_type == "Fertilizer") {
            required_type = "Fertilizer_equipment";
            effect_label = "Повышение готовности:";
            effect_spin->setValue(5.0);
            effect_spin->setToolTip("На сколько процентных пунктов повысить готовность грядки.");
        } else if (operation_type == "VentilationOn" || operation_type == "VentilationOff") {
            required_type = "Ventilation_equipment";
            effect_label = "Эффект операции:";
        } else {
            required_type = "Lighting";
            effect_label = "Эффект операции:";
        }
        if (auto* label = qobject_cast<QLabel*>(form->labelForField(effect_spin))) label->setText(effect_label);
        const bool uses_effect = operation_type == "Watering" || operation_type == "Fertilizer";
        effect_spin->setVisible(uses_effect);
        if (QWidget* label = form->labelForField(effect_spin)) label->setVisible(uses_effect);

        equipment_box->clear();
        equipment_box->addItem("Без привязки к устройству", -1);
        for (std::size_t i = 0; i < greenhouse_->get_equipment_count(); ++i) {
            Equipment* equipment = greenhouse_->get_equipment(i);
            if (equipment && QString::fromStdString(equipment->get_type()) == required_type) {
                equipment_box->addItem(
                    QString::fromStdString(equipment->get_name()) +
                    QString(" (%1)").arg(QString::fromStdString(equipment->get_type())),
                    static_cast<int>(i));
            }
        }
    };
    connect(type_box, QOverload<int>::of(&QComboBox::currentIndexChanged),
            &dialog, [update_equipment_options](int) { update_equipment_options(); });
    update_equipment_options();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Создать операцию");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);

    connect(buttons, &QDialogButtonBox::accepted, &dialog,
            [&dialog, name_edit, interval_spin]() {
        if (name_edit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Не указано название", "Введите название операции.");
            name_edit->setFocus();
            return;
        }
        if (interval_spin->value() <= 0.0) {
            QMessageBox::warning(&dialog, "Неверная частота", "Интервал повторения должен быть больше нуля.");
            return;
        }
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) return;

    const QString operation_type = type_box->currentData().toString();
    const int bed_index = bed_box->currentData().toInt();
    Bed* target_bed = (bed_index >= 0) ? greenhouse_->get_bed(static_cast<std::size_t>(bed_index)) : nullptr;
    if (!target_bed) {
        QMessageBox::warning(this, "Грядка не выбрана", "Выберите существующую грядку.");
        return;
    }

    const int equipment_index = equipment_box->currentData().toInt();

    try {
        const QString operation_name = name_edit->text().trimmed();
        const double effect = effect_spin->value();
        const double interval = interval_spin->value();
        const double first_run_delay = first_run_spin->value();
        const double energy_cost = energy_spin->value();
        const int priority = priority_spin->value();
        const QString operation_type_for_log = type_box->currentText();

        const int equipment_index_for_save = equipment_index;
        auto action = build_schedule_action(operation_type, operation_name, bed_index, equipment_index_for_save, effect, energy_cost);

        auto auto_operation = std::make_unique<Auto_operation>(
            operation_name.toUtf8().toStdString(), energy_cost, nullptr, nullptr,
            interval, priority, std::move(action), first_run_delay,
            operation_type.toUtf8().toStdString(), bed_index, equipment_index_for_save, effect);
        schedule_.add_operation(std::move(auto_operation));
        save_schedule_data();

        log_business_action(QString("Создана автоматическая операция «%1»").arg(operation_name), "Администратор");
        log(QString("Создана автооперация '%1': первый запуск через %2 ч, повтор каждые %3 ч.")
                .arg(operation_name).arg(first_run_delay, 0, 'f', 2).arg(interval, 0, 'f', 2));
        if (sys_log_) {
            sys_log_->log("Создана автооперация: " + operation_name.toUtf8().toStdString() +
                          "; тип: " + operation_type_for_log.toUtf8().toStdString() +
                          "; первый запуск через " + std::to_string(first_run_delay) +
                          " ч; интервал " + std::to_string(interval) + " ч.");
        }
        refresh_schedule_view();
    } catch (const std::exception& e) {
        handle_exception(e, "Создание автоматической операции");
    }
}

void MainWindow::on_repair_equipment_clicked() {
    if (equipment_list_widget_->currentRow() < 0) {
        QMessageBox::information(this, "Ремонт", "Выберите оборудование, которое требуется починить.");
        return;
    }
    const auto index = static_cast<std::size_t>(equipment_list_widget_->currentRow());
    if (index >= greenhouse_->get_equipment_count()) return;
    Equipment* equipment = greenhouse_->get_equipment(index);
    if (!equipment->get_is_broken()) {
        QMessageBox::information(this, "Ремонт", "Выбранное оборудование не требует ремонта.");
        return;
    }
    QStringList agronomists;
    for (const auto& person : humans_) {
        if (person && person->get_role() == "Agronomist") agronomists << QString::fromStdString(person->get_full_name());
    }
    if (agronomists.isEmpty()) {
        QMessageBox::warning(this, "Нет агрономов", "Для ремонта необходимо нанять агронома.");
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(equipment->get_repair_in_progress() ? "Добавить ремонтников" : "Назначить ремонт");
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel("Выберите одного или нескольких агрономов. Один сотрудник может ремонтировать несколько единиц оборудования одновременно.", &dialog));
    auto* list = new QListWidget(&dialog);
    for (const QString& name : agronomists) {
        auto* item = new QListWidgetItem(name, list);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        const bool already_assigned = std::find(equipment->get_repair_agronomists().begin(), equipment->get_repair_agronomists().end(), name.toUtf8().toStdString()) != equipment->get_repair_agronomists().end();
        item->setCheckState(already_assigned ? Qt::Checked : Qt::Unchecked);
    }
    layout->addWidget(list);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    QStringList selected;
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->checkState() == Qt::Checked) selected << list->item(i)->text();
    if (selected.isEmpty()) {
        QMessageBox::warning(this, "Не выбраны ремонтники", "Отметьте хотя бы одного агронома.");
        return;
    }
    try {
        std::vector<Equipment*> equipment_items;
        for (std::size_t i = 0; i < greenhouse_->get_equipment_count(); ++i) equipment_items.push_back(greenhouse_->get_equipment(i));
        Equipment_repair_service repair_service;
        for (const QString& name : selected)
            repair_service.start_repair(*equipment, name.toUtf8().toStdString(), equipment_items, 8.0);
        refresh_equipment_view();
        log(QString("К ремонту оборудования «%1» назначены: %2.").arg(QString::fromStdString(equipment->get_name()), selected.join(", ")));
        log_business_action(QString("Начат ремонт оборудования «%1»; ремонтники: %2").arg(QString::fromStdString(equipment->get_name()), selected.join(", ")), "Агроном");
        save_current_data(false);
    } catch (const std::exception& e) { handle_exception(e, "Начало ремонта оборудования"); }
}

void MainWindow::on_toggle_light_clicked() {
    for (std::size_t i = 0; i < greenhouse_->get_equipment_count(); ++i) {
        Equipment* eq = greenhouse_->get_equipment(i);
        if (eq->get_type() == "Lighting") {
            if (eq->get_is_on()) eq->turn_off(); else eq->turn_on();
            refresh_equipment_view();
            log("Свет переключен.");
            log_business_action(QString("Переключено освещение оборудования «%1»: %2").arg(QString::fromStdString(eq->get_name()), eq->get_is_on() ? "ВКЛ" : "ВЫКЛ"));
            save_current_data(false);
            return;
        }
    }
}

void MainWindow::on_load_all_clicked() {
    const QString dir = QFileDialog::getExistingDirectory(
        this, "Выберите папку с исходными данными", current_save_folder_);
    if (dir.isEmpty()) return;

    const QString previous_directory = current_save_folder_;
    const QString previous_operator = current_operator_name_;
    if (!load_source_folder(dir)) return;
    if (!select_operator_dialog(false)) {
        if (!previous_directory.isEmpty()) {
            load_source_folder(previous_directory);
            current_operator_name_ = previous_operator;
            operator_label_->setText("Текущий оператор: " + previous_operator);
        }
        QMessageBox::warning(this, "Оператор не выбран", "Переключение отменено; предыдущая теплица восстановлена.");
        return;
    }
    log("Данные повторно загружены. Оператор: " + current_operator_name_);
    if (sys_log_) sys_log_->log("Повторная загрузка исходных данных: " + dir.toUtf8().toStdString());
}

void MainWindow::on_create_greenhouse_clicked() {
    QDialog details(this);
    details.setWindowTitle("Параметры новой теплицы");
    details.setMinimumWidth(420);
    auto* form = new QFormLayout(&details);
    auto* name_edit = new QLineEdit("Новая теплица", &details);
    auto make_dimension = [&details](double value, double maximum) {
        auto* spin = new QDoubleSpinBox(&details);
        spin->setRange(1.0, maximum);
        spin->setDecimals(1);
        spin->setValue(value);
        spin->setSuffix(" м");
        return spin;
    };
    auto* length_spin = make_dimension(20.0, 10000.0);
    auto* width_spin = make_dimension(10.0, 10000.0);
    auto* height_spin = make_dimension(4.0, 1000.0);
    auto* energy_spin = new QDoubleSpinBox(&details);
    energy_spin->setRange(1.0, 100000000.0);
    energy_spin->setDecimals(1);
    energy_spin->setValue(10000.0);
    energy_spin->setSuffix(" ед.");
    form->addRow("Название:", name_edit);
    form->addRow("Длина:", length_spin);
    form->addRow("Ширина:", width_spin);
    form->addRow("Высота:", height_spin);
    form->addRow("Энергетический лимит:", energy_spin);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &details);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &details, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &details, &QDialog::reject);
    if (details.exec() != QDialog::Accepted) return;
    const QString name = name_edit->text().trimmed();
    if (name.isEmpty() || !QRegularExpression("^[А-Яа-яЁё0-9\\s-]+$").match(name).hasMatch()) {
        QMessageBox::warning(this, "Недопустимое название", "Введите название из русских букв, цифр, пробелов или дефиса.");
        return;
    }
    const QString parent = QFileDialog::getExistingDirectory(this, "Выберите место для новой теплицы", current_save_folder_);
    if (parent.isEmpty()) return;
    const QString dir = QDir(parent).filePath(name);
    if (QFileInfo::exists(dir) || !QDir().mkpath(dir)) {
        QMessageBox::warning(this, "Не удалось создать теплицу", "Каталог уже существует или недоступен."); return;
    }
    const QStringList files = {"beds.txt", "equipment.txt", "progress.txt", "schedule.txt"};
    for (const QString& file_name : files) {
        QFile target(QDir(dir).filePath(file_name));
        if (!target.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
            QMessageBox::warning(this, "Ошибка создания", "Не удалось создать файл: " + file_name); return;
        }
        target.close();
    }
    QFile greenhouse_config(QDir(dir).filePath("greenhouse.txt"));
    if (!greenhouse_config.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        QMessageBox::warning(this, "Ошибка создания", "Не удалось сохранить параметры теплицы.");
        return;
    }
    QTextStream greenhouse_out(&greenhouse_config);
    greenhouse_out << "name=" << name << "\\nlength=" << length_spin->value()
                   << "\\nwidth=" << width_spin->value() << "\\nheight=" << height_spin->value()
                   << "\\nmax_energy=" << energy_spin->value() << "\\n";
    greenhouse_config.close();
    // Кадровые данные и учётные записи хранятся отдельно от каталогов теплиц.
    if (!greenhouse_manager_.add_greenhouse(name.toUtf8().toStdString(), dir.toUtf8().toStdString())) {
        QMessageBox::warning(this, "Ошибка", "Не удалось добавить теплицу в реестр."); return;
    }
    greenhouse_manager_.save_manifest(greenhouse_registry_path_.toUtf8().toStdString());
    log("Создана новая теплица: " + name);
    if (sys_log_) sys_log_->log("Создана теплица: " + dir.toUtf8().toStdString());
    QMessageBox::information(this, "Теплица создана", "Теплица добавлена в реестр хозяйства. Для работы выберите её через кнопку «Выбрать теплицу».");
}

void MainWindow::on_switch_greenhouse_clicked() {
    QDialog dialog(this);
    dialog.setWindowTitle("Каталог теплиц");
    dialog.resize(760, 420);
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel("Выберите теплицу для работы. Удаление убирает её из каталога, но не стирает файлы с диска.", &dialog));
    auto* list = new QListWidget(&dialog);
    layout->addWidget(list);
    auto refresh_list = [this, list]() {
        list->clear();
        const auto& entries_now = greenhouse_manager_.all();
        for (std::size_t i = 0; i < entries_now.size(); ++i) {
            QString label = QString::fromStdString(entries_now[i].name + " — " + entries_now[i].data_directory);
            if (i == greenhouse_manager_.active_index()) label += " (текущая)";
            auto* item = new QListWidgetItem(label, list);
            item->setData(Qt::UserRole, static_cast<qulonglong>(i));
        }
    };
    refresh_list();
    auto* buttons = new QHBoxLayout();
    auto* select_button = new QPushButton("Переключиться", &dialog);
    auto* delete_button = new QPushButton("Удалить из каталога", &dialog);
    auto* close_button = new QPushButton("Закрыть", &dialog);
    buttons->addWidget(select_button);
    buttons->addWidget(delete_button);
    buttons->addStretch();
    buttons->addWidget(close_button);
    layout->addLayout(buttons);

    connect(close_button, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(delete_button, &QPushButton::clicked, &dialog, [this, list, refresh_list]() {
        auto* item = list->currentItem();
        if (!item) {
            QMessageBox::information(this, "Каталог теплиц", "Сначала выберите теплицу.");
            return;
        }
        const auto index = static_cast<std::size_t>(item->data(Qt::UserRole).toULongLong());
        const auto& entries_now = greenhouse_manager_.all();
        if (index >= entries_now.size()) return;
        if (index == greenhouse_manager_.active_index()) {
            QMessageBox::warning(this, "Нельзя удалить текущую теплицу", "Сначала переключитесь на другую теплицу.");
            return;
        }
        const QString name = QString::fromStdString(entries_now[index].name);
        const auto answer = QMessageBox::question(this, "Удалить из каталога",
            "Убрать теплицу «" + name + "» из списка переключения?\nФайлы и папка на диске останутся без изменений.",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) return;
        if (!greenhouse_manager_.remove_greenhouse(index) ||
            !greenhouse_manager_.save_manifest(greenhouse_registry_path_.toUtf8().toStdString())) {
            QMessageBox::warning(this, "Ошибка", "Не удалось обновить каталог теплиц.");
            return;
        }
        if (sys_log_) sys_log_->log("Теплица удалена из каталога: " + name.toUtf8().toStdString());
        log("Теплица удалена из каталога: " + name);
        refresh_list();
    });
    connect(select_button, &QPushButton::clicked, &dialog, [this, list, &dialog]() {
        auto* item = list->currentItem();
        if (!item) {
            QMessageBox::information(this, "Каталог теплиц", "Сначала выберите теплицу.");
            return;
        }
        const auto index = static_cast<std::size_t>(item->data(Qt::UserRole).toULongLong());
        const auto entries_now = greenhouse_manager_.all();
        if (index >= entries_now.size()) return;
        const QString directory = QString::fromStdString(entries_now[index].data_directory);
        if (directory == current_save_folder_) { dialog.accept(); return; }
        const QString previous_directory = current_save_folder_;
        const QString previous_operator = current_operator_name_;
        if (!load_source_folder(directory)) return;
        if (!select_operator_dialog(false)) {
            if (!previous_directory.isEmpty()) {
                load_source_folder(previous_directory);
                current_operator_name_ = previous_operator;
                operator_label_->setText("Текущий оператор: " + previous_operator);
            }
            QMessageBox::information(this, "Переключение отменено", "Возвращены предыдущая теплица и оператор.");
            return;
        }
        greenhouse_manager_.set_active(index);
        greenhouse_manager_.save_manifest(greenhouse_registry_path_.toUtf8().toStdString());
        log("Выполнено переключение на теплицу: " + QString::fromStdString(entries_now[index].name));
        if (sys_log_) sys_log_->log("Выбрана теплица: " + directory.toUtf8().toStdString());
        dialog.accept();
    });
    dialog.exec();
}

void MainWindowCore::save_current_data(bool show_message) {
    if (current_save_folder_.isEmpty() || !greenhouse_) return;
    try {
        file_manager_.save_all(current_save_folder_.toUtf8().toStdString(), *greenhouse_, storage_, time_manager_);
        Human_loader::save(farm_humans_path_.toUtf8().toStdString(), humans_);
        save_farm_shared_state();
        save_schedule_data();
        if (sys_log_) sys_log_->log("Автоматическое сохранение: " + current_save_folder_.toUtf8().toStdString());
        if (show_message) log("Изменения автоматически сохранены.");
    } catch (const std::exception& e) {
        if (sys_log_) sys_log_->log(std::string("ОШИБКА АВТОСОХРАНЕНИЯ: ") + e.what());
        if (bottom_panel_) bottom_panel_->log_message(QString("Ошибка автосохранения: %1").arg(e.what()));
        QMessageBox::warning(this, "Ошибка автосохранения", QString::fromUtf8(e.what()));
    }
}

void MainWindowCore::load_farm_shared_state() {
    QFile file(farm_state_path_);
    if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    QTextStream in(&file);
    QString line;
    double capacity = storage_.get_capacity();
    double total_hours = time_manager_.get_total_hours();
    double speed = time_manager_.get_speed_multiplier();
    QMap<QString, double> items;
    while (!in.atEnd()) {
        line = in.readLine();
        const int pos = line.indexOf('='); if (pos < 0) continue;
        const QString key = line.left(pos).trimmed(); const QString value = line.mid(pos + 1).trimmed();
        bool ok = false; const double number = value.toDouble(&ok); if (!ok) continue;
        if (key == "capacity") capacity = number;
        else if (key == "total_hours") total_hours = number;
        else if (key == "speed") speed = number;
        else if (key.startsWith("item_")) items.insert(key.mid(5), number);
    }
    file.close();
    storage_.clear(); storage_.set_capacity(capacity);
    for (auto it = items.cbegin(); it != items.cend(); ++it) if (it.value() > 0.0) storage_.add(it.key().toUtf8().toStdString(), it.value());
    time_manager_.set_total_hours(total_hours); time_manager_.set_speed_multiplier(speed);
}

void MainWindowCore::save_farm_shared_state() const {
    QFile file(farm_state_path_);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
        throw File_open_exception(farm_state_path_.toUtf8().toStdString(), "writing");
    QTextStream out(&file);
    out << "capacity=" << storage_.get_capacity() << "\n";
    out << "total_hours=" << time_manager_.get_total_hours() << "\n";
    out << "speed=" << time_manager_.get_speed_multiplier() << "\n";
    for (const auto& item : storage_.get_contents()) out << "item_" << QString::fromStdString(item.first) << "=" << item.second << "\n";
}

void MainWindow::on_export_storage_clicked() {
    try {
        QString file = QFileDialog::getSaveFileName(this, "Экспорт", "storage.txt", "Text (*.txt)");
        if (!file.isEmpty()) {
            Storage_loader::save_to_file(file.toUtf8().toStdString(), storage_);
            storage_.clear();
            refresh_storage_view();
            save_current_data(false);
            log("Склад экспортирован. Запасы перенесены в файл, внутриигровой склад очищен.");
            log_business_action("Экспортированы запасы склада; остатки текущего склада очищены", "Оператор");
            if (sys_log_) sys_log_->log("Экспорт склада в файл: " + file.toUtf8().toStdString());
        }
    } catch (const std::exception& e) {
        handle_exception(e, "Экспорт склада");
    }
}

void MainWindowCore::schedule_auto_save() {
    if (current_save_folder_.isEmpty()) return;
    QTimer::singleShot(350, this, [this]() { save_current_data(false); });
}

void MainWindowCore::refresh_all_views() {
    refresh_tree();
    refresh_storage_view();
    refresh_equipment_view();
    refresh_humans_view();
    refresh_schedule_view();
    if (current_selected_bed_) is_bed_light_on_ = current_selected_bed_->get_lighting_on();
    beds_widget_->set_bed(current_selected_bed_, is_bed_light_on_, time_manager_.get_total_hours());
    if (plant_catalog_widget_) {
        if (plant_collect_button_) plant_collect_button_->setEnabled(false);
        if (plant_remove_button_) plant_remove_button_->setEnabled(false);
        const int previous_row = plant_catalog_widget_->currentRow();
        plant_catalog_widget_->clear();
        if (greenhouse_) {
            for (std::size_t bi = 0; bi < greenhouse_->get_bed_count(); ++bi) {
                const Bed* bed = greenhouse_->get_bed(bi);
                for (std::size_t pi = 0; bed && pi < bed->get_plant_count(); ++pi) {
                    const Plant* plant = bed->get_plant(pi);
                    if (!plant) continue;
                    QString state = plant->get_is_dead() ? "сгнило" :
                        (plant->get_is_mature() ? "готово" : "растёт");
                    auto* item = new QListWidgetItem(QString("Грядка %1 — %2 (%3)")
                        .arg(bi + 1).arg(QString::fromStdString(plant->get_type()), state), plant_catalog_widget_);
                    item->setData(Qt::UserRole, static_cast<int>(bi));
                    item->setData(Qt::UserRole + 1, static_cast<int>(pi));
                }
            }
        }
        if (plant_catalog_widget_->count() > 0)
            plant_catalog_widget_->setCurrentRow(std::clamp(previous_row, 0, plant_catalog_widget_->count() - 1));
        else {
            if (plant_details_label_) plant_details_label_->setText("<h2>Карточка растения</h2><p>В теплице пока нет растений.</p>");
            if (plant_visual_label_) { plant_visual_label_->setPixmap(QPixmap()); plant_visual_label_->setText("Нет растений"); }
            if (plant_collect_button_) plant_collect_button_->setEnabled(false);
            if (plant_remove_button_) plant_remove_button_->setEnabled(false);
        }
    }
    if (environment_indicators_) {
        const Bed* b = current_selected_bed_;
        environment_indicators_->set_values(b ? (b->get_lighting_on() ? b->get_light_intensity() : 0.0) : 0.0,
            b ? b->get_moisture() : 0.0, b ? b->get_soil_ph() : 0.0,
            b ? b->get_co2_level() : 0.0, b ? b->get_readiness() : 0.0);
    }
    schedule_auto_save();
}

void MainWindowCore::refresh_tree() {
    tree_widget_->clear();
    auto* root = new QTreeWidgetItem(tree_widget_);
    root->setText(0, "Теплица — нажмите, чтобы раскрыть список грядок");
    root->setData(0, Qt::UserRole + 10, QString("greenhouse"));
    for (std::size_t i = 0; i < greenhouse_->get_bed_count(); ++i) {
        auto* bed_item = new QTreeWidgetItem(root);
        Bed* bed = greenhouse_->get_bed(i);
        QMap<QString, int> crop_counts;
        for (std::size_t j = 0; j < bed->get_plant_count(); ++j) {
            const Plant* plant = bed->get_plant(j);
            if (plant) ++crop_counts[QString::fromStdString(plant->get_type())];
        }
        bed_item->setText(0, QString("Грядка %1 — %2 растений").arg(i + 1).arg(bed->get_plant_count()));
        bed_item->setData(0, Qt::UserRole, static_cast<int>(i));
        bed_item->setData(0, Qt::UserRole + 10, QString("bed"));
        for (auto it = crop_counts.cbegin(); it != crop_counts.cend(); ++it) {
            auto* p_item = new QTreeWidgetItem(bed_item);
            p_item->setText(0, QString("%1 — %2 шт.").arg(it.key()).arg(it.value()));
        }
    }
    tree_widget_->expandItem(root);
}

void MainWindowCore::refresh_storage_view() {
    storage_list_widget_->clear();
    storage_capacity_label_->setText(QString("Склад: %1 / %2 кг")
        .arg(storage_.get_current_load()).arg(storage_.get_capacity()));
    for (const auto& [crop, amount] : storage_.get_contents()) { // structured binding
        storage_list_widget_->addItem(QString("%1: %2 кг")
            .arg(QString::fromStdString(crop)).arg(amount));
    }
}

void MainWindowCore::refresh_equipment_view() {
    equipment_list_widget_->clear();
    for (std::size_t i = 0; i < greenhouse_->get_equipment_count(); ++i) {
        Equipment* eq = greenhouse_->get_equipment(i);
        const bool repairing = eq->get_repair_in_progress();
        const bool broken = eq->get_is_broken();
        QString repairer_names;
        for (const auto& repairer : eq->get_repair_agronomists()) {
            if (!repairer_names.isEmpty()) repairer_names += ", ";
            repairer_names += QString::fromStdString(repairer);
        }
        QString status = repairing
            ? QString("РЕМОНТ: %1, осталось %2 ч")
                  .arg(repairer_names.isEmpty() ? QString("исполнители не указаны") : repairer_names)
                  .arg(eq->get_repair_hours_left(), 0, 'f', 1)
            : (broken ? "СЛОМАНО — требуется ремонт" : (eq->get_is_on() ? "ВКЛ" : "ВЫКЛ"));
        QString type_name = QString::fromStdString(eq->get_type());
        if (type_name == "Lighting") type_name = "Осветительная лампа";
        else if (type_name == "Light_sensor") type_name = "Датчик освещённости";
        else if (type_name == "CO2_sensor") type_name = "Датчик CO2";
        else if (type_name == "Watering_equipment") type_name = "Система полива";
        else if (type_name == "Fertilizer_equipment") type_name = "Система удобрений";
        QString sensor_text;
        if (auto* sensor = dynamic_cast<Light_sensor*>(eq))
            sensor_text = QString(" | Измерено: %1% ").arg(sensor->get_last_value(), 0, 'f', 1);
        else if (auto* co2_sensor = dynamic_cast<CO2_sensor*>(eq))
            sensor_text = QString(" | Измерено: %1 ppm").arg(co2_sensor->get_last_value(), 0, 'f', 0);
        QString row_text = QString("%1 (%2) | Износ: %3% | %4%5")
            .arg(QString::fromStdString(eq->get_name())).arg(type_name)
            .arg(eq->get_wear_level()).arg(status).arg(sensor_text);
        if (repairing) {
            row_text += QString("\nРемонтники: %1").arg(repairer_names);
        }
        auto* item = new QListWidgetItem(row_text, equipment_list_widget_);
        item->setSizeHint(QSize(item->sizeHint().width(), broken ? 66 : 38));
        if (broken && !repairing) {
            item->setBackground(QColor("#ffd6d6"));
            item->setForeground(QColor("#8b0000"));
            QFont font = item->font(); font.setBold(true); item->setFont(font);
            item->setToolTip("Оборудование сломано. Выберите его и нажмите «Начать ремонт выбранного».");
        } else if (repairing) {
            item->setBackground(QColor("#fff1c2"));
            item->setForeground(QColor("#684900"));
            item->setToolTip("Агроном находится рядом с оборудованием и выполняет ремонт.");
        } else {
            item->setBackground(QColor("#e8f5e9"));
        }
        if (broken) {
            auto* row = new QWidget(equipment_list_widget_);
            auto* row_layout = new QHBoxLayout(row);
            row_layout->setContentsMargins(6, 2, 6, 2);
            auto* text_label = new QLabel(row_text, row);
            text_label->setWordWrap(true);
            text_label->setFont(QFont("Segoe UI", 10, QFont::DemiBold));
            text_label->setStyleSheet("color: #6b1010; background: transparent;");
            text_label->setMinimumHeight(28);
            auto* repair_button = new QPushButton(repairing ? "Добавить ремонтника" : "Починить", row);
            repair_button->setObjectName("repair_equipment_row_button");
            row_layout->addWidget(text_label, 1);
            row_layout->addWidget(repair_button);
            equipment_list_widget_->setItemWidget(item, row);
            connect(repair_button, &QPushButton::clicked, this, [this, i]() {
                equipment_list_widget_->setCurrentRow(static_cast<int>(i));
                QMetaObject::invokeMethod(this, "on_repair_equipment_clicked", Qt::DirectConnection);
            });
        }
    }
    schedule_auto_save();
}

void MainWindowCore::refresh_humans_view() {
    humans_list_widget_->clear();
    for (std::size_t i = 0; i < humans_.size(); ++i) {
        Human* h = humans_[i].get();
        if (!h) continue;
        const QString role = h->get_role() == "Operator" ? "Оператор" : "Агроном";
        const QString gender = h->get_gender() == "M" ? "мужской" : "женский";
        const QString label_text = QString("%1 (%2) | Пол: %3")
            .arg(QString::fromStdString(h->get_full_name())).arg(role).arg(gender);
        auto* item = new QListWidgetItem(humans_list_widget_);
        item->setSizeHint(QSize(260, 42));
        auto* row = new QWidget(humans_list_widget_);
        auto* layout = new QHBoxLayout(row);
        layout->setContentsMargins(6, 2, 6, 2);
        auto* label = new QLabel(label_text, row);
        auto* edit_button = new QPushButton("Изменить", row);
        layout->addWidget(label, 1);
        layout->addWidget(edit_button);
        humans_list_widget_->setItemWidget(item, row);
        connect(edit_button, &QPushButton::clicked, this, [this, i]() {
            QMetaObject::invokeMethod(this, "on_edit_human_clicked", Qt::DirectConnection,
                                      Q_ARG(int, static_cast<int>(i)));
        });
    }
}

void MainWindowCore::refresh_schedule_view() {
    if (!schedule_table_widget_) return;
    schedule_table_widget_->setRowCount(static_cast<int>(schedule_.get_operation_count()));
    for (std::size_t i = 0; i < schedule_.get_operation_count(); ++i) {
        auto* auto_op = dynamic_cast<Auto_operation*>(schedule_.get_operation(i));
        if (!auto_op) continue;
        const int bed_index = auto_op->get_bed_index();
        const int equipment_index = auto_op->get_equipment_index();
        const QString bed_text = bed_index >= 0 ? QString("Грядка %1").arg(bed_index + 1) : "—";
        QString equipment_text = "Без привязки";
        if (equipment_index >= 0 && static_cast<std::size_t>(equipment_index) < greenhouse_->get_equipment_count())
            equipment_text = QString::fromStdString(greenhouse_->get_equipment(static_cast<std::size_t>(equipment_index))->get_name());
        QString type = QString::fromStdString(auto_op->get_operation_type());
        if (type == "Watering") type = "Автополив";
        else if (type == "Fertilizer") type = "Автоудобрение";
        else if (type == "LightingOn") type = "Включение света";
        else if (type == "LightingOff") type = "Выключение света";
        else if (type == "VentilationOn") type = "Включение вентиляции";
        else if (type == "VentilationOff") type = "Выключение вентиляции";
        const QString status = auto_op->is_first_execution_pending() ? "Ожидает первого запуска" : "Повторяется";
        const QString values[] = {QString::fromStdString(auto_op->get_name()), type, bed_text, equipment_text,
            QString::number(auto_op->get_first_run_delay(), 'f', 2), QString::number(auto_op->get_interval(), 'f', 2),
            QString::number(auto_op->get_priority_level()), status};
        for (int col = 0; col < 8; ++col) schedule_table_widget_->setItem(static_cast<int>(i), col, new QTableWidgetItem(values[col]));
    }
}

void MainWindow::on_tree_item_clicked(QTreeWidgetItem *item, int column) {
    Q_UNUSED(column);
    if (!item || !greenhouse_) return;
    const QString kind = item->data(0, Qt::UserRole + 10).toString();
    if (kind == "greenhouse") {
        item->setExpanded(!item->isExpanded());
        if (greenhouse_->get_bed_count() > 0) {
            current_selected_bed_ = greenhouse_->get_bed(0);
            is_bed_light_on_ = current_selected_bed_->get_lighting_on();
            beds_widget_->set_bed(current_selected_bed_, is_bed_light_on_, time_manager_.get_total_hours());
            tab_widget_->setCurrentWidget(beds_widget_);
        }
        return;
    }
    const int bed_index = item->data(0, Qt::UserRole).toInt();
    if (bed_index < 0 || static_cast<std::size_t>(bed_index) >= greenhouse_->get_bed_count()) return;
    current_selected_bed_ = greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
    is_bed_light_on_ = current_selected_bed_->get_lighting_on();
    beds_widget_->set_bed(current_selected_bed_, is_bed_light_on_, time_manager_.get_total_hours());
    tab_widget_->setCurrentWidget(beds_widget_);
    if (kind == "plant") {
        const int plant_index = item->data(0, Qt::UserRole + 1).toInt();
        if (plant_index < 0 || static_cast<std::size_t>(plant_index) >= current_selected_bed_->get_plant_count()) return;
        const Plant* plant = current_selected_bed_->get_plant(static_cast<std::size_t>(plant_index));
        if (!plant) return;
        QMessageBox::information(this, "Вид и характеристики растения",
            QString("Вид: %1\nСтадия: %2\nЗдоровье: %3%\nВысота: %4 м\nПлощадь: %5 м²\nПотребность в воде: %6\nТемпература: %7 °C\nВлажность: %8%\nОсвещённость: %9%\npH: %10\nCO₂: %11 ppm")
                .arg(QString::fromStdString(plant->get_type()))
                .arg(QString::fromStdString(growth_stage_to_string(plant->get_stage())))
                .arg(plant->get_current_health(), 0, 'f', 1).arg(plant->get_height(), 0, 'f', 2)
                .arg(plant->get_occupied_area(), 0, 'f', 2).arg(plant->get_water_requirement(), 0, 'f', 2)
                .arg(plant->get_optimal_temperature(), 0, 'f', 1).arg(plant->get_optimal_humidity(), 0, 'f', 1)
                .arg(plant->get_optimal_light_intensity(), 0, 'f', 1).arg(plant->get_optimal_ph(), 0, 'f', 1)
                .arg(plant->get_optimal_co2(), 0, 'f', 0));
    }
}

void MainWindow::on_plant_context_action(int plant_index, const QString& action) {
    if (!current_selected_bed_ || plant_index < 0 || static_cast<std::size_t>(plant_index) >= current_selected_bed_->get_plant_count()) return;
    Plant* plant = current_selected_bed_->get_plant(static_cast<std::size_t>(plant_index));
    if (!plant) return;
    if (action == "requirements") {
        QDialog dialog(this);
        dialog.setWindowTitle("Требования отдельного растения");
        auto* form = new QFormLayout(&dialog);
        auto* temperature = new QDoubleSpinBox(&dialog);
        temperature->setRange(-20.0, 80.0); temperature->setDecimals(1); temperature->setValue(plant->get_optimal_temperature());
        auto* humidity = new QDoubleSpinBox(&dialog);
        humidity->setRange(0.0, 100.0); humidity->setDecimals(1); humidity->setValue(plant->get_optimal_humidity());
        auto* light = new QDoubleSpinBox(&dialog);
        light->setRange(0.0, 100.0); light->setDecimals(1); light->setValue(plant->get_optimal_light_intensity());
        auto* ph = new QDoubleSpinBox(&dialog);
        ph->setRange(0.0, 14.0); ph->setDecimals(1); ph->setValue(plant->get_optimal_ph());
        auto* co2 = new QDoubleSpinBox(&dialog);
        co2->setRange(0.0, 10000.0); co2->setDecimals(0); co2->setValue(plant->get_optimal_co2());
        form->addRow("Оптимальная температура (°C):", temperature);
        form->addRow("Оптимальная влажность (%):", humidity);
        form->addRow("Оптимальная освещённость (%):", light);
        form->addRow("Оптимальный pH:", ph);
        form->addRow("Оптимальный CO₂ (ppm):", co2);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() == QDialog::Accepted) {
            plant->set_optimal_temperature(temperature->value());
            plant->set_optimal_humidity(humidity->value());
            plant->set_optimal_light_intensity(light->value());
            plant->set_optimal_ph(ph->value());
            plant->set_optimal_co2(co2->value());
            refresh_all_views();
            save_current_data(false);
        }
        return;
    }
    if (action == "info") {
        QMessageBox::information(this, "Характеристики растения",
            QString("Культура: %1\nСтадия: %2\nЗдоровье: %3%\nВысота: %4 м\nПлощадь: %5 м²\nВода: %6")
                .arg(QString::fromStdString(plant->get_type()))
                .arg(QString::fromStdString(growth_stage_to_string(plant->get_stage())))
                .arg(plant->get_current_health(), 0, 'f', 1).arg(plant->get_height(), 0, 'f', 2)
                .arg(plant->get_occupied_area(), 0, 'f', 2).arg(plant->get_water_requirement(), 0, 'f', 2));
        return;
    }
    if (action == "remove_rotten") {
        if (!plant->get_is_dead()) { QMessageBox::information(this, "Удаление сгнившего растения", "Это растение ещё не погибло."); return; }
        const QString plant_type = QString::fromStdString(plant->get_type());
        current_selected_bed_->remove_plant(static_cast<std::size_t>(plant_index));
        log("Сгнившее растение удалено с грядки.");
        log_business_action("Удалено сгнившее растение «" + plant_type + "»");
        refresh_all_views();
        return;
    }
    if (current_selected_bed_->get_agronomist_name().empty()) {
        QMessageBox::warning(this, "Не назначен агроном", "Назначьте агронома этой грядке."); return;
    }
    if (is_agronomist_repairing(current_selected_bed_->get_agronomist_name())) {
        QMessageBox::warning(this, "Агроном занят", "Ответственный агроном занят ремонтом оборудования."); return;
    }
    try {
        if (action == "water") {
            Bed_care_service{}.water_plant(*current_selected_bed_, *plant, 10.0);
            log("Агроном " + QString::fromStdString(current_selected_bed_->get_agronomist_name()) + " полил растение.");
            log_business_action("Полив отдельного растения «" + QString::fromStdString(plant->get_type()) + "»", "Агроном");
        } else if (action == "fertilize") {
            Bed_care_service{}.fertilize_plant(*current_selected_bed_, *plant, 10.0, 5.0);
            log("Растение удобрено ответственным агрономом.");
            log_business_action("Удобрение отдельного растения «" + QString::fromStdString(plant->get_type()) + "»", "Агроном");
        } else if (action == "collect") {
            if (!plant->get_is_mature()) { QMessageBox::information(this, "Сбор урожая", "Растение ещё не созрело."); return; }
            const QString plant_type = QString::fromStdString(plant->get_type());
            Bed_care_service{}.collect_plant(*current_selected_bed_, static_cast<std::size_t>(plant_index), storage_, 1.5,
                [](Plant*) {});
            log("Растение собрано и отправлено на склад.");
            log_business_action("Сбор отдельного растения «" + plant_type + "»", "Агроном");
        }
        refresh_all_views();
    } catch (const std::exception& e) { handle_exception(e, "Операция с растением"); }
}

std::function<void()> MainWindowCore::build_schedule_action(const QString& type, const QString& name,
        int bed_index, int equipment_index, double effect, double energy_cost) {
    return [this, type, name, bed_index, equipment_index, effect, energy_cost]() {
        Equipment* equipment = nullptr;
        try {
            if (bed_index < 0 || static_cast<std::size_t>(bed_index) >= greenhouse_->get_bed_count())
                throw std::runtime_error("Целевая грядка больше не существует.");
            Bed* target_bed = greenhouse_->get_bed(static_cast<std::size_t>(bed_index));
            if (equipment_index >= 0 && static_cast<std::size_t>(equipment_index) < greenhouse_->get_equipment_count())
                equipment = greenhouse_->get_equipment(static_cast<std::size_t>(equipment_index));
            if (type == "Watering" && (!std::isfinite(effect) || effect < 0.0 ||
                target_bed->get_moisture() >= 100.0 || effect > 100.0 - target_bed->get_moisture()))
                throw std::runtime_error("Полив недоступен: операция превысит допустимую влажность 100% либо задан некорректный объём воды.");
            greenhouse_->consume_energy(energy_cost);
            if (type == "Watering") {
                if (equipment) {
                    auto* watering = dynamic_cast<Watering_equipment*>(equipment);
                    if (!watering) throw std::runtime_error("Оборудование не является системой полива.");
                    watering->turn_on(); watering->water(watering->get_resource_consumption());
                }
                target_bed->set_moisture(target_bed->get_moisture() + effect);
            } else if (type == "Fertilizer") {
                if (equipment) {
                    auto* fertilizer = dynamic_cast<Fertilizer_equipment*>(equipment);
                    if (!fertilizer) throw std::runtime_error("Оборудование не является системой удобрения.");
                    fertilizer->turn_on(); fertilizer->fertilize(fertilizer->get_resource_consumption());
                }
                target_bed->set_readiness(std::min(100.0, target_bed->get_readiness() + effect));
            } else if (type == "VentilationOn" || type == "VentilationOff") {
                if (!equipment) throw std::runtime_error("Для автооперации вентиляции выберите вентиляционную установку.");
                auto* ventilation = dynamic_cast<Ventilation_equipment*>(equipment);
                if (!ventilation) throw std::runtime_error("Выбрано несовместимое оборудование для вентиляции.");
                if (type == "VentilationOn") ventilation->turn_on(); else ventilation->turn_off();
            } else {
                const bool turn_on = type == "LightingOn";
                if (equipment) {
                    auto* lighting = dynamic_cast<Lighting*>(equipment);
                    if (!lighting) throw std::runtime_error("Оборудование не является осветительной лампой.");
                    if (turn_on) lighting->turn_on(); else lighting->turn_off();
                }
                target_bed->set_lighting_on(turn_on);
                if (current_selected_bed_ == target_bed) is_bed_light_on_ = turn_on;
            }
            log(QString("Автооперация '%1' выполнена.").arg(name));
            if (act_log_) act_log_->log_action("Автоматизация", current_operator_name_.toUtf8().toStdString(), "Выполнена операция: " + name.toUtf8().toStdString());
            refresh_equipment_view(); refresh_all_views();
        } catch (const std::exception& e) {
            if (equipment) equipment->set_is_on(false);
            log(QString("Не удалось выполнить автооперацию '%1': %2").arg(name, QString::fromUtf8(e.what())));
        }
    };
}

void MainWindowCore::save_schedule_data() const {
    if (current_save_folder_.isEmpty()) return;
    std::ofstream out(std::filesystem::u8path(QDir(current_save_folder_).filePath("schedule.txt").toUtf8().toStdString()), std::ios::trunc);
    if (!out) return;
    out << "GREENHOUSE_SCHEDULE_V1\n";
    for (std::size_t i = 0; i < schedule_.get_operation_count(); ++i) {
        const auto* op = dynamic_cast<const Auto_operation*>(schedule_.get_operation(i));
        if (!op) continue;
        out << "[OPERATION]\n"
            << "name=" << op->get_name() << "\n"
            << "type=" << op->get_operation_type() << "\n"
            << "bed=" << op->get_bed_index() << "\n"
            << "equipment=" << op->get_equipment_index() << "\n"
            << "effect=" << op->get_effect() << "\n"
            << "energy=" << op->get_energy_cost() << "\n"
            << "interval=" << op->get_interval() << "\n"
            << "first=" << op->get_first_run_delay() << "\n"
            << "priority=" << op->get_priority_level() << "\n"
            << "elapsed=" << op->get_elapsed_time() << "\n"
            << "pending=" << (op->is_first_execution_pending() ? 1 : 0) << "\n"
            << "[/OPERATION]\n";
    }
}

void MainWindowCore::load_schedule_data() {
    schedule_.clear_operations();
    if (current_save_folder_.isEmpty()) return;
    std::ifstream in(std::filesystem::u8path(QDir(current_save_folder_).filePath("schedule.txt").toUtf8().toStdString()));
    if (!in) return;
    std::string line, name, type;
    int bed = -1, equipment = -1, priority = 0, pending = 1;
    double effect = 0.0, energy = 0.0, interval = 24.0, first = 0.0, elapsed = 0.0;
    auto reset = [&]() { name.clear(); type.clear(); bed = -1; equipment = -1; priority = 0; pending = 1; effect = energy = elapsed = first = 0.0; interval = 24.0; };
    while (std::getline(in, line)) {
        if (line == "[OPERATION]") { reset(); continue; }
        if (line == "[/OPERATION]") {
            if (!name.empty() && bed >= 0 && static_cast<std::size_t>(bed) < greenhouse_->get_bed_count()) {
                auto action = build_schedule_action(QString::fromStdString(type), QString::fromStdString(name), bed, equipment, effect, energy);
                auto op = std::make_unique<Auto_operation>(name, energy, nullptr, nullptr, interval, priority,
                    std::move(action), first, type, bed, equipment, effect);
                op->restore_timer_state(elapsed, pending != 0);
                schedule_.add_operation(std::move(op));
            }
            continue;
        }
        const auto pos = line.find('='); if (pos == std::string::npos) continue;
        const auto key = line.substr(0, pos), value = line.substr(pos + 1);
        try {
            if (key == "name") name = value; else if (key == "type") type = value;
            else if (key == "bed") bed = std::stoi(value); else if (key == "equipment") equipment = std::stoi(value);
            else if (key == "effect") effect = std::stod(value); else if (key == "energy") energy = std::stod(value);
            else if (key == "interval") interval = std::stod(value); else if (key == "first") first = std::stod(value);
            else if (key == "priority") priority = std::stoi(value); else if (key == "elapsed") elapsed = std::stod(value);
            else if (key == "pending") pending = std::stoi(value);
        } catch (const std::invalid_argument& error) {
            qWarning() << "Пропущено повреждённое поле операции:" << key.c_str() << error.what();
        } catch (const std::out_of_range& error) {
            qWarning() << "Значение поля операции вне диапазона:" << key.c_str() << error.what();
        }
    }
    refresh_schedule_view();
}

void MainWindowCore::refresh_weather_visual() {
    if (!weather_visual_label_ || !current_weather_) return;
    const QString name = QString::fromStdString(current_weather_->get_name()).toLower();
    QString key = "clear";
    if (name.contains("rain") || name.contains("дожд")) key = "rain";
    else if (name.contains("storm") || name.contains("гроз")) key = "storm";
    else if (name.contains("snow") || name.contains("снег")) key = "snow";
    QString path = Weather_visual_loader::image_path(QDir(current_save_folder_).filePath("visuals"), key);
    if (path.isEmpty()) path = Weather_visual_loader::image_path(QCoreApplication::applicationDirPath() + "/visuals", key);
    QPixmap pixmap(path);
    if (!pixmap.isNull()) {
        weather_visual_label_->setPixmap(pixmap.scaled(150, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        weather_visual_label_->setToolTip(QString("Погода: %1").arg(QString::fromStdString(current_weather_->get_name())));
    } else {
        weather_visual_label_->setPixmap(QPixmap());
        weather_visual_label_->setText(QString("Погода: %1\n(изображение %2.jpg не найдено)")
            .arg(QString::fromStdString(current_weather_->get_name()), key));
    }
}

void MainWindowCore::handle_exception(const std::exception& e, const QString& action_name) {
    const bool invalid_argument = dynamic_cast<const std::invalid_argument*>(&e) != nullptr;
    QMessageBox::warning(this, invalid_argument ? "Недопустимый тип аргумента" : "Ошибка операции",
        QString("Действие: %1\nПричина: %2\n\nТекущие данные не сброшены. Вы можете исправить ввод и повторить действие.")
        .arg(action_name).arg(QString::fromUtf8(e.what())));
    log(QString("ОШИБКА: %1").arg(e.what()));
    if (sys_log_) sys_log_->log("ИСКЛЮЧЕНИЕ: " + std::string(e.what()) + " (при " + action_name.toUtf8().toStdString() + ")");
    refresh_all_views();
}

void MainWindowCore::log(const QString& message) {
    if (bottom_panel_) bottom_panel_->log_message(message);
    // Изменения, сопровождаемые пользовательским событием, сразу фиксируются на диске.
    // Периодический таймер и closeEvent служат дополнительной страховкой.
    if (!current_save_folder_.isEmpty()) save_current_data(false);
}

void MainWindowCore::log_business_action(const QString& action, const QString& role) {
    if (!act_log_) return;
    const QString actor_role = role.isEmpty() ? QStringLiteral("Оператор") : role;
    const QString actor_name = current_operator_name_.isEmpty()
        ? QStringLiteral("Не указан") : current_operator_name_;
    act_log_->log_action(actor_role.toUtf8().toStdString(),
                         actor_name.toUtf8().toStdString(),
                         action.toUtf8().toStdString());
}
