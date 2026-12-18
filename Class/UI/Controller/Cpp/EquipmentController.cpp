#include "Class/UI/Header/Qt_owned_factory.h"
#include "Class/UI/Header/MainWindow.h"
#include "Class/UI/Header/MainWindow_runtime_support.h"
#include "Class/Manager/File_manager/Header/Storage_loader.h"
#include "Class/Manager/File_manager/Header/Human_loader.h"
#include "Class/Exception/Header/All_exception.h"
#include "Class/Inheritor/Weather/Header/Clear.h"
#include "Class/Inheritor/Weather/Header/Rain.h"
#include "Class/Inheritor/Weather/Header/Storm.h"
#include "Class/Inheritor/Weather/Header/Snow.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Air_conditioner.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_regulator.h"
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/CO2_generator.h" 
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
#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Solar_panel.h"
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
#include "Class/UI/Controller/Header/EquipmentController.h"

namespace {
template <typename IsBusy>
QStringList eligible_repair_agronomists(const std::vector<std::unique_ptr<Human>>& humans,
        const Equipment& equipment, IsBusy&& is_busy) {
    QStringList names;
    const auto& assigned = equipment.get_repair_agronomists();
    for (const auto& person : humans) {
        if (!person || person->get_role() != "Agronomist") continue;
        const std::string full_name = person->get_full_name();
        const bool already_assigned = std::find(assigned.begin(), assigned.end(), full_name) != assigned.end();
        if (already_assigned || !is_busy(full_name)) names << QString::fromStdString(full_name);
    }
    return names;
}

QStringList checked_repair_agronomists(const QListWidget& list) {
    QStringList selected;
    for (const QListWidgetItem* item : list.selectedItems()) {
        if (item) selected << item->data(Qt::UserRole).toString();
    }
    return selected;
}

void set_equipment_field_visible(const QFormLayout& form, QWidget* field, bool visible) {
    field->setVisible(visible);
    if (QWidget* label = form.labelForField(field)) label->setVisible(visible);
}

void update_equipment_parameter_fields(const QFormLayout& form, const QComboBox& type_box,
        QDoubleSpinBox& brightness, QDoubleSpinBox& spectrum,
        QDoubleSpinBox& resource, QDoubleSpinBox& consumption) {
    const QString type = type_box.currentData().toString();
    const bool is_lighting = type == "Lighting";
    const bool is_air_conditioner = type == "Air_conditioner";
    const bool is_co2_regulator = type == "CO2_regulator";
    const bool is_co2_generator = type == "CO2_generator";
    const bool is_consumable = type == "Watering_equipment" || type == "Fertilizer_equipment" || type == "Soil_conditioner_equipment";
    set_equipment_field_visible(form, &brightness, is_lighting || is_air_conditioner);
    set_equipment_field_visible(form, &spectrum, is_lighting);
    // Начальные остатки расходников не задаются. Поле ресурса здесь только для целевого CO₂.
    set_equipment_field_visible(form, &resource, is_co2_regulator);
    set_equipment_field_visible(form, &consumption, is_consumable || is_co2_generator);
    consumption.setRange(0.01, 1000000.0);
    consumption.setValue(1.0);
    consumption.setSuffix(" кг");
    if (is_air_conditioner) {
        brightness.setRange(5.0, 40.0);
        brightness.setValue(22.0);
        brightness.setSuffix(" °C");
        if (QLabel* label = qobject_cast<QLabel*>(form.labelForField(&brightness))) label->setText("Целевая температура:");
    } else {
        brightness.setRange(0.0, 100.0);
        brightness.setValue(80.0);
        brightness.setSuffix(" %");
        if (QLabel* label = qobject_cast<QLabel*>(form.labelForField(&brightness))) label->setText("Яркость:");
    }
    if (is_co2_generator) {
        consumption.setRange(1.0, 1000.0);
        consumption.setValue(80.0);
        consumption.setSuffix(" ppm/ч");
        if (QLabel* label = qobject_cast<QLabel*>(form.labelForField(&consumption))) label->setText("Производительность:");
    } else if (is_co2_regulator) {
        resource.setRange(300.0, 2000.0);
        resource.setValue(800.0);
        resource.setSuffix(" ppm");
        if (QLabel* label = qobject_cast<QLabel*>(form.labelForField(&resource))) label->setText("Целевой уровень CO₂:");
    }

    const bool watering = type == "Watering_equipment";
    const bool acidifier = type == "Soil_conditioner_equipment";
    QString resource_label = "Запас удобрений (кг):";
    QString consumption_label = "Расход удобрений (кг):";
    if (watering) {
        resource_label = "Запас воды (л):";
        consumption_label = "Расход воды за полив (л):";
        consumption.setSuffix(" л");
    } else if (acidifier) {
        resource_label = "Запас раствора pH (кг):";
        consumption_label = "Раствор за обработку (кг):";
    }
    if (QLabel* label = qobject_cast<QLabel*>(form.labelForField(&resource)))
        label->setText(is_co2_regulator ? "Целевой уровень CO₂:" : resource_label);
    if (QLabel* label = qobject_cast<QLabel*>(form.labelForField(&consumption)))
        label->setText(is_co2_generator ? "Производительность:" : consumption_label);
}
}

