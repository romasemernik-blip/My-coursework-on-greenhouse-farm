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
#include <utility>

namespace {
bool validate_source_folder(QWidget* parent, const QString& directory) {
    const QStringList required_files = {"beds.txt", "equipment.txt", "progress.txt"};
    QStringList missing;
    for (const QString& name : required_files) {
        const QFileInfo info(QDir(directory).filePath(name));
        if (!info.exists() || !info.isFile() || !info.isReadable()) missing << name;
    }
    if (missing.isEmpty()) return true;
    QMessageBox::warning(parent, "Неполный набор исходных данных",
        "В выбранной папке отсутствуют или недоступны файлы:\n- " + missing.join("\n- ") +
        "\n\nНужны beds.txt, equipment.txt и progress.txt. Отдельный обязательный файл people/humans.txt должен быть доступен при каждом запуске.");
    return false;
}

bool ensure_shared_human_file(QWidget* parent, const MainWindowState& state,
                              const QString& directory) {
    if (QFileInfo::exists(state.paths.farm_humans_path_)) return true;
    if (const QString source = QFileDialog::getOpenFileName(parent,
            "Выберите файл общего персонала", QDir(directory).absolutePath(), "Файлы сотрудников (*.txt)");
        !source.isEmpty() && QFile::copy(source, state.paths.farm_humans_path_)) return true;
    QMessageBox::warning(parent, "Нет обязательного файла персонала",
        "Для запуска обязательно нужен отдельный файл humans.txt. Выберите актуальный файл сотрудников из папки people.");
    return false;
}

void activate_greenhouse_directory(MainWindowState& state, const QString& directory) {
    const std::string path = directory.toUtf8().toStdString();
    if (!state.model.greenhouse_manager_.contains_directory(path)) {
        const QString default_name = QFileInfo(directory).fileName().isEmpty()
            ? QString("Теплица") : QFileInfo(directory).fileName();
        state.model.greenhouse_manager_.add_greenhouse(default_name.toUtf8().toStdString(), path);
    }
    const auto& entries = state.model.greenhouse_manager_.all();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (entries[index].data_directory == path) {
            state.model.greenhouse_manager_.set_active(index);
            break;
        }
    }
    state.model.greenhouse_ = &state.model.greenhouse_manager_.active_model();
    state.model.schedule_.clear_operations();
    state.model.greenhouse_->clear_beds();
    state.model.greenhouse_->clear_equipment();
    state.model.storage_.clear();
    state.model.humans_.clear();
    state.model.current_selected_bed_ = nullptr;
    state.model.current_operator_name_.clear();
}

void load_greenhouse_configuration(Greenhouse& greenhouse, const QString& directory) {
    greenhouse.set_name(QFileInfo(directory).fileName().toUtf8().toStdString());
    greenhouse.set_length(20.0);
    greenhouse.set_width(10.0);
    greenhouse.set_height(4.0);
    greenhouse.set_max_energy(10000.0);
    greenhouse.set_current_energy(10000.0);

    QFile config(QDir(directory).filePath("greenhouse.txt"));
    if (!config.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    QTextStream input(&config);
    while (!input.atEnd()) {
        const QString line = input.readLine().trimmed();
        const int separator = line.indexOf('=');
        if (separator <= 0) continue;
        const QString key = line.left(separator).trimmed();
        bool ok = false;
        const double value = line.mid(separator + 1).trimmed().toDouble(&ok);
        if (!ok || value <= 0.0) continue;
        if (key == "length") greenhouse.set_length(value);
        else if (key == "width") greenhouse.set_width(value);
        else if (key == "height") greenhouse.set_height(value);
        else if (key == "max_energy") {
            greenhouse.set_max_energy(value);
            greenhouse.set_current_energy(value);
        }
    }
}

void restore_legacy_plant_visuals(MainWindowState& state) {
    Greenhouse* greenhouse = state.model.greenhouse_;
    const auto& types = state.model.file_manager_.get_plant_types();
    for (std::size_t bed_index = 0; bed_index < greenhouse->get_bed_count(); ++bed_index) {
        Bed* bed = greenhouse->get_bed(bed_index);
        if (bed == nullptr) continue;
        for (std::size_t plant_index = 0; plant_index < bed->get_plant_count(); ++plant_index) {
            Plant* plant = bed->get_plant(plant_index);
            if (plant == nullptr || !plant->get_visual_id().empty()) continue;
            const QString stored_type = QString::fromStdString(plant->get_type());
            for (const auto& type_data : types) {
                const QString visual_id = QString::fromStdString(type_data.get_visual_id());
                if (const bool matches = type_data.get_type_name() == plant->get_type() ||
                        visual_id.compare(stored_type, Qt::CaseInsensitive) == 0;
                    !matches) continue;
                plant->set_visual_id(type_data.get_visual_id());
                plant->set_optimal_light_intensity(type_data.get_optimal_light_intensity());
                break;
            }
        }
    }
}

void preload_bed_visuals(MainWindowState& state) {
    if (state.widgets.bottom_panel_ != nullptr) {
        state.widgets.bottom_panel_->set_speed_multiplier(state.model.time_manager_.get_speed_multiplier());
    }
    if (state.widgets.beds_widget_ == nullptr) return;
    state.widgets.beds_widget_->set_visual_root(QCoreApplication::applicationDirPath() + "/visuals");
    QStringList visual_ids;
    for (const auto& type_data : state.model.file_manager_.get_plant_types()) {
        visual_ids << QString::fromStdString(type_data.get_visual_id());
    }
    state.widgets.beds_widget_->preload_plant_visuals(visual_ids);
    state.widgets.beds_widget_->set_greenhouse_available(true);
}

std::pair<std::size_t, std::size_t> count_staff(const std::vector<std::unique_ptr<Human>>& humans) {
    std::size_t operators = 0;
    std::size_t agronomists = 0;
    for (const auto& person : humans) {
        if (person == nullptr) continue;
        if (person->get_role() == "Operator") ++operators;
        else if (person->get_role() == "Agronomist") ++agronomists;
    }
    return {operators, agronomists};
}
}

