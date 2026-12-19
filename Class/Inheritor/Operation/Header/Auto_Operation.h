#pragma once
#include "Class/Base/Header/Operation.h"
#include <string>
#include <string_view>
#include <functional>

struct Auto_operation_options {
    double interval = 1.0;
    int priority_level = 0;
    std::function<void()> action;
    double first_run_delay = 0.0;
    std::string operation_type;
    int bed_index = -1;
    int equipment_index = -1;
    double effect = 0.0;
};

class Auto_operation : public Operation {
private:
    double interval_ = 1.0;
    double first_run_delay_ = 0.0;
    int    priority_level_ = 0;
    double elapsed_time_ = 0.0;
    bool first_execution_pending_ = true;
    bool enabled_ = true;
    std::function<void()> action_;
    std::string operation_type_;
    int bed_index_ = -1;
    int equipment_index_ = -1;
    double effect_ = 0.0; 

public:
    Auto_operation() = default;
    
    Auto_operation(std::string_view name,
                   double energy_cost,
                   std::unique_ptr<Human> worker,
                   std::unique_ptr<Equipment> equipment,
                   Auto_operation_options options = {});

    Auto_operation(const Auto_operation& other) = delete;
    Auto_operation(Auto_operation&& other) noexcept = default;
    Auto_operation& operator=(const Auto_operation& other) = delete;
    Auto_operation& operator=(Auto_operation&& other) noexcept = default;
    ~Auto_operation() override = default;

    void execute() override;
    int  get_priority() const override;

    void tick(double dt);
    bool is_ready() const noexcept;
    bool is_enabled() const noexcept;
    void set_enabled(bool enabled) noexcept;
    void reset_timer();

    double get_interval()       const noexcept;
    double get_first_run_delay() const noexcept;
    int    get_priority_level() const noexcept;
    double get_elapsed_time()   const noexcept;
    bool   is_first_execution_pending() const noexcept;
    const std::string& get_operation_type() const noexcept;
    int get_bed_index() const noexcept;
    int get_equipment_index() const noexcept;
    double get_effect() const noexcept;
    void restore_timer_state(double elapsed, bool first_pending);

    void set_interval(double value);
    void set_priority_level(int value);
    void set_action(std::function<void()> action);
    void defer_next_run(double delay_hours);
};