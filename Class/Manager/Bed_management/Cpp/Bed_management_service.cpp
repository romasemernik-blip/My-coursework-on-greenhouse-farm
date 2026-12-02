#include "Class/Manager/Bed_management/Header/Bed_management_service.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>
#include <memory>

Bed& Bed_management_service::create_bed(Greenhouse& greenhouse, double length, double width,
        const std::string& agronomist_name) const {
    if (!std::isfinite(length) || !std::isfinite(width) || length <= 0.0 || width <= 0.0)
        throw Invalid_argument_exception("bed_dimensions", "Размеры грядки должны быть положительными и конечными");
    if (agronomist_name.empty())
        throw Invalid_argument_exception("agronomist", "Для новой грядки необходимо назначить агронома");
    auto bed = std::make_unique<Bed>(1, 1, length, width);
    bed->set_agronomist_name(agronomist_name);
    greenhouse.add_bed(std::move(bed));
    return *greenhouse.get_bed(greenhouse.get_bed_count() - 1);
}

std::unique_ptr<Bed> Bed_management_service::remove_bed(Greenhouse& greenhouse, std::size_t index) const {
    return greenhouse.remove_bed(index);
}

std::size_t Bed_management_service::index_of(const Greenhouse& greenhouse, const Bed* bed) const {
    if (!bed) throw Invalid_argument_exception("bed", "Грядка не выбрана");
    for (std::size_t i = 0; i < greenhouse.get_bed_count(); ++i)
        if (greenhouse.get_bed(i) == bed) return i;
    throw Bed_not_found_exception(0);
}
