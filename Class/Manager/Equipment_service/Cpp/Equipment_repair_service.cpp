#include "Class/Manager/Equipment_service/Header/Equipment_repair_service.h"
#include "Class/Exception/Header/All_exception.h"

bool Equipment_repair_service::is_agronomist_busy(const std::string& name,
        const std::vector<Equipment*>& equipment) const noexcept {
    (void)name; (void)equipment;
    // Один агроном может параллельно обслуживать несколько единиц оборудования.
    return false;
}

void Equipment_repair_service::start_repair(Equipment& equipment, const std::string& name,
        const std::vector<Equipment*>& all_equipment, double duration_hours) const {
    (void)all_equipment;
    if (equipment.get_repair_in_progress()) {
        equipment.add_repair_agronomist(name);
        return;
    }
    equipment.start_repair(name, duration_hours);
}
