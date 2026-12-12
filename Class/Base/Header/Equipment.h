#pragma once
#include <string>
#include <string_view>
#include <vector>

class Equipment {
private:
    std::string name_;
    bool        is_broken_ = false;
    bool        is_on_ = false;
    double      energy_requirement_ = 0.0;
    double      wear_level_ = 0.0;
    bool        repair_in_progress_ = false;
    std::string repair_agronomist_;
    std::vector<std::string> repair_agronomists_;
    double      repair_hours_left_ = 0.0;
    double      required_spare_parts_ = 1.0;

public:
    Equipment() = default;
    Equipment(std::string_view name, double energy_requirement);
    Equipment(const Equipment& other) = default;
    Equipment(Equipment&& other) noexcept = default;
    Equipment& operator=(const Equipment& other) = default;
    Equipment& operator=(Equipment&& other) noexcept = default;
    virtual ~Equipment() = default;

    virtual void turn_on() = 0;
    virtual void turn_off() = 0;
    virtual std::string get_type() const = 0;

    void apply_wear(double amount);
    void repair() const;
    void start_repair(std::string_view agronomist_name, double duration_hours = 8.0);
    void advance_repair(double elapsed_hours);
    void add_repair_agronomist(std::string_view agronomist_name);
    const std::vector<std::string>& get_repair_agronomists() const noexcept;
    bool get_repair_in_progress() const noexcept;
    const std::string& get_repair_agronomist() const noexcept;
    double get_repair_hours_left() const noexcept;
    double get_required_spare_parts() const noexcept;

    const std::string& get_name()               const noexcept;
    bool               get_is_broken()          const noexcept;
    bool               get_is_on()              const noexcept;
    double             get_energy_requirement() const noexcept;
    double             get_wear_level()         const noexcept;

    void set_name(std::string_view value);
    void set_is_broken(bool value);
    void set_is_on(bool value);
    void set_energy_requirement(double value);
    void set_wear_level(double value);
    void set_required_spare_parts(double value);
};