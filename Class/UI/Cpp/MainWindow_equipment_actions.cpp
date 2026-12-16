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
    for (int index = 0; index < list.count(); ++index) {
        const QListWidgetItem* item = list.item(index);
        if (item && item->checkState() == Qt::Checked) selected << item->text();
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
    const bool is_consumable = type == "Watering_equipment" || type == "Fertilizer_equipment" || type == "Soil_conditioner_equipment";
    set_equipment_field_visible(form, &brightness, is_lighting);
    set_equipment_field_visible(form, &spectrum, is_lighting);
    set_equipment_field_visible(form, &resource, is_consumable);
    set_equipment_field_visible(form, &consumption, is_consumable);

    const bool watering = type == "Watering_equipment";
    const bool acidifier = type == "Soil_conditioner_equipment";
    QString resource_label = "Запас удобрений (кг):";
    QString consumption_label = "Расход удобрений (кг):";
    if (watering) {
        resource_label = "Запас воды (л):";
        consumption_label = "Расход воды за полив (л):";
    } else if (acidifier) {
        resource_label = "Запас раствора pH (кг):";
        consumption_label = "Раствор за обработку (кг):";
    }
    if (QLabel* label = qobject_cast<QLabel*>(form.labelForField(&resource))) label->setText(resource_label);
    if (QLabel* label = qobject_cast<QLabel*>(form.labelForField(&consumption))) label->setText(consumption_label);
}
}









