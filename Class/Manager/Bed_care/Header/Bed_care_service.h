#pragma once
#include <cstddef>
#include <vector>
#include <functional>
#include "Class/Base/Header/Bed.h"
#include "Class/Base/Header/Storage.h"

class Bed_care_service {
public:
    void water_bed(Bed& bed, double amount) const;
    void fertilize_bed(Bed& bed, double ph_delta) const;
    std::size_t collect_mature(Bed& bed, Storage& storage, double amount_per_plant,
        const std::function<void(Plant*)>& before_remove = {}) const;
    std::size_t remove_dead(Bed& bed, const std::function<void(Plant*)>& before_remove = {}) const;
    void water_plant(Bed& bed, Plant& plant, double moisture_delta) const;
    void fertilize_plant(Bed& bed, Plant& plant, double health_delta, double readiness_delta) const;
    void collect_plant(Bed& bed, std::size_t index, Storage& storage, double amount,
        const std::function<void(Plant*)>& before_remove = {}) const;
};