void EquipmentController::on_add_equipment_clicked(MainWindowCore& window) {
    if (!window.state().model.greenhouse_) return;
    // В диалоге показываются только те типы оборудования, для которых в проекте
    // существуют конкретные (не абстрактные) классы и загрузчик файлов.
    QDialog dialog(&window);
    dialog.setWindowTitle("Добавление оборудования");
    dialog.setMinimumWidth(460);

    auto* form = make_parent_owned<QFormLayout>(&dialog);
    auto* type_box = make_parent_owned<QComboBox>(&dialog);
    type_box->addItem("Осветительная лампа", "Lighting");
    type_box->addItem("Кондиционер грядок", "Air_conditioner");
    type_box->addItem("Генератор CO₂", "CO2_generator");
    type_box->addItem("Регулятор CO₂", "CO2_regulator");
    type_box->addItem("Вентиляционная установка", "Ventilation_equipment");
    type_box->addItem("Солнечная панель", "Solar_panel");
    type_box->addItem("Система полива", "Watering_equipment");
    type_box->addItem("Система внесения удобрений", "Fertilizer_equipment");
    type_box->addItem("Регулятор кислотности", "Soil_conditioner_equipment");

    auto* name_edit = make_parent_owned<QLineEdit>(&dialog);
    name_edit->setPlaceholderText("Введите название оборудования");
    name_edit->setValidator(make_parent_owned<QRegularExpressionValidator>(QRegularExpression("^[А-Яа-яЁё0-9 _-]*$"), name_edit));

    auto* energy_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    energy_spin->setRange(0.0, 1000000.0);
    energy_spin->setDecimals(2);
    energy_spin->setValue(50.0);
    energy_spin->setSuffix(" ед.");

    // Параметры осветительного оборудования.
    auto* brightness_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    brightness_spin->setRange(0.0, 100.0);
    brightness_spin->setDecimals(1);
    brightness_spin->setValue(80.0);
    brightness_spin->setSuffix(" %");

    auto* spectrum_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    spectrum_spin->setRange(380.0, 780.0);
    spectrum_spin->setDecimals(0);
    spectrum_spin->setValue(550.0);
    spectrum_spin->setSuffix(" нм");

    // Параметры устройств, расходующих запас воды или удобрений.
    auto* resource_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    resource_spin->setRange(0.0, 1000000000.0);
    resource_spin->setDecimals(2);
    resource_spin->setValue(100.0);

    auto* consumption_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    consumption_spin->setRange(0.01, 1000000.0);
    consumption_spin->setDecimals(2);
    consumption_spin->setValue(1.0);
    auto* generation_spin = make_parent_owned<QDoubleSpinBox>(&dialog);
    generation_spin->setRange(0.1, 1000000.0);
    generation_spin->setDecimals(1);
    generation_spin->setValue(25.0);
    generation_spin->setSuffix(" ед./ч");

    form->addRow("Тип оборудования:", type_box);
    form->addRow("Название:", name_edit);
    form->addRow("Энергопотребление:", energy_spin);
    form->addRow("Яркость:", brightness_spin);
    form->addRow("Спектр излучения:", spectrum_spin);
    form->addRow("Целевой уровень / запас:", resource_spin);
    form->addRow("Расход на операцию / растение:", consumption_spin);
    form->addRow("Выработка энергии:", generation_spin);

    const auto update_parameter_fields = [form, type_box, brightness_spin, spectrum_spin,
                                         resource_spin, consumption_spin, generation_spin]() {
        update_equipment_parameter_fields(*form, *type_box, *brightness_spin,
            *spectrum_spin, *resource_spin, *consumption_spin);
        const bool solar = type_box->currentData().toString() == "Solar_panel";
        generation_spin->setVisible(solar);
        if (QWidget* label = form->labelForField(generation_spin)) label->setVisible(solar);
    };
    QObject::connect(type_box, QOverload<int>::of(&QComboBox::currentIndexChanged),
            &dialog, [update_parameter_fields](int) { update_parameter_fields(); });
    update_parameter_fields();

    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         Qt::Horizontal, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Создать");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);

    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, name_edit]() {
        if (name_edit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Не указано название",
                                 "Введите название оборудования.");
            name_edit->setFocus();
            return;
        }
        dialog.accept();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    try {
        const QString type = type_box->currentData().toString();
        const std::string name = name_edit->text().trimmed().toUtf8().toStdString();
        const double energy = energy_spin->value();
        Equipment_factory equipment_factory;
        const double generation_rate = type == "Solar_panel" ? generation_spin->value() : consumption_spin->value();
        auto new_equipment = equipment_factory.create(type.toUtf8().toStdString(), name, energy,
            brightness_spin->value(), spectrum_spin->value(),
            type == "CO2_regulator" ? resource_spin->value() : 0.0, generation_rate);

        const QString display_type = type_box->currentText();
        window.state().model.greenhouse_->add_equipment(std::move(new_equipment));
        window.refresh_equipment_view();
        window.log(QString("Добавлено оборудование: %1 (%2).").arg(name_edit->text().trimmed(), display_type));
        window.log_business_action(QString("Добавлено оборудование: %1 (%2)").arg(name_edit->text().trimmed(), display_type), "Администратор");
        if (window.state().model.sys_log_) {
            window.state().model.sys_log_->log("Добавлено оборудование: " + name + " (" + type.toUtf8().toStdString() + ").");
        }

        // Если исходная папка уже выбрана, обновляем equipment.txt сразу.
        // Изменение немедленно фиксируется в активной теплице.
        if (!window.state().paths.current_save_folder_.isEmpty()) {
            window.state().model.file_manager_.save_equipment(
                QDir(window.state().paths.current_save_folder_).filePath("equipment.txt").toUtf8().toStdString(),
                window.state().model.greenhouse_->get_equipment_collection());
        }
    } catch (const Greenhouse_exception& error) {
        window.handle_exception(error, "Добавление оборудования");
    } catch (const std::filesystem::filesystem_error& error) {
        window.handle_exception(error, "Добавление оборудования: ошибка пути");
    }
}

