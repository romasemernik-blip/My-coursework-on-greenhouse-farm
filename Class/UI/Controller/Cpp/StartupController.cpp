#include "Class/UI/Header/MainWindow_validation.h"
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
#include <QObject>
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
#include <QSaveFile>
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
#include <string_view>
#include "Class/UI/Controller/Header/StartupController.h"

namespace {


bool validate_text_file(const QString& path, const QStringList& required_tokens,
                        bool allow_empty, QString* error) {
    if (const QFileInfo info(path);
        !info.exists() || !info.isFile() || !info.isReadable()) {
        if (error) *error = "Файл отсутствует или недоступен для чтения: " + path;
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = "Не удалось открыть файл для проверки: " + path + " (" + file.errorString() + ")";
        return false;
    }
    const QByteArray content = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        if (error) *error = "Ошибка чтения файла: " + path + " (" + file.errorString() + ")";
        return false;
    }
    if (!allow_empty && content.trimmed().isEmpty()) {
        if (error) *error = "Файл пуст, хотя должен содержать данные: " + path;
        return false;
    }
    for (const QString& token : required_tokens) {
        if (!content.contains(token.toUtf8())) {
            if (error) *error = "В файле отсутствует обязательная секция/маркер '" + token + "': " + path;
            return false;
        }
    }
    return true;
}

bool set_validation_error(QString* error, const QString& message) {
    if (error) *error = message;
    return false;
}

struct Section_validation_context {
    QString path;
    QString open_marker;
    QString close_marker;
    int line_number = 0;
    bool beds_file = false;
};

bool validate_section_line(const QString& line, const Section_validation_context& context,
                           bool& inside_record, bool& inside_plant, QString* error) {
    if (line.isEmpty() || line.startsWith('#')) return true;

    if (line == context.open_marker) {
        if (inside_record) {
            return set_validation_error(error,
                QString("Вложенная секция %1 в строке %2 файла %3.")
                    .arg(context.open_marker).arg(context.line_number).arg(context.path));
        }
        inside_record = true;
        return true;
    }
    if (line == context.close_marker) {
        if (!inside_record || inside_plant) {
            return set_validation_error(error,
                QString("Лишняя или преждевременная закрывающая секция в строке %1 файла %2.")
                    .arg(context.line_number).arg(context.path));
        }
        inside_record = false;
        return true;
    }
    if (line == "[PLANT]") {
        if (!context.beds_file || !inside_record || inside_plant) {
            return set_validation_error(error,
                QString("Недопустимая секция растения в строке %1 файла %2.")
                    .arg(context.line_number).arg(context.path));
        }
        inside_plant = true;
        return true;
    }
    if (line == "[/PLANT]") {
        if (!inside_plant) {
            return set_validation_error(error,
                QString("Лишняя закрывающая секция растения в строке %1 файла %2.")
                    .arg(context.line_number).arg(context.path));
        }
        inside_plant = false;
        return true;
    }
    if (line.startsWith('[') || line.endsWith(']')) {
        return set_validation_error(error,
            QString("Неизвестная секция %1 в строке %2 файла %3.")
                .arg(line).arg(context.line_number).arg(context.path));
    }
    if (!inside_record || !line.contains('=')) {
        return set_validation_error(error,
            QString("Некорректная запись в строке %1 файла %2: ожидалось поле key=value внутри записи.")
                .arg(context.line_number).arg(context.path));
    }
    return true;
}

bool validate_section_file(const QString& path, const QString& open_marker,
                           const QString& close_marker, QString* error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return set_validation_error(error, "Не удалось проверить структуру файла: " + path);
    }

    const bool beds_file = open_marker == "[BED]";
    bool inside_record = false;
    bool inside_plant = false;
    QTextStream input(&file);
    int line_number = 0;
    while (!input.atEnd()) {
        const QString line = input.readLine().trimmed();
        ++line_number;
        const Section_validation_context context{path, open_marker, close_marker,
                                                  line_number, beds_file};
        if (!validate_section_line(line, context, inside_record, inside_plant, error)) {
            return false;
        }
    }
    if (inside_record || inside_plant) {
        return set_validation_error(error, "Не закрыта секция в файле: " + path);
    }
    return true;
}

bool validate_numeric_fields(const QString& path, const QStringList& numeric_keys, QString* error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = "Не удалось проверить числовые поля файла: " + path;
        return false;
    }
    QTextStream input(&file);
    int line_number = 0;
    while (!input.atEnd()) {
        const QString line = input.readLine().trimmed();
        ++line_number;
        const int separator = line.indexOf('=');
        if (separator <= 0) continue;
        const QString key = line.left(separator).trimmed();
        if (const bool dynamic_numeric = key.startsWith("item_") || key.contains("_item_") ||
                key.endsWith("_capacity") || key.endsWith("_amount") ||
                key.endsWith("_hours") || key.endsWith("_waiting");
            !numeric_keys.contains(key) && !dynamic_numeric) continue;
        bool ok = false;
        const double value = line.mid(separator + 1).trimmed().toDouble(&ok);
        if (!ok || !std::isfinite(value)) {
            if (error) *error = QString("Некорректное числовое значение в строке %1 файла %2 (поле %3).")
                .arg(line_number).arg(path, key);
            return false;
        }
    }
    return true;
}

bool validate_source_folder(QWidget* parent, const QString& directory) {
    const QStringList required_files = {"beds.txt", "equipment.txt", "progress.txt"};
    QStringList problems;
    for (const QString& name : required_files) {
        QString error;
        if (const QString path = QDir(directory).filePath(name);
            !validate_text_file(path, {}, true, &error)) {
            problems << error;
        }
    }
    if (QString progress_error; !validate_text_file(QDir(directory).filePath("progress.txt"),
            {"[TIME]", "[GREENHOUSE]", "[STORAGE]", "total_hours=", "capacity="}, false, &progress_error)) {
        problems << progress_error;
    }
    QString structure_error;
    const QString beds_path = QDir(directory).filePath("beds.txt");
    const QString equipment_path = QDir(directory).filePath("equipment.txt");
    const QStringList bed_numbers = {"row", "crop_row", "length", "width", "pos_x", "pos_y", "light_intensity", "lighting_on", "ph", "moisture", "readiness", "optimal_light", "height", "occupied_area", "water_req", "opt_temp", "opt_hum", "opt_ph", "opt_co2", "bed_slot", "growth_speed", "stage", "stage_prog", "stage_dur"};
    const QStringList equipment_numbers = {"energy", "broken", "on", "wear", "repairing", "repair_hours", "required_spare_parts", "resource", "consumption", "brightness", "spectrum", "sensor_value", "generation_rate"};
    if (!validate_section_file(beds_path, "[BED]", "[/BED]", &structure_error)) problems << structure_error;
    if (!validate_numeric_fields(beds_path, bed_numbers, &structure_error)) problems << structure_error;
    if (!validate_section_file(equipment_path, "[EQUIPMENT]", "[/EQUIPMENT]", &structure_error)) problems << structure_error;
    if (!validate_numeric_fields(equipment_path, equipment_numbers, &structure_error)) problems << structure_error;
    if (!validate_numeric_fields(QDir(directory).filePath("progress.txt"),
            {"total_hours", "speed", "length", "width", "max_energy", "current_energy", "capacity"}, &structure_error))
        problems << structure_error;
    if (const QString schedule_path = QDir(directory).filePath("schedule.txt");
        QFileInfo::exists(schedule_path)) {
        QString error;
        if (!validate_text_file(schedule_path, {"GREENHOUSE_SCHEDULE_V1"}, false, &error)) problems << error;
    }
    if (const QString config_path = QDir(directory).filePath("greenhouse.txt");
        QFileInfo::exists(config_path)) {
        QString error;
        if (!validate_text_file(config_path, {"length=", "width=", "max_energy="}, false, &error)) problems << error;
        else if (!validate_numeric_fields(config_path, {"length", "width", "max_energy"}, &error)) problems << error;
    }
    if (problems.isEmpty()) return true;
    QMessageBox::warning(parent, "Проверка файлов теплицы не пройдена",
        "Программа обнаружила проблемы в файлах данных. Они не будут загружены, чтобы не повредить текущее состояние:\n\n- " + problems.join("\n- "));
    return false;
}

