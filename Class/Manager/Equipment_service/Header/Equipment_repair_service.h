#pragma once
#include <string>
#include <vector>
#include "Class/Base/Header/Equipment.h"

class Equipment_repair_service {
public:
    bool is_agronomist_busy(const std::string& name, const std::vector<Equipment*>& equipment) const noexcept;
    void start_repair(Equipment& equipment, const std::string& agronomist_name,
                      const std::vector<Equipment*>& all_equipment, double duration_hours = 8.0) const;
};
