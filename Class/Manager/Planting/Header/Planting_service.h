#pragma once
#include <cstddef>
#include <string>
#include <vector>
#include "Class/Base/Header/Bed.h"
#include "Class/Manager/File_manager/Header/Plant_type_data.h"

class Planting_service {
public:
    static constexpr double plant_footprint_area = 0.25;
    std::size_t maximum_capacity(const Bed& bed) const noexcept;
    std::vector<Plant*> plant(Bed& bed, const Plant_type_data& type, std::size_t count,
               const std::string& agronomist_name, std::size_t preferred_slot = 0) const;
};
