#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Soil_conditioner_equipment.h"
#include "Class/Base/Header/Bed.h"
#include "Class/Exception/Header/All_exception.h"
#include <algorithm>
#include <cmath>

Soil_conditioner_equipment::Soil_conditioner_equipment(std::string_view name, double energy_requirement,
        double solution_left, double solution_per_use)
    : Single_use_equipment(name, energy_requirement, solution_left, solution_per_use) {}

std::string Soil_conditioner_equipment::get_type() const { return "Soil_conditioner_equipment"; }

void Soil_conditioner_equipment::apply_to_bed(Bed& bed, double solution_amount) {
    if (!std::isfinite(solution_amount) || solution_amount <= 0.0)
        throw Invalid_argument_exception("soil_solution", "Количество раствора должно быть больше нуля.");
    if (get_is_broken() || get_repair_in_progress())
        throw Invalid_argument_exception("soil_conditioner", "Дозатор неисправен или находится на ремонте.");
    if (solution_amount > get_resource_left() + 1e-9)
        throw Invalid_argument_exception("soil_solution", "В дозаторе недостаточно раствора.");
    if (bed.get_soil_ph() <= 4.0)
        throw Invalid_argument_exception("soil_ph", "Кислотность уже достигла нижнего безопасного предела pH 4,0.");
    use(solution_amount);
    // Одна операция расходует раствор и меняет pH только выбранной грядки.
    bed.set_soil_ph(std::max(4.0, bed.get_soil_ph() - 0.4 * solution_amount));
}
