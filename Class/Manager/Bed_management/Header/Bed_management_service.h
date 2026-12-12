#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include "Class/Base/Header/Greenhouse.h"

// Сценарии управления грядками находятся в предметном сервисе,
// а UI отвечает только за сбор параметров и показ результата.
class Bed_management_service {
public:
    Bed& create_bed(Greenhouse& greenhouse, double length, double width,
                    const std::string& agronomist_name, double x = -1.0, double y = -1.0) const;
    std::unique_ptr<Bed> remove_bed(Greenhouse& greenhouse, std::size_t index) const;
    std::size_t index_of(const Greenhouse& greenhouse, const Bed* bed) const;
};