void EquipmentController::on_repair_equipment_clicked(MainWindowCore& window) {
    if (window.state().widgets.equipment_list_widget_->currentRow() < 0) {
        QMessageBox::information(&window, "Ремонт", "Выберите оборудование, которое требуется починить.");
        return;
    }
    const auto index = static_cast<std::size_t>(window.state().widgets.equipment_list_widget_->currentRow());
    if (index >= window.state().model.greenhouse_->get_equipment_count()) return;
    Equipment* equipment = window.state().model.greenhouse_->get_equipment(index);
    if (!equipment->get_is_broken() && equipment->get_wear_level() < 10.0) {
        QMessageBox::information(&window, "Ремонт", "Плановый ремонт доступен при износе от 10%.");
        return;
    }
    const QStringList agronomists = eligible_repair_agronomists(window.state().model.humans_, *equipment,
        [&window](const std::string& name) { return MainWindowRuntimeSupport::is_agronomist_repairing(window.state(), name); });
    if (agronomists.isEmpty()) {
        QMessageBox::warning(&window, "Нет агрономов", "Для ремонта необходимо нанять агронома.");
        return;
    }
    QDialog dialog(&window);
    dialog.setWindowTitle(equipment->get_repair_in_progress() ? "Добавить ремонтников" : "Назначить ремонт");
    auto* layout = make_parent_owned<QVBoxLayout>(&dialog);
    layout->addWidget(make_parent_owned<QLabel>("Нажмите на карточку агронома, чтобы выбрать его. Можно выделить несколько карточек. Выбранные сотрудники будут заняты до завершения ремонта.", &dialog));
    auto* list = make_parent_owned<QListWidget>(&dialog);
    list->setSelectionMode(QAbstractItemView::MultiSelection);
    list->setSpacing(5);
    list->setStyleSheet("QListWidget::item{padding:10px 12px;border:1px solid #cbd8ce;border-radius:7px;margin:2px;background:#f7faf7;} QListWidget::item:selected{background:#dcefe1;color:#183d27;border:2px solid #57936a;}");
    for (const QString& name : agronomists) {
        const auto person = std::find_if(window.state().model.humans_.begin(),
            window.state().model.humans_.end(), [&name](const std::unique_ptr<Human>& human) {
                return human && QString::fromStdString(human->get_full_name()) == name;
            });
        QString details = name;
        if (person != window.state().model.humans_.end()) {
            const auto* agronomist = dynamic_cast<const Agronomist*>(person->get());
            if (agronomist != nullptr) {
                details += QString("\nСтаж: %1 лет · Должность: агроном")
                    .arg(agronomist->get_experience_years());
            }
        }
        auto* item = make_parent_owned<QListWidgetItem>(details, list);
        item->setData(Qt::UserRole, name);
        item->setSizeHint(QSize(0, 62));
        const auto& assigned = equipment->get_repair_agronomists();
        if (std::find(assigned.begin(), assigned.end(), name.toUtf8().toStdString()) != assigned.end())
            item->setSelected(true);
    }
    layout->addWidget(list);
    auto* buttons = make_parent_owned<QDialogButtonBox>(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    const QStringList selected = checked_repair_agronomists(*list);
    if (selected.isEmpty()) {
        QMessageBox::warning(&window, "Не выбраны ремонтники", "Выберите хотя бы одну карточку агронома.");
        return;
    }
    const double spare_parts_per_repair = equipment->get_required_spare_parts();
    const bool repair_was_in_progress = equipment->get_repair_in_progress();
    if (!repair_was_in_progress && window.state().model.storage_.get_amount("Запчасти") + 1e-9 < spare_parts_per_repair) {
        QMessageBox::warning(&window, "Недостаточно запчастей",
            QString("Для ремонта оборудования «%1» требуется %2 кг запчастей. На складе: %3 кг Закажите недостающее количество на вкладке «Заказы».")
                .arg(QString::fromStdString(equipment->get_name()))
                .arg(spare_parts_per_repair, 0, 'f', 2)
                .arg(window.state().model.storage_.get_amount("Запчасти"), 0, 'f', 2));
        return;
    }
    try {
        std::vector<Equipment*> equipment_items;
        for (std::size_t i = 0; i < window.state().model.greenhouse_->get_equipment_count(); ++i) equipment_items.push_back(window.state().model.greenhouse_->get_equipment(i));
        Equipment_repair_service repair_service;
        for (const QString& name : selected)
            repair_service.start_repair(*equipment, name.toUtf8().toStdString(), equipment_items, 8.0);
        if (!repair_was_in_progress && !equipment->get_repair_agronomists().empty() && spare_parts_per_repair > 0.0)
            window.state().model.storage_.remove("Запчасти", spare_parts_per_repair);
        window.refresh_equipment_view();
        window.log(QString("К ремонту оборудования «%1» назначены: %2.").arg(QString::fromStdString(equipment->get_name()), selected.join(", ")));
        window.log_business_action(QString("Начат ремонт оборудования «%1»; ремонтники: %2").arg(QString::fromStdString(equipment->get_name()), selected.join(", ")), "Агроном");
        PersistenceController::save_current_data(window, false);
    } catch (const Greenhouse_exception& error) {
        window.handle_exception(error, "Начало ремонта оборудования");
    } catch (const std::filesystem::filesystem_error& error) {
        window.handle_exception(error, "Начало ремонта оборудования: ошибка пути");
    }
}

void EquipmentController::on_toggle_selected_equipment_clicked(MainWindowCore& window) {
    const int row = window.state().widgets.equipment_list_widget_->currentRow();
    if (row < 0 || static_cast<std::size_t>(row) >= window.state().model.greenhouse_->get_equipment_count()) return;
    Equipment* equipment = window.state().model.greenhouse_->get_equipment(static_cast<std::size_t>(row));
    if (!equipment || (equipment->get_type() != "Lighting" &&
                       equipment->get_type() != "Solar_panel" &&
                       equipment->get_type() != "Sensor" &&
                       equipment->get_type() != "Light_sensor" &&
                       equipment->get_type() != "CO2_sensor")) return;
    try {
        if (equipment->get_is_on()) {
            equipment->turn_off();
        } else {
            if (equipment->get_is_broken() || equipment->get_repair_in_progress()) {
                QMessageBox::warning(&window, "Оборудование недоступно", "Сначала завершите ремонт оборудования.");
                return;
            }
            equipment->turn_on();
        }
        window.refresh_equipment_view();
        PersistenceController::save_current_data(window, false);
        QString label = "Датчик";
        if (equipment->get_type() == "Lighting") label = "Освещение";
        else if (equipment->get_type() == "Solar_panel") label = "Солнечная панель";
        window.log(QString("%1 «%2»: %3")
            .arg(label, QString::fromStdString(equipment->get_name()), equipment->get_is_on() ? "включён" : "выключен"));
    } catch (const Greenhouse_exception& error) {
        window.handle_exception(error, "Переключение солнечной панели");
    }
}