bool write_text_atomically(const QString& path, const QByteArray& data, QString* error) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error) *error = "Не удалось создать файл " + path + ": " + file.errorString();
        return false;
    }
    if (file.write(data) != data.size()) {
        if (error) *error = "Не удалось полностью записать файл " + path + ": " + file.errorString();
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (error) *error = "Не удалось завершить сохранение файла " + path + ": " + file.errorString();
        return false;
    }
    return true;
}

QString normalized_directory_path(const QString& path) {
    const QString absolute = QFileInfo(path).absoluteFilePath();
    const QString clean = QDir::cleanPath(absolute);
#ifdef Q_OS_WIN
    return QDir::toNativeSeparators(clean).toCaseFolded();
#else
    return QDir::cleanPath(clean);
#endif
}

bool restore_shared_auth_file(const MainWindowState& state, const QString& target_path,
                              QString* error) {
    if (const QFileInfo target_info(target_path);
        target_info.exists() && target_info.isFile() && target_info.size() > 0) return true;

    // Учётные записи хозяйства общие для его теплиц. Если auth.txt целевой
    // теплицы потерян или оказался пустым, восстанавливаем его из другой
    // зарегистрированной теплицы, не создавая новую пустую базу поверх старой.
    for (const auto& entry : state.model.greenhouse_manager_.all()) {
        const QString source_directory = QString::fromUtf8(entry.data_directory.c_str());
        if (normalized_directory_path(source_directory) == normalized_directory_path(
                QFileInfo(target_path).absolutePath())) continue;
        const QString source_path = QDir(source_directory).filePath("auth.txt");
        QFile source(source_path);
        if (!source.open(QIODevice::ReadOnly)) continue;
        const QByteArray contents = source.readAll();
        if (contents.isEmpty() || source.error() != QFileDevice::NoError) continue;
        if (!write_text_atomically(target_path, contents, error)) return false;
        return true;
    }
    return true;
}

bool configure_greenhouse_shared_files(MainWindowState& state, const QString& directory,
                                       QString* error) {
    const QString app_data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString legacy_people = QDir(app_data).filePath("people/humans.txt");
    const QString legacy_farm_data = QDir(app_data).filePath("farm_data");
    const QString legacy_state = QDir(legacy_farm_data).filePath("farm_state.txt");
    const QString legacy_auth = QDir(legacy_farm_data).filePath("auth.txt");

    state.paths.farm_data_directory_ = directory;
    state.paths.farm_humans_path_ = QDir(directory).filePath("humans.txt");
    state.paths.farm_state_path_ = QDir(directory).filePath("farm_state.txt");
    const QString auth_path = QDir(directory).filePath("auth.txt");

    if (const auto copy_legacy_file = [error](const QString& source, const QString& destination) {
            if (QFileInfo::exists(destination) || !QFileInfo::exists(source)) return true;
            if (QFile::copy(source, destination)) return true;
            if (error) *error = "Не удалось перенести системный файл " + source + " в папку теплицы: " + destination;
            return false;
        }; !copy_legacy_file(legacy_people, state.paths.farm_humans_path_) ||
           !copy_legacy_file(legacy_state, state.paths.farm_state_path_) ||
           !copy_legacy_file(legacy_auth, auth_path)) return false;

    if (!restore_shared_auth_file(state, auth_path, error)) return false;

    if (!QFileInfo::exists(state.paths.farm_state_path_) &&
        !write_text_atomically(state.paths.farm_state_path_,
            "capacity=500\ntotal_hours=0\nspeed=1\nwarehouse_count=0\norder_count=0\n", error)) return false;
    if (!QFileInfo::exists(auth_path) &&
        !write_text_atomically(auth_path, QByteArray{}, error)) return false;
    return true;
}

