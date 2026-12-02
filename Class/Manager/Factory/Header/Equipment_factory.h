#pragma once
#include <memory>
#include <string>
#include "Class/Base/Header/Equipment.h"

class Equipment_factory {
public:
    std::unique_ptr<Equipment> create(const std::string& type, const std::string& name,
        double energy, double brightness, double spectrum, double resource, double consumption) const;
};
