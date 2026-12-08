#pragma once
#include <string>
#include <string_view>
#include <memory>
#include "Class/Template/Collection.h"
#include "Class/Base/Header/Bed.h"
#include "Class/Base/Header/Equipment.h"
#include "Class/Base/Header/Greenhouse_properties.h"

class Greenhouse : public Greenhouse_properties {
private:
    Collection<std::unique_ptr<Bed>> beds_;
    Collection<std::unique_ptr<Equipment>> equipment_;

public:
    Greenhouse() = default;
    Greenhouse(std::string_view name, double length, double width, double height, double max_energy);
    Greenhouse(const Greenhouse& other) = delete;
    Greenhouse(Greenhouse&& other) noexcept = default;
    Greenhouse& operator=(const Greenhouse& other) = delete;
    Greenhouse& operator=(Greenhouse&& other) noexcept = default;
    ~Greenhouse() = default;

    double get_total_area() const noexcept;
    double get_free_area()  const noexcept;
    double get_used_area()  const noexcept;

    void add_bed(std::unique_ptr<Bed> bed);
    void add_equipment(std::unique_ptr<Equipment> equipment);
    std::unique_ptr<Bed> remove_bed(std::size_t index);
    std::unique_ptr<Equipment> remove_equipment(std::size_t index);
    void clear_beds();
    void clear_equipment();

    void consume_energy(double amount);
    void restore_energy(double amount);
    std::size_t        get_bed_count()     const noexcept;
    std::size_t        get_equipment_count() const noexcept;
    
    Bed*               get_bed(std::size_t index);
    const Bed*         get_bed(std::size_t index) const;
    Equipment*         get_equipment(std::size_t index);
    const Equipment*   get_equipment(std::size_t index) const;

    const Collection<std::unique_ptr<Bed>>& get_beds() const noexcept;
    const Collection<std::unique_ptr<Equipment>>& get_equipment_collection() const noexcept;
    void update(double dt, bool global_light_on) const;
};