bool ensure_shared_human_file(QWidget* parent, const MainWindowState& state,
                              const QString& directory) {
    if (QFileInfo::exists(state.paths.farm_humans_path_)) return true;
    if (const QString source = QFileDialog::getOpenFileName(parent,
            "Выберите файл общего персонала", QDir(directory).absolutePath(), "Файлы сотрудников (*.txt)");
        !source.isEmpty() && QFile::copy(source, state.paths.farm_humans_path_)) return true;
    QMessageBox::warning(parent, "Нет обязательного файла персонала",
        "Для запуска обязательно нужен файл humans.txt. Выберите файл сотрудников, который относится к этой теплице.");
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
    // Не сбрасываем активного оператора здесь: загрузка может завершиться
    // ошибкой, а восстановление контрольной точки должно сохранить сессию.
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

void restore_legacy_plant_visual(Plant& plant, const std::vector<Plant_type_data>& types) {
    if (!plant.get_visual_id().empty()) return;
    const QString stored_type = QString::fromStdString(plant.get_type());
    const auto matching_type = std::find_if(types.begin(), types.end(), [&plant, &stored_type](const Plant_type_data& type_data) {
        return type_data.get_type_name() == plant.get_type() ||
            QString::fromStdString(type_data.get_visual_id()).compare(stored_type, Qt::CaseInsensitive) == 0;
    });
    if (matching_type == types.end()) return;
    plant.set_visual_id(matching_type->get_visual_id());
    plant.set_optimal_light_intensity(matching_type->get_optimal_light_intensity());
}

void restore_legacy_plant_visuals(MainWindowState& state) {
    Greenhouse* greenhouse = state.model.greenhouse_;
    const auto& types = state.model.file_manager_.get_plant_types();
    for (std::size_t bed_index = 0; bed_index < greenhouse->get_bed_count(); ++bed_index) {
        Bed* bed = greenhouse->get_bed(bed_index);
        if (bed == nullptr) continue;
        for (std::size_t plant_index = 0; plant_index < bed->get_plant_count(); ++plant_index) {
            Plant* plant = bed->get_plant(plant_index);
            if (plant != nullptr) restore_legacy_plant_visual(*plant, types);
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

bool write_initial_greenhouse_files(QWidget* parent, const QString& directory,
                                    const QString& progress, const QString& greenhouse_config,
                                    QString* error) {
    const QStringList empty_files = {"beds.txt", "equipment.txt"};
    for (const QString& file_name : empty_files) {
        if (write_text_atomically(QDir(directory).filePath(file_name), QByteArray{}, error)) continue;
        QMessageBox::critical(parent, "Ошибка создания файлов", *error);
        QDir(directory).removeRecursively();
        return false;
    }
    if (const bool files_written =
        write_text_atomically(QDir(directory).filePath("progress.txt"), progress.toUtf8(), error) &&
        write_text_atomically(QDir(directory).filePath("schedule.txt"), "GREENHOUSE_SCHEDULE_V1\n", error) &&
        write_text_atomically(QDir(directory).filePath("greenhouse.txt"), greenhouse_config.toUtf8(), error);
        files_written) return true;
    QMessageBox::critical(parent, "Ошибка создания файлов", *error);
    QDir(directory).removeRecursively();
    return false;
}

struct GreenhouseActivationData {
    QString directory;
    QString title;
    double length;
    double width;
    double capacity;
    double energy_limit;
    std::string verified_operator;
    QString* save_validation_error;
};

struct InitialFarmFormFields {
    const QLineEdit& first;
    const QLineEdit& last;
    const QLineEdit& middle;
    const QLineEdit& login;
    const QLineEdit& password;
    const QLineEdit& password_confirm;
    const QLineEdit& greenhouse_name;
    const QSpinBox& birth;
};

std::string create_initial_admin_account(const MainWindowState& state,
        const std::vector<std::unique_ptr<Human>>& people, const QString& login,
        const QString& password, double capacity, QString* file_error) {
    Human_loader::save(state.paths.farm_humans_path_.toUtf8().toStdString(), people);
    Authorization_manager authorization(
        QDir(state.paths.farm_data_directory_).filePath("auth.txt").toUtf8().toStdString());
    const std::string full_name = people.front()->get_full_name();
    const std::string login_value = login.trimmed().toUtf8().toStdString();
    const std::string password_value = password.toUtf8().toStdString();
    std::string verified_operator;
    if (const bool account_ready = authorization.authenticate_by_login(
        login_value, password_value, &verified_operator) && verified_operator == full_name;
        !account_ready) {
        std::string auth_error;
        const bool saved = authorization.has_account(full_name)
            ? authorization.update_account(full_name, login_value, password_value, &auth_error)
            : authorization.create_account(full_name, login_value, password_value, &auth_error);
        if (!saved) throw Invalid_argument_exception("account", auth_error);
    }
    verified_operator.clear();
    if (!authorization.authenticate_by_login(login_value, password_value, &verified_operator) ||
        verified_operator != full_name) {
        throw Invalid_argument_exception("account", "Контрольная проверка созданной учётной записи не пройдена.");
    }
    if (const QString shared_state = QString(
        "capacity=%1\ntotal_hours=0\nspeed=1\nwarehouse_count=0\norder_count=0\n")
        .arg(capacity, 0, 'f', 1);
        !write_text_atomically(state.paths.farm_state_path_, shared_state.toUtf8(), file_error)) {
        throw File_open_exception(state.paths.farm_state_path_.toUtf8().toStdString(),
                                  file_error->toStdString());
    }
    return verified_operator;
}

bool activate_created_greenhouse(MainWindowCore& window, MainWindowState& state,
        const GreenhouseActivationData& data) {
    const QString& directory = data.directory;
    const QString& title = data.title;
    const double length = data.length;
    const double width = data.width;
    const double capacity = data.capacity;
    const double energy_limit = data.energy_limit;
    const std::string& verified_operator = data.verified_operator;
    QString* save_validation_error = data.save_validation_error;
    state.paths.current_save_folder_.clear();
    if (!StartupController::load_source_folder(window, directory)) {
        state.paths.current_save_folder_.clear();
        state.model.greenhouse_manager_.load_manifest(
            state.paths.greenhouse_registry_path_.toUtf8().toStdString());
        QMessageBox::warning(&window, "Ошибка создания",
            "Новая теплица не прошла проверку файлов. Предыдущие сохранения не изменены.");
        return false;
    }
    state.model.greenhouse_->set_name(title.toUtf8().toStdString());
    state.model.greenhouse_->set_length(length);
    state.model.greenhouse_->set_width(width);
    state.model.greenhouse_->set_height(4.0);
    state.model.greenhouse_->set_max_energy(energy_limit);
    state.model.greenhouse_->set_current_energy(energy_limit);
    state.model.storage_.set_capacity(capacity);
    PersistenceController::save_current_data(window, false);
    PersistenceController::save_farm_shared_state(window);

    if (const bool saved_files_valid =
        validate_text_file(QDir(directory).filePath("progress.txt"),
            {"[TIME]", "[GREENHOUSE]", "[STORAGE]", "capacity="}, false, save_validation_error) &&
        validate_text_file(QDir(directory).filePath("schedule.txt"),
            {"GREENHOUSE_SCHEDULE_V1"}, false, save_validation_error) &&
        validate_text_file(state.paths.farm_humans_path_,
            {"[HUMAN]", "[/HUMAN]"}, false, save_validation_error) &&
        validate_text_file(state.paths.farm_state_path_,
            {"capacity=", "total_hours=", "speed="}, false, save_validation_error);
        !saved_files_valid) {
        throw File_open_exception(directory.toUtf8().toStdString(),
                                  save_validation_error->toUtf8().toStdString());
    }
    const auto registry_path = state.paths.greenhouse_registry_path_.toUtf8().toStdString();
    if (!state.model.greenhouse_manager_.save_manifest(registry_path)) {
        throw File_open_exception(registry_path, "writing greenhouse registry");
    }

    state.model.current_operator_name_ = QString::fromStdString(verified_operator);
    if (const auto active_index = state.model.greenhouse_manager_.active_index();
        active_index < state.model.greenhouse_manager_.all().size()) {
        state.model.greenhouse_manager_.assign_owner(active_index, verified_operator);
        if (!state.model.greenhouse_manager_.save_manifest(registry_path)) {
            throw File_open_exception(registry_path, "updating greenhouse registry");
        }
    }
    if (state.widgets.operator_label_) {
        state.widgets.operator_label_->setText(
            "Текущий оператор: " + state.model.current_operator_name_ + " (Администратор)");
    }
    if (state.widgets.bottom_panel_) state.widgets.bottom_panel_->set_speed_control_enabled(true);
    QMessageBox::information(&window, "Новая теплица создана",
        "Создана полностью пустая теплица. В ней нет грядок, растений, оборудования, агрономов и складских запасов.\n\nПапка сохранения:\n" + directory);
    return true;
}


bool validate_initial_farm_form(QWidget* parent, const InitialFarmFormFields& fields) {
    const auto& first = fields.first;
    const auto& last = fields.last;
    const auto& login = fields.login;
    const auto& password = fields.password;
    const auto& password_confirm = fields.password_confirm;
    const auto& greenhouse_name = fields.greenhouse_name;
    const auto& birth = fields.birth;
    if (const int latest_birth_year = QDate::currentDate().year() - 18;
        birth.value() < 1950 || birth.value() > latest_birth_year) {
        QMessageBox::warning(parent, "Некорректный год рождения",
            QString("Укажите год рождения от 1950 до %1. Значение не будет изменено автоматически.")
                .arg(latest_birth_year));
        return false;
    }
    const QString normalized_greenhouse_name = greenhouse_name.text().trimmed();
    const bool greenhouse_name_valid = QRegularExpression("^[А-Яа-яЁё0-9\\s-]{1,40}$")
        .match(normalized_greenhouse_name).hasMatch();
    const bool required_fields_filled = !first.text().trimmed().isEmpty() &&
        !last.text().trimmed().isEmpty() && !login.text().trimmed().isEmpty() &&
        greenhouse_name_valid;
    if (const bool credentials_valid = main_window_validation::is_valid_password_text(password.text()) &&
        password.text() == password_confirm.text();
        required_fields_filled && credentials_valid) return true;
    QMessageBox::warning(parent, "Недопустимый тип аргумента",
        "Пароль должен содержать 8–50 символов: латинские буквы, цифры или !@#$%^&*()_+=.,:;?-. Пробелы и другие символы не допускаются. Проверьте остальные поля.");
    return false;
}

bool create_greenhouse_directory(QWidget* parent, const QString& parent_directory,
                                 const QString& greenhouse_name, QString* directory);

bool create_initial_farm_from_form(MainWindowCore& window, MainWindowState& state,
        const InitialFarmFormFields& fields, double greenhouse_length, double greenhouse_width, double capacity) {
    const QString greenhouse_title = fields.greenhouse_name.text().trimmed();
#ifdef GREENHOUSE_PROJECT_DIR
    const QString project_root = QString::fromUtf8(GREENHOUSE_PROJECT_DIR);
#else
    const QString project_root = QCoreApplication::applicationDirPath();
#endif
    const QString parent_directory = QDir(project_root).filePath("project_data/greenhouses");
    QString directory;
    if (!create_greenhouse_directory(&window, parent_directory, greenhouse_title, &directory)) return false;

    state.paths.farm_data_directory_ = directory;
    state.paths.farm_humans_path_ = QDir(directory).filePath("humans.txt");
    state.paths.farm_state_path_ = QDir(directory).filePath("farm_state.txt");
    constexpr double energy_limit = 10000.0;
    const QString progress = QString(
        "[TIME]\ntotal_hours=0\nspeed=1\n\n[GREENHOUSE]\nname=%1\nlength=%2\nwidth=%3\nmax_energy=%4\ncurrent_energy=%4\n\n[STORAGE]\ncapacity=%5\n")
        .arg(greenhouse_title).arg(greenhouse_length, 0, 'f', 1)
        .arg(greenhouse_width, 0, 'f', 1).arg(energy_limit, 0, 'f', 1)
        .arg(capacity, 0, 'f', 1);
    const QString greenhouse_config = QString(
        "name=%1\nlength=%2\nwidth=%3\nmax_energy=%4\n")
        .arg(greenhouse_title).arg(greenhouse_length, 0, 'f', 1)
        .arg(greenhouse_width, 0, 'f', 1).arg(energy_limit, 0, 'f', 1);

    QString file_error;
    if (!write_initial_greenhouse_files(&window, directory, progress, greenhouse_config, &file_error)) return false;

    Human_factory factory;
    std::vector<std::unique_ptr<Human>> initial_people;
    initial_people.push_back(factory.create_operator(fields.first.text().trimmed().toUtf8().toStdString(),
        fields.last.text().trimmed().toUtf8().toStdString(), fields.middle.text().trimmed().toUtf8().toStdString(),
        static_cast<std::size_t>(fields.birth.value()), "M", "Day", 5));
    try {
        const std::string verified_operator = create_initial_admin_account(
            state, initial_people, fields.login.text(), fields.password.text(), capacity, &file_error);
        const GreenhouseActivationData activation{directory, greenhouse_title, greenhouse_length,
            greenhouse_width, capacity, energy_limit, verified_operator, &file_error};
        return activate_created_greenhouse(window, state, activation);
    } catch (const Greenhouse_exception& error) {
        QMessageBox::warning(&window, "Ошибка создания теплицы",
            QString("Не удалось создать новую теплицу: %1\n\nПапка с ошибочными данными не будет использоваться.")
                .arg(QString::fromUtf8(error.what())));
    } catch (const std::filesystem::filesystem_error& error) {
        QMessageBox::warning(&window, "Ошибка файловой системы", QString::fromUtf8(error.what()));
    } catch (const std::invalid_argument& error) {
        QMessageBox::warning(&window, "Некорректные данные новой теплицы", QString::fromUtf8(error.what()));
    } catch (const std::out_of_range& error) {
        QMessageBox::warning(&window, "Значение вне допустимого диапазона", QString::fromUtf8(error.what()));
    }
    return false;
}

bool create_greenhouse_directory(QWidget* parent, const QString& parent_directory,
                                 const QString& greenhouse_name, QString* directory) {
    const QString safe_name = greenhouse_name.trimmed().normalized(QString::NormalizationForm_C);
    if (safe_name.isEmpty() || safe_name == "." || safe_name == "..") {
        QMessageBox::warning(parent, "Недопустимое название", "Укажите корректное название теплицы.");
        return false;
    }
    if (!QDir().mkpath(parent_directory)) {
        QMessageBox::critical(parent, "Ошибка создания", "Не удалось подготовить папку данных проекта.");
        return false;
    }
    *directory = QDir(parent_directory).filePath(safe_name);
    if (QFileInfo::exists(*directory)) {
        QMessageBox::warning(parent, "Теплица уже существует",
            "Папка с таким названием уже существует. Выберите другое название теплицы.");
        return false;
    }
    if (QDir().mkpath(*directory)) return true;
    QMessageBox::critical(parent, "Ошибка создания", "Не удалось создать папку теплицы внутри папки данных проекта.");
    return false;
}

}

namespace {
bool write_empty_greenhouse_files(const QString& directory, const QString& name,
                                  double length, double width, double energy) {
    const auto write_file = [&directory](const QString& file_name, const QByteArray& data) {
        if (QSaveFile file(QDir(directory).filePath(file_name));
            !file.open(QIODevice::WriteOnly | QIODevice::Text) ||
            file.write(data) != data.size() || !file.commit()) {
            file.cancelWriting();
            return false;
        }
        return true;
    };
    const QString progress = QString(
        "[TIME]\ntotal_hours=0\nspeed=1\n\n[GREENHOUSE]\nname=%1\nlength=%2\nwidth=%3\nmax_energy=%4\ncurrent_energy=%4\n\n[STORAGE]\ncapacity=500\n")
        .arg(name).arg(length, 0, 'f', 1).arg(width, 0, 'f', 1)
        .arg(energy, 0, 'f', 1);
    const QString config = QString("name=%1\nlength=%2\nwidth=%3\nmax_energy=%4\n")
        .arg(name).arg(length, 0, 'f', 1).arg(width, 0, 'f', 1)
        .arg(energy, 0, 'f', 1);
    return write_file("beds.txt", QByteArray{}) &&
        write_file("equipment.txt", QByteArray{}) &&
        write_file("progress.txt", progress.toUtf8()) &&
        write_file("schedule.txt", "GREENHOUSE_SCHEDULE_V1\n") &&
        write_file("greenhouse.txt", config.toUtf8()) &&
        write_file("farm_state.txt", "capacity=500\ntotal_hours=0\nspeed=1\nwarehouse_count=0\norder_count=0\n");
}
}

bool StartupController::initialize_startup(MainWindow& window) {
    if (!QFileInfo::exists(window.state().paths.farm_state_path_)) {
        QString state_error;
        if (!write_text_atomically(window.state().paths.farm_state_path_,
                "capacity=500\ntotal_hours=0\nspeed=1\nwarehouse_count=0\norder_count=0\n", &state_error)) {
            QMessageBox::critical(&window, "Ошибка системного файла", state_error);
            return false;
        }
    }
    QMessageBox choice(&window);
    choice.setWindowTitle("Запуск тепличного хозяйства");
    choice.setText("Как вы хотите начать работу?");
    choice.setInformativeText(
        "Создать новую теплицу — начать отдельное хозяйство с чистыми данными.\n"
        "Продолжить работу — открыть одну из ранее сохранённых теплиц.");
    const QPushButton* fresh_button = choice.addButton("Создать новую теплицу", QMessageBox::AcceptRole);
    const QPushButton* continue_button = choice.addButton("Продолжить работу", QMessageBox::YesRole);
    choice.addButton("Выход", QMessageBox::RejectRole);
    choice.exec();
    const QAbstractButton* selected = choice.clickedButton();
    if (QFileInfo::exists(window.state().paths.greenhouse_registry_path_) &&
        !window.state().model.greenhouse_manager_.load_manifest(window.state().paths.greenhouse_registry_path_.toUtf8().toStdString())) {
        QMessageBox::critical(&window, "Повреждён каталог теплиц",
            "Файл greenhouses_registry.txt повреждён или имеет неизвестный формат. Программа не будет изменять каталог, пока он не будет восстановлен.");
        return false;
    }

    if (selected == fresh_button) {
        if (!StartupController::create_initial_farm_without_files(window)) return false;
        window.start_simulation_timer();
        window.state().runtime.auto_save_manager_.start(5000, [&window]() { PersistenceController::save_current_data(window, false); });
        window.log("Новое тепличное хозяйство создано без импорта исходных файлов.");
        if (window.state().model.sys_log_) window.state().model.sys_log_->log("Первичная настройка завершена: хозяйство создано с нуля.");
        return true;
    }

    if (selected == continue_button) {
        const auto entries = window.state().model.greenhouse_manager_.all();
        if (entries.empty()) {
            QMessageBox::information(&window, "Нет сохранённых теплиц",
                "Сохранённых теплиц пока нет. Создайте новую теплицу.");
            return false;
        }
        QStringList labels;
        for (const auto& entry : entries)
            labels << QString::fromUtf8(entry.name.c_str()) + " — " + QString::fromUtf8(entry.data_directory.c_str());
        bool ok = false;
        const QString selected_entry = QInputDialog::getItem(&window, "Продолжить работу",
            "Выберите теплицу для восстановления:", labels, 0, false, &ok);
        if (!ok) return false;
        if (const int index = labels.indexOf(selected_entry);
            index < 0 || !StartupController::load_source_folder(window, QString::fromUtf8(entries[static_cast<std::size_t>(index)].data_directory.c_str()))) {
            QMessageBox::warning(&window, "Не удалось продолжить работу",
                "Не удалось восстановить выбранную теплицу. Проверьте доступность папки и файлов, затем повторите запуск.");
            return false;
        }
        if (!StaffController::select_operator_dialog(window, true)) return false;
        window.start_simulation_timer();
        window.state().runtime.auto_save_manager_.start(5000, [&window]() { PersistenceController::save_current_data(window, false); });
        window.log("Работа продолжена из сохранённых данных.");
        if (window.state().model.sys_log_) window.state().model.sys_log_->log("Продолжена работа с ранее сохранённой теплицей.");
        return true;
    }

    return false;
}

bool StartupController::create_initial_farm_without_files(MainWindowCore& window) {
    QDialog dialog(&window);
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
    const QRegularExpressionValidator greenhouse_name_validator(
        QRegularExpression("^[А-Яа-яЁё0-9\\s-]{1,40}$"), &dialog);
    first.setValidator(&cyrillic_validator); last.setValidator(&cyrillic_validator); middle.setValidator(&cyrillic_validator);
    greenhouse_name.setValidator(&greenhouse_name_validator);
    greenhouse_name.setMaxLength(40);
    login.setValidator(make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[A-Za-z0-9_.-]{3,20}$"), &login));
    login.setMaxLength(20);
    password.setEchoMode(QLineEdit::Password);
    password.setMaxLength(50);
    password.setPlaceholderText("8–50 символов: латиница, цифры, !@#$%^&*()_+=.,:;?-");
    password_confirm.setEchoMode(QLineEdit::Password);
    password_confirm.setMaxLength(50);
    QSpinBox birth;
    // Как и в форме добавления персонала, не ограничиваем ввод диапазоном:
    // неверное значение должно быть явно отклонено с сообщением, а не исправлено Qt.
    birth.setRange(1, 9999);
    birth.setValue(std::min(1985, QDate::currentDate().year() - 18));
    birth.setToolTip(QString("Допустимый год: 1950–%1 (не менее 18 лет по текущему календарному году).")
        .arg(QDate::currentDate().year() - 18));
    QDoubleSpinBox capacity;
    capacity.setRange(1.0, 1000000.0); capacity.setDecimals(1); capacity.setValue(1000.0); capacity.setSuffix(" кг");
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
    QLabel greenhouse_limits("Ограничения теплицы: 5–50 м в длину и 5–30 м в ширину; максимум 40 грядок и 30 единиц оборудования.");
    greenhouse_limits.setWordWrap(true);
    form.addRow(&greenhouse_limits);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form.addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    while (dialog.exec() == QDialog::Accepted) {
    if (!validate_initial_farm_form(&window,
            {first, last, middle, login, password, password_confirm, greenhouse_name, birth})) continue;

    return create_initial_farm_from_form(window, window.state(),
        {first, last, middle, login, password, password_confirm, greenhouse_name, birth},
        greenhouse_length.value(), greenhouse_width.value(), capacity.value());
    }
    return false;
}

namespace {

bool validate_shared_greenhouse_files(const MainWindowState& state, QString* error) {
    const QString& humans_path = state.paths.farm_humans_path_;
    const QString& plants_path = state.paths.farm_plants_path_;
    const QString& state_path = state.paths.farm_state_path_;
    return validate_text_file(humans_path, {"[HUMAN]", "[/HUMAN]"}, false, error) &&
        validate_section_file(humans_path, "[HUMAN]", "[/HUMAN]", error) &&
        validate_numeric_fields(humans_path,
            {"birth", "start_year", "exp", "worked_hours", "access"}, error) &&
        validate_text_file(plants_path, {}, false, error) &&
        validate_section_file(plants_path, "[TYPE]", "[/TYPE]", error) &&
        validate_numeric_fields(plants_path,
            {"temp", "hum", "water", "speed", "occupied_area", "optimal_light"}, error) &&
        validate_text_file(state_path, {"capacity=", "total_hours=", "speed="}, false, error) &&
        validate_numeric_fields(state_path,
            {"capacity", "total_hours", "speed", "warehouse_count", "order_count"}, error);
}

void set_operator_session(MainWindowState& state, const QString& operator_name) {
    state.model.current_operator_name_ = operator_name;
    if (state.widgets.operator_label_) {
        state.widgets.operator_label_->setText(operator_name.isEmpty()
            ? QStringLiteral("Текущий оператор: Не выбран")
            : QStringLiteral("Текущий оператор: ") + operator_name);
    }
}

bool load_staff_records(const MainWindowState& state,
                        QWidget* dialog_parent,
                        std::vector<std::unique_ptr<Human>>& loaded_humans,
                        std::size_t& operator_count,
                        std::size_t& agronomist_count) {
    auto collection = Human_loader::load(
        state.paths.farm_humans_path_.toUtf8().toStdString());
    loaded_humans.reserve(collection.size());
    for (auto& human : collection) {
        if (human) loaded_humans.push_back(std::move(human));
    }
    if (loaded_humans.empty()) {
        QMessageBox::warning(dialog_parent, "Пустой файл персонала",
            "Файл people/humans.txt обязателен и должен содержать сотрудников. Запуск остановлен.");
        return false;
    }
    const auto counts = count_staff(loaded_humans);
    operator_count = counts.first;
    agronomist_count = counts.second;
    if (operator_count == 0) {
        QMessageBox::warning(dialog_parent, "Нет операторов",
            "В файле humans.txt этой теплицы не найден ни один сотрудник с role=Operator.");
        return false;
    }
    return true;
}

void restore_loaded_operator_session(MainWindowState& state, const QString& previous_operator) {
    bool restored_operator = false;
    if (!previous_operator.isEmpty()) {
        const QString previous_name_key = previous_operator.simplified().toCaseFolded();
        const bool operator_is_in_staff = std::any_of(state.model.humans_.begin(),
            state.model.humans_.end(), [&previous_name_key](const std::unique_ptr<Human>& person) {
                return person && person->get_role() == "Operator" &&
                    QString::fromStdString(person->get_full_name()).simplified().toCaseFolded() == previous_name_key;
            });
        const QString auth_path = QDir(state.paths.farm_data_directory_).filePath("auth.txt");
        const Authorization_manager authorization(auth_path.toUtf8().toStdString());
        restored_operator = operator_is_in_staff && authorization.has_account(
            previous_operator.toUtf8().toStdString());
    }
    set_operator_session(state, restored_operator ? previous_operator : QString());
}

} // namespace

bool StartupController::load_source_folder(MainWindowCore& window, const QString& dir) {
    if (!validate_source_folder(&window, dir)) return false;
    const QString previous_directory = window.state().paths.current_save_folder_;
    const QString previous_operator = window.state().model.current_operator_name_;
    if (!previous_directory.isEmpty() && previous_directory != dir)
        PersistenceController::save_current_data(window, false);

    const auto restore_operator_session = [&window, &previous_operator]() {
        set_operator_session(window.state(), previous_operator);
    };

    const QString previous_farm_data_directory = window.state().paths.farm_data_directory_;
    const QString previous_humans_path = window.state().paths.farm_humans_path_;
    const QString previous_state_path = window.state().paths.farm_state_path_;
    const auto restore_shared_paths = [&window, &previous_farm_data_directory, &previous_humans_path, &previous_state_path]() {
        window.state().paths.farm_data_directory_ = previous_farm_data_directory;
        window.state().paths.farm_humans_path_ = previous_humans_path;
        window.state().paths.farm_state_path_ = previous_state_path;
    };
    if (QString path_setup_error; !configure_greenhouse_shared_files(window.state(), dir, &path_setup_error)) {
        restore_shared_paths();
        QMessageBox::warning(&window, "Ошибка подготовки системных файлов", path_setup_error);
        return false;
    }
    if (!ensure_shared_human_file(&window, window.state(), dir)) {
        restore_shared_paths();
        return false;
    }
    if (QString shared_error; !validate_shared_greenhouse_files(window.state(), &shared_error)) {
        restore_shared_paths();
        QMessageBox::warning(&window, "Проверка системных файлов не пройдена",
            "Загрузка остановлена, чтобы не использовать повреждённые данные этой теплицы.\n\n" + shared_error);
        return false;
    }

    try {
        activate_greenhouse_directory(window.state(), dir);

        if (!QFileInfo::exists(window.state().paths.farm_plants_path_)) {
            throw File_open_exception(window.state().paths.farm_plants_path_.toUtf8().toStdString(), "reading");
        }
        window.state().model.file_manager_.load_plant_types(window.state().paths.farm_plants_path_.toUtf8().toStdString());
        if (window.state().model.file_manager_.get_plant_types().empty())
            throw Invalid_argument_exception("plant_types", "Справочник культур пуст или не содержит корректных записей [TYPE].");
        load_greenhouse_configuration(*window.state().model.greenhouse_, dir);
        window.state().model.file_manager_.load_all(dir.toUtf8().toStdString(), *window.state().model.greenhouse_,
            window.state().model.storage_, window.state().model.time_manager_);
        window.state().paths.current_save_folder_ = dir;
        restore_legacy_plant_visuals(window.state());
        PersistenceController::load_schedule_data(window);
        preload_bed_visuals(window.state());

        std::vector<std::unique_ptr<Human>> loaded_humans;
        std::size_t operator_count = 0;
        std::size_t agronomist_count = 0;
        if (!load_staff_records(window.state(), &window, loaded_humans, operator_count, agronomist_count)) {
            restore_operator_session();
            return false;
        }
        PersistenceController::load_farm_shared_state(window);
        // Заменяем персонал, а не дописываем его к старому списку:
        // повторные загрузки не должны оставлять дубликаты сотрудников.
        window.state().model.humans_ = std::move(loaded_humans);

        if (!window.state().model.greenhouse_manager_.save_manifest(
                window.state().paths.greenhouse_registry_path_.toUtf8().toStdString())) {
            throw File_open_exception(window.state().paths.greenhouse_registry_path_.toUtf8().toStdString(), "writing greenhouse registry");
        }
        // Сохраняем активную сессию только если оператор присутствует в штате
        // выбранной теплицы и его учётная запись существует.
        restore_loaded_operator_session(window.state(), previous_operator);
        window.refresh_all_views();
        if (window.state().model.sys_log_) {
            window.state().model.sys_log_->log("Загружена папка исходных данных: " + dir.toUtf8().toStdString());
            window.state().model.sys_log_->log("Загружено сотрудников: " + std::to_string(window.state().model.humans_.size()) +
                ", операторов: " + std::to_string(operator_count) +
                ", агрономов: " + std::to_string(agronomist_count));
        }
        window.log(QString("Исходные данные загружены. Персонал: %1, операторы: %2, агрономы: %3.")
            .arg(window.state().model.humans_.size()).arg(operator_count).arg(agronomist_count));
        return true;
    } catch (const Greenhouse_exception& error) {
        restore_shared_paths();
        restore_operator_session();
        window.handle_exception(error, "Загрузка исходных данных из " + dir);
        return false;
    } catch (const std::filesystem::filesystem_error& error) {
        restore_shared_paths();
        restore_operator_session();
        window.handle_exception(error, "Загрузка исходных данных из " + dir);
        return false;
    } catch (const std::invalid_argument& error) {
        restore_shared_paths();
        restore_operator_session();
        window.handle_exception(error, "Некорректные данные при загрузке из " + dir);
        return false;
    } catch (const std::out_of_range& error) {
        restore_shared_paths();
        restore_operator_session();
        window.handle_exception(error, "Числовое значение вне диапазона при загрузке из " + dir);
        return false;
    }
}

void StartupController::recover_after_unhandled_error(MainWindowCore& window, const QString& message) {
    if (window.state().model.sys_log_) {
        window.state().model.sys_log_->log("Перехвачена ошибка интерфейса: " + message.toUtf8().toStdString());
    }
    const QString checkpoint = window.state().paths.current_save_folder_;
    if (checkpoint.isEmpty()) {
        QMessageBox::warning(&window, "Ошибка обработана",
            "Программа продолжит работу. Сохранённая контрольная точка ещё не создана, поэтому автоматический откат данных невозможен.\n\n" + message);
        return;
    }
    if (!window.begin_recovery()) return;
    const bool restored = StartupController::load_source_folder(window, checkpoint);
    window.end_recovery();
    if (restored) {
        window.refresh_all_views();
        QMessageBox::warning(&window, "Операция отменена",
            "Произошла ошибка. Данные восстановлены из последней сохранённой контрольной точки.\n\n" + message);
        if (window.state().model.sys_log_) window.state().model.sys_log_->log("Состояние восстановлено из последней контрольной точки.");
        return;
    }
    QMessageBox::critical(&window, "Ошибка обработана",
        "Программа не завершена, но восстановить последнюю контрольную точку не удалось. Не выполняйте новые изменения до проверки файлов данных.\n\n" + message);
}

void StartupController::on_load_all_clicked(MainWindowCore& window) {
    const QString dir = QFileDialog::getExistingDirectory(
        &window, "Выберите папку с исходными данными", window.state().paths.current_save_folder_);
    if (dir.isEmpty()) return;

    const QString previous_directory = window.state().paths.current_save_folder_;
    const QString previous_operator = window.state().model.current_operator_name_;
    if (!StartupController::load_source_folder(window, dir)) return;
    if (const bool existing_session_restored = !previous_operator.isEmpty() &&
            window.state().model.current_operator_name_ == previous_operator;
        !existing_session_restored && !StaffController::select_operator_dialog(window, false)) {
        if (!previous_directory.isEmpty()) {
            StartupController::load_source_folder(window, previous_directory);
            window.state().model.current_operator_name_ = previous_operator;
            if (window.state().widgets.operator_label_)
                window.state().widgets.operator_label_->setText("Текущий оператор: " + previous_operator);
        }
        QMessageBox::warning(&window, "Оператор не выбран", "Переключение отменено; предыдущая теплица восстановлена.");
        return;
    }
    window.log("Данные повторно загружены. Оператор: " + window.state().model.current_operator_name_);
    if (window.state().model.sys_log_) window.state().model.sys_log_->log("Повторная загрузка исходных данных: " + dir.toUtf8().toStdString());
}

void StartupController::on_create_greenhouse_clicked(MainWindowCore& window) {
    QDialog details(&window);
    details.setWindowTitle("Параметры новой теплицы");
    details.setMinimumWidth(500);
    details.setStyleSheet("QDialog { background: #f5f9f5; } QLabel { color: #304b37; } QDoubleSpinBox, QLineEdit { min-height: 34px; padding: 5px 9px; border: 1px solid #cbd9ce; border-radius: 7px; background: white; } QDialogButtonBox QPushButton { min-width: 100px; min-height: 36px; border-radius: 8px; background: #e7f0e8; font-weight: 600; }");
    auto* form = make_parent_owned<QFormLayout>(&details);
    form->setContentsMargins(22, 22, 22, 18);
    form->setHorizontalSpacing(18);
    form->setVerticalSpacing(12);
    auto* name_edit = make_parent_owned<QLineEdit>("Новая теплица", &details);
    name_edit->setMaxLength(40);
    name_edit->setValidator(make_parent_owned<QRegularExpressionValidator>(
        QRegularExpression("^[А-Яа-яЁё0-9\\s-]{1,40}$"), name_edit));
    auto make_dimension = [&details](double value, double minimum, double maximum) {
        auto* spin = make_parent_owned<QDoubleSpinBox>(&details);
        spin->setRange(minimum, maximum);
        spin->setDecimals(1);
        spin->setValue(value);
        spin->setSuffix(" м");
        return spin;
    };
    auto* length_spin = make_dimension(20.0, 5.0, 50.0);
    auto* width_spin = make_dimension(10.0, 5.0, 30.0);
    auto* energy_spin = make_parent_owned<QDoubleSpinBox>(&details);
    energy_spin->setRange(100.0, 1000000.0);
    energy_spin->setDecimals(1);
    energy_spin->setValue(10000.0);
    energy_spin->setSuffix(" ед.");
    form->addRow("Название:", name_edit);
    form->addRow("Длина:", length_spin);
    form->addRow("Ширина:", width_spin);
    form->addRow("Энергетический лимит (100–1 000 000 ед.):", energy_spin);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &details);
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &details, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &details, &QDialog::reject);
    if (details.exec() != QDialog::Accepted) return;
    const QString name = name_edit->text().trimmed();
    if (name.isEmpty() || !QRegularExpression("^[А-Яа-яЁё0-9\\s-]+$").match(name).hasMatch()) {
        QMessageBox::warning(&window, "Недопустимое название", "Введите название из русских букв, цифр, пробелов или дефиса.");
        return;
    }
#ifdef GREENHOUSE_PROJECT_DIR
    const QString project_root = QString::fromUtf8(GREENHOUSE_PROJECT_DIR);
#else
    const QString project_root = QCoreApplication::applicationDirPath();
#endif
    const QString parent = QDir(project_root).filePath("project_data/greenhouses");
    QString dir;
    if (!create_greenhouse_directory(&window, parent, name, &dir)) return;
    if (!write_empty_greenhouse_files(dir, name, length_spin->value(), width_spin->value(),
                                      energy_spin->value())) {
        QDir(dir).removeRecursively();
        QMessageBox::warning(&window, "Ошибка создания", "Не удалось корректно создать полный набор пустых файлов новой теплицы.");
        return;
    }
    const QString active_auth = QDir(window.state().paths.farm_data_directory_).filePath("auth.txt");
    const std::string current_operator = window.state().model.current_operator_name_.toUtf8().toStdString();
    try {
        Collection<std::unique_ptr<Human>> owner_record;
        if (!current_operator.empty() && QFileInfo::exists(window.state().paths.farm_humans_path_)) {
            auto existing_people = Human_loader::load(window.state().paths.farm_humans_path_.toUtf8().toStdString());
            for (auto& person : existing_people) {
                if (person && person->get_full_name() == current_operator)
                    owner_record.push_back(std::move(person));
            }
        }
        if (owner_record.size() != 1 || !QFileInfo::exists(active_auth) ||
            !QFile::copy(active_auth, QDir(dir).filePath("auth.txt"))) {
            QDir(dir).removeRecursively();
            QMessageBox::warning(&window, "Ошибка создания", "Не удалось подготовить отдельную учётную запись владельца новой теплицы.");
            return;
        }
        Human_loader::save(QDir(dir).filePath("humans.txt").toUtf8().toStdString(), owner_record);
    } catch (const Greenhouse_exception& error) {
        QDir(dir).removeRecursively();
        QMessageBox::warning(&window, "Ошибка создания", QString::fromUtf8(error.what()));
        return;
    }
    if (!window.state().model.greenhouse_manager_.add_greenhouse(name.toUtf8().toStdString(), dir.toUtf8().toStdString())) {
        QDir(dir).removeRecursively();
        QMessageBox::warning(&window, "Ошибка", "Не удалось добавить теплицу в реестр.");
        return;
    }
    if (const auto new_greenhouse_index = window.state().model.greenhouse_manager_.all().size() - 1;
        current_operator.empty() ||
        !window.state().model.greenhouse_manager_.assign_owner(new_greenhouse_index, current_operator)) {
        QMessageBox::warning(&window, "Ошибка назначения владельца", "Не удалось закрепить новую теплицу за текущим оператором.");
        return;
    }
    if (!window.state().model.greenhouse_manager_.save_manifest(window.state().paths.greenhouse_registry_path_.toUtf8().toStdString())) {
        QMessageBox::warning(&window, "Ошибка сохранения каталога", "Файлы теплицы созданы, но каталог теплиц не удалось сохранить. Проверьте права доступа к системной папке.");
        return;
    }
    window.log("Создана пустая теплица: " + name);
    if (window.state().model.sys_log_) window.state().model.sys_log_->log("Создана пустая теплица: " + dir.toUtf8().toStdString());
    QMessageBox::information(&window, "Теплица создана",
        "Создана пустая теплица без грядок, растений, оборудования и запасов.\nПапка сохранения:\n" + dir +
        "\n\nЧтобы начать работу с ней, выберите её в каталоге теплиц.");
}

void StartupController::on_switch_greenhouse_clicked(MainWindowCore& window) {
    QDialog dialog(&window);
    dialog.setWindowTitle("Каталог теплиц");
    dialog.resize(760, 420);
    auto* layout = make_parent_owned<QVBoxLayout>(&dialog);
    layout->addWidget(make_parent_owned<QLabel>("Выберите теплицу для работы. Удаление убирает её из каталога, но не стирает файлы с диска.", &dialog));
    auto* list = make_parent_owned<QListWidget>(&dialog);
    layout->addWidget(list);
    auto refresh_list = [&window, list]() {
        list->clear();
        const auto& entries_now = window.state().model.greenhouse_manager_.all();
        for (std::size_t i = 0; i < entries_now.size(); ++i) {
            QString label = QString::fromStdString(entries_now[i].name + " — " + entries_now[i].data_directory);
            if (!entries_now[i].owner_operator.empty())
                label += "\nЗакреплена за: " + QString::fromStdString(entries_now[i].owner_operator);
            else label += "\nВладелец ещё не назначен";
            if (i == window.state().model.greenhouse_manager_.active_index()) label += " (текущая)";
            auto* item = make_parent_owned<QListWidgetItem>(label, list);
            item->setData(Qt::UserRole, static_cast<qulonglong>(i));
        }
    };
    refresh_list();
    auto* buttons = make_parent_owned<QHBoxLayout>();
    auto* select_button = make_parent_owned<QPushButton>("Переключиться", &dialog);
    auto* delete_button = make_parent_owned<QPushButton>("Удалить из каталога", &dialog);
    auto* close_button = make_parent_owned<QPushButton>("Закрыть", &dialog);
    buttons->addWidget(select_button);
    buttons->addWidget(delete_button);
    buttons->addStretch();
    buttons->addWidget(close_button);
    layout->addLayout(buttons);

    QObject::connect(close_button, &QPushButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(delete_button, &QPushButton::clicked, &dialog, [&window, list, refresh_list]() {
        window.delete_greenhouse_from_catalog(list, refresh_list);
    });
    QObject::connect(select_button, &QPushButton::clicked, &dialog, [&window, list, &dialog]() {
        window.select_greenhouse_from_catalog(list, &dialog,
            [&window](const QString& directory) { return StartupController::load_source_folder(window, directory); },
            [&window](bool is_startup) { return StaffController::select_operator_dialog(window, is_startup); });
    });
    dialog.exec();
}
