#include "Class/Manager/Equipment_service/Header/Equipment_repair_service.h"
#include "Class/Exception/Header/All_exception.h"
#include <algorithm>

bool Equipment_repair_service::is_agronomist_busy(const std::string& name,
        const std::vector<Equipment*>& equipment) const noexcept {
    if (name.empty()) return false;
    return std::any_of(equipment.begin(), equipment.end(), [&name](const Equipment* item) {
        if (!item || !item->get_repair_in_progress()) return false;
        if (const auto& assigned = item->get_repair_agronomists();
            std::find(assigned.begin(), assigned.end(), name) != assigned.end()) {
            return true;
        }
        return false;
    });
}

void Equipment_repair_service::start_repair(Equipment& equipment, const std::string& name,
        const std::vector<Equipment*>& all_equipment, double duration_hours) const {
    if (equipment.get_repair_in_progress()) {
        if (const auto& assigned = equipment.get_repair_agronomists();
            std::find(assigned.begin(), assigned.end(), name) != assigned.end()) return;
        if (is_agronomist_busy(name, all_equipment))
            throw Invalid_argument_exception("agronomist", "Агроном уже выполняет другую задачу и не может быть назначен на ещё один ремонт.");
        equipment.add_repair_agronomist(name);
        return;
    }
    if (is_agronomist_busy(name, all_equipment))
        throw Invalid_argument_exception("agronomist", "Агроном уже выполняет другую задачу и не может начать новый ремонт.");
    equipment.start_repair(name, duration_hours);
}
