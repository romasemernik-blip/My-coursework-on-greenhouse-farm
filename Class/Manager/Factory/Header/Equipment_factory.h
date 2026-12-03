#pragma once
#include <memory>
#include <string>
#include <string_view>
#include "Class/Base/Header/Equipment.h"

class Equipment_factory {
public:
    std::unique_ptr<Equipment> create(std::string_view type, std::string_view name,
        double energy, double brightness, double spectrum, double resource, double consumption) const;
};