MainWindowCore::MainWindowCore(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("Симулятор управления теплицей");
    resize(1440, 920);
    setMinimumSize(1120, 720);
    setStyleSheet(R"(
        QMainWindow, QWidget { background: #f3f6f2; color: #24372d; font-family: "Segoe UI"; font-size: 10pt; }
        QMainWindow { background: #edf2ed; }
        QTabWidget::pane { border: 1px solid #d6e2d7; border-radius: 13px; background: #ffffff; top: -1px; }
        QTabBar::tab { background: #e5ece5; color: #52665a; padding: 11px 18px; margin-right: 4px; border-top-left-radius: 9px; border-top-right-radius: 9px; }
        QTabBar::tab:selected { background: #ffffff; color: #17613a; font-weight: 700; border-bottom: 3px solid #36a269; }
        QPushButton { background: #e4f2e8; color: #185b37; border: 1px solid #b9d8c2; border-radius: 9px; padding: 9px 14px; font-weight: 600; }
        QPushButton:hover { background: #d3ead9; border-color: #72b889; }
        QPushButton:pressed { background: #bfdfca; padding-top: 10px; padding-bottom: 8px; }
        QPushButton:disabled { background: #edf0ed; color: #9aa79d; border-color: #dce4dd; }
        QToolButton { background: #edf5ef; color: #285a3d; border: 1px solid #d1e2d4; border-radius: 8px; padding: 7px 10px; }
        QToolButton:hover { background: #dcefe1; }
        QListWidget, QTreeWidget, QTableWidget, QTextEdit, QPlainTextEdit { background: #ffffff; border: 1px solid #d6e2d7; border-radius: 10px; padding: 7px; selection-background-color: #d8efdf; selection-color: #174f32; alternate-background-color: #f7faf7; }
        QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QDateEdit, QDateTimeEdit { background: #ffffff; border: 1px solid #cbd9ce; border-radius: 8px; padding: 7px 9px; selection-background-color: #cce8d3; }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QDateEdit:focus { border: 2px solid #69ad80; }
        QHeaderView::section { background: #eaf2eb; color: #365b43; border: none; border-bottom: 1px solid #d5e2d6; padding: 9px; font-weight: 700; }
        QGroupBox { background: #ffffff; border: 1px solid #d9e5da; border-radius: 11px; margin-top: 12px; padding: 12px 9px 9px 9px; font-weight: 700; color: #315a40; }
        QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 5px; }
        QMenu { background: #ffffff; border: 1px solid #d5e2d7; border-radius: 9px; padding: 5px; }
        QMenu::item { padding: 8px 24px; border-radius: 5px; }
        QMenu::item:selected { background: #e0f0e4; color: #185b37; }
        QToolTip { background: #263d30; color: #ffffff; border: 1px solid #496b55; padding: 6px 8px; border-radius: 6px; }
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
    const QString people_directory = QDir(app_data_dir).filePath("people");
    const QString plants_directory = QDir(app_data_dir).filePath("plants");
    QDir().mkpath(people_directory);
    QDir().mkpath(plants_directory);
    state_.paths.farm_humans_path_ = QDir(people_directory).filePath("humans.txt");
    state_.paths.farm_plants_path_ = QDir(plants_directory).filePath("plant_types.txt");
    const QString shipped_plants = QDir(QCoreApplication::applicationDirPath()).filePath("project_data/plants/plant_types.txt");
    if (!QFileInfo::exists(state_.paths.farm_plants_path_) && QFileInfo::exists(shipped_plants)) {
        QFile::copy(shipped_plants, state_.paths.farm_plants_path_);
    }
    state_.paths.farm_state_path_ = QDir(state_.paths.farm_data_directory_).filePath("farm_state.txt");
    state_.model.greenhouse_manager_.load_manifest(state_.paths.greenhouse_registry_path_.toUtf8().toStdString());

    state_.model.current_weather_ = std::make_unique<Clear>();

    setup_ui();
    // Загрузка исходных файлов и выбор оператора выполняются из main.cpp
    // до показа рабочего окна. До этого игровой таймер не запущен.
}

MainWindow::MainWindow(QWidget* parent) : MainWindowCore(parent) {
    recovery_callback_ = [this]() {
        if (recovery_in_progress_ || state_.paths.current_save_folder_.isEmpty()) return false;
        recovery_in_progress_ = true;
        const bool restored = load_source_folder(state_.paths.current_save_folder_);
        recovery_in_progress_ = false;
        return restored;
    };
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
    QLineEdit first;
    QLineEdit last;
    QLineEdit middle;
    QLineEdit login;
    QLineEdit password;
    QLineEdit greenhouse_name;
    QLineEdit password_confirm;
    QDoubleSpinBox greenhouse_length;
    QDoubleSpinBox greenhouse_width;
    greenhouse_length.setRange(5.0, 50.0); greenhouse_length.setDecimals(1); greenhouse_length.setValue(30.0); greenhouse_length.setSuffix(" м");
    greenhouse_width.setRange(5.0, 30.0); greenhouse_width.setDecimals(1); greenhouse_width.setValue(12.0); greenhouse_width.setSuffix(" м");
    const QRegularExpressionValidator cyrillic_validator(QRegularExpression("^[А-Яа-яЁё\\s-]+$"), &dialog);
    first.setValidator(&cyrillic_validator); last.setValidator(&cyrillic_validator); middle.setValidator(&cyrillic_validator); greenhouse_name.setValidator(&cyrillic_validator);
    login.setValidator(make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[A-Za-z0-9_.-]{3,20}$"), &login));
    login.setMaxLength(20);
    const QRegularExpression password_pattern("^[A-Za-z0-9!@#$%^&*()_+=.,:;?-]{8,50}$");
    password.setValidator(make_parent_owned<QRegularExpressionValidator>(password_pattern, &password));
    password.setEchoMode(QLineEdit::Password);
    password.setMaxLength(50);
    password.setPlaceholderText("8–50 символов: латиница, цифры, !@#$%^&*()_+=.,:;?-");
    password_confirm.setValidator(make_parent_owned<QRegularExpressionValidator>(password_pattern, &password_confirm));
    password_confirm.setEchoMode(QLineEdit::Password);
    password_confirm.setMaxLength(50);
    QSpinBox birth;
    birth.setRange(1950, QDate::currentDate().year() - 18);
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
    QLabel greenhouse_limits("Ограничения теплицы: 5–50 м в длину, 5–30 м в ширину, высота 2–8 м; максимум 40 грядок и 30 единиц оборудования.");
    greenhouse_limits.setWordWrap(true);
    form.addRow(&greenhouse_limits);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form.addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    while (dialog.exec() == QDialog::Accepted) {
    if (first.text().trimmed().isEmpty() || last.text().trimmed().isEmpty() || login.text().trimmed().isEmpty() ||
        !password_pattern.match(password.text()).hasMatch() || password.text() != password_confirm.text() || greenhouse_name.text().trimmed().isEmpty()) {
        QMessageBox::warning(this, "Недопустимый тип аргумента", "Пароль должен содержать 8–50 символов: латинские буквы, цифры или !@#$%^&*()_+=.,:;?-. Пробелы и другие символы не допускаются. Проверьте остальные поля.");
        continue;
    }

    const QString farm_root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/greenhouses";
    const QString dir = QDir(farm_root).filePath("greenhouse_1");
    if (!QDir().mkpath(dir)) { QMessageBox::critical(this, "Ошибка", "Не удалось создать каталог теплицы."); return false; }
    const QString template_directory = QDir(QCoreApplication::applicationDirPath()).filePath("project_data/greenhouse_template");
    const QStringList files = {"beds.txt", "equipment.txt", "progress.txt", "schedule.txt", "greenhouse.txt"};
    for (const QString& name : files) {
        const QString source = QDir(template_directory).filePath(name);
        const QString destination = QDir(dir).filePath(name);
        const QFileInfo existing_destination(destination);
        const bool needs_template = !existing_destination.exists() || existing_destination.size() == 0;
        if (!QFileInfo::exists(source)) {
            QMessageBox::critical(this, "Ошибка начальных данных",
                "В комплекте приложения отсутствует шаблонный файл: " + source);
            return false;
        }
        if (needs_template) {
            if (existing_destination.exists() && !QFile::remove(destination)) {
                QMessageBox::critical(this, "Ошибка начальных данных",
                    "Не удалось заменить пустой файл: " + destination);
                return false;
            }
            if (!QFile::copy(source, destination)) {
                QMessageBox::critical(this, "Ошибка начальных данных",
                    "Не удалось скопировать начальный файл: " + name);
                return false;
            }
        }
    }

    Human_factory factory;
    std::vector<std::unique_ptr<Human>> initial_people;
    initial_people.push_back(factory.create_operator(first.text().trimmed().toUtf8().toStdString(),
        last.text().trimmed().toUtf8().toStdString(), middle.text().trimmed().toUtf8().toStdString(),
        static_cast<std::size_t>(birth.value()), "M", "Day", 5));
    initial_people.push_back(factory.create_agronomist("Ирина", "Садова", "Петровна", 1988, "F", 2015, 11));
    initial_people.push_back(factory.create_agronomist("Алексей", "Миронов", "Сергеевич", 1990, "M", 2016, 10));
    try {
        Human_loader::save(state_.paths.farm_humans_path_.toUtf8().toStdString(), initial_people);
        QDir().mkpath(state_.paths.farm_data_directory_);
        Authorization_manager auth(QDir(state_.paths.farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
        const std::string full_name = initial_people.front()->get_full_name();
        const std::string login_value = login.text().trimmed().toUtf8().toStdString();
        const std::string password_value = password.text().toUtf8().toStdString();
        if (std::string auth_error; !auth.create_account(
                full_name, login_value, password_value, &auth_error)) {
            throw Invalid_argument_exception("account", auth_error);
        }
        std::string verified_operator;
        if (!auth.authenticate_by_login(login_value, password_value, &verified_operator) ||
            verified_operator != full_name) {
            throw Invalid_argument_exception("account", "Контрольная проверка созданной учётной записи не пройдена.");
        }
        if (!load_source_folder(dir)) { QMessageBox::warning(this, "Ошибка загрузки", "Проверьте файлы и повторите настройку."); continue; }
        state_.model.greenhouse_->set_name(greenhouse_name.text().trimmed().toUtf8().toStdString());
        state_.model.greenhouse_->set_length(greenhouse_length.value());
        state_.model.greenhouse_->set_width(greenhouse_width.value());
        state_.model.storage_.set_capacity(capacity.value());
        save_current_data(false);
        save_farm_shared_state();
        state_.model.greenhouse_manager_.save_manifest(state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
        // Учётная запись уже проверена выше. Повторный показ окна входа здесь
        // приводил к лишнему шагу авторизации сразу после успешной регистрации
        // и создавал впечатление, что вход не работает.
        state_.model.current_operator_name_ = QString::fromStdString(verified_operator);
        const std::size_t active_greenhouse = state_.model.greenhouse_manager_.active_index();
        if (active_greenhouse < state_.model.greenhouse_manager_.all().size()) {
            state_.model.greenhouse_manager_.assign_owner(active_greenhouse, verified_operator);
            state_.model.greenhouse_manager_.save_manifest(
                state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
        }
        bool administrator = false;
        for (const auto& person : state_.model.humans_) {
            if (person && person->get_full_name() == verified_operator) {
                const auto* op = dynamic_cast<const Operator*>(person.get());
                administrator = op && op->get_access_level() >= 5;
                break;
            }
        }
        if (state_.widgets.operator_label_) {
            state_.widgets.operator_label_->setText("Текущий оператор: " + state_.model.current_operator_name_ +
                (administrator ? " (Администратор)" : ""));
        }
        if (state_.widgets.bottom_panel_) {
            state_.widgets.bottom_panel_->set_speed_control_enabled(administrator);
        }
        if (state_.model.sys_log_) {
            state_.model.sys_log_->log("Первичный вход выполнен автоматически после проверки новой учётной записи: " + verified_operator);
        }
        QMessageBox::information(this, "Хозяйство создано", "Первая теплица создана. Учётная запись администратора проверена, вход выполнен. Вместимость общего склада сохранена.");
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
    if (!validate_source_folder(this, dir)) return false;
    if (!ensure_shared_human_file(this, state_, dir)) return false;

    try {
        if (!state_.paths.current_save_folder_.isEmpty() && state_.paths.current_save_folder_ != dir) {
            save_current_data(false);
        }
        activate_greenhouse_directory(state_, dir);

        if (!QFileInfo::exists(state_.paths.farm_plants_path_)) {
            throw File_open_exception(state_.paths.farm_plants_path_.toUtf8().toStdString(), "reading");
        }
        state_.model.file_manager_.load_plant_types(state_.paths.farm_plants_path_.toUtf8().toStdString());
        load_greenhouse_configuration(*state_.model.greenhouse_, dir);
        state_.model.file_manager_.load_all(dir.toUtf8().toStdString(), *state_.model.greenhouse_,
            state_.model.storage_, state_.model.time_manager_);
        state_.paths.current_save_folder_ = dir;
        restore_legacy_plant_visuals(state_);
        load_schedule_data();
        preload_bed_visuals(state_);

        auto loaded_humans = Human_loader::load(state_.paths.farm_humans_path_.toUtf8().toStdString());
        for (auto& human : loaded_humans) {
            if (human != nullptr) state_.model.humans_.push_back(std::move(human));
        }
        if (state_.model.humans_.empty()) {
            QMessageBox::warning(this, "Пустой файл персонала",
                "Файл people/humans.txt обязателен и должен содержать сотрудников. Запуск остановлен.");
            return false;
        }
        load_farm_shared_state();
        const auto [operator_count, agronomist_count] = count_staff(state_.model.humans_);
        if (operator_count == 0) {
            QMessageBox::warning(this, "Нет операторов",
                "В humans.txt не найден ни один сотрудник с role=Operator.");
            return false;
        }

        state_.model.greenhouse_manager_.save_manifest(
            state_.paths.greenhouse_registry_path_.toUtf8().toStdString());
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


void MainWindow::recover_after_unhandled_error(const QString& message) {
    if (state_.model.sys_log_) {
        state_.model.sys_log_->log("Перехвачена ошибка интерфейса: " + message.toUtf8().toStdString());
    }
    const QString checkpoint = state_.paths.current_save_folder_;
    if (checkpoint.isEmpty()) {
        QMessageBox::warning(this, "Ошибка обработана",
            "Программа продолжит работу. Сохранённая контрольная точка ещё не создана, поэтому автоматический откат данных невозможен.\n\n" + message);
        return;
    }
    recovery_in_progress_ = true;
    const bool restored = load_source_folder(checkpoint);
    recovery_in_progress_ = false;
    if (restored) {
        refresh_all_views();
        QMessageBox::warning(this, "Операция отменена",
            "Произошла ошибка. Данные восстановлены из последней сохранённой контрольной точки.\n\n" + message);
        if (state_.model.sys_log_) state_.model.sys_log_->log("Состояние восстановлено из последней контрольной точки.");
        return;
    }
    QMessageBox::critical(this, "Ошибка обработана",
        "Программа не завершена, но восстановить последнюю контрольную точку не удалось. Не выполняйте новые изменения до проверки файлов данных.\n\n" + message);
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
    connect_button("btn_export_crops", &MainWindow::on_export_storage_clicked);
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
        connect(state_.widgets.beds_widget_, &BedsWidget::toggle_greenhouse_conditioner_clicked, this, [this]() {
            if (!state_.model.greenhouse_ || !state_.widgets.equipment_list_widget_) return;
            for (std::size_t i = 0; i < state_.model.greenhouse_->get_equipment_count(); ++i) {
                const Equipment* equipment = state_.model.greenhouse_->get_equipment(i);
                if (equipment && equipment->get_type() == "Soil_conditioner_equipment") {
                    state_.widgets.equipment_list_widget_->setCurrentRow(static_cast<int>(i));
                    on_toggle_selected_equipment_clicked();
                    return;
                }
            }
            QMessageBox::information(this, "Оборудование не установлено", "В теплице нет регулятора кислотности. Добавьте его на вкладке «Оборудование».");
        });
        connect(state_.widgets.beds_widget_, &BedsWidget::plant_context_action, this, &MainWindow::on_plant_context_action);
    }
    if (state_.widgets.bottom_panel_) connect(state_.widgets.bottom_panel_, &BottomPanelWidget::speed_changed, this, &MainWindow::on_speed_changed);
}

