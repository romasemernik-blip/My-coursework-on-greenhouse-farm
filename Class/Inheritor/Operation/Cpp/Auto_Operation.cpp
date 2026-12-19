#include "Class/Inheritor/Operation/Header/Auto_Operation.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>

Auto_operation::Auto_operation(std::string_view name, double energy_cost,
                               std::unique_ptr<Human> worker,
                               std::unique_ptr<Equipment> equipment,
                               Auto_operation_options options)
    : Operation(name, energy_cost, std::move(worker), std::move(equipment)),
      interval_(options.interval),
      first_run_delay_(options.first_run_delay),
      priority_level_(options.priority_level),
      action_(std::move(options.action)),
      operation_type_(std::move(options.operation_type)),
      bed_index_(options.bed_index),
      equipment_index_(options.equipment_index),
      effect_(options.effect) {
    if (interval_ <= 0.0) {
        throw Invalid_argument_exception("interval", "must be positive");
    }
    if (first_run_delay_ < 0.0) {
        throw Invalid_argument_exception("first_run_delay", "must be non-negative");
    }
}

void Auto_operation::execute() {
    // Сброс выполняется до действия: если оно не удалось, обработчик может
    // назначить отсрочку следующего запуска, не теряя её при выходе из execute().
    reset_timer();
    if (action_) action_();
}

int Auto_operation::get_priority() const { return priority_level_; }

void Auto_operation::tick(double dt) {
    if (dt < 0.0) throw Invalid_argument_exception("dt", "must be non-negative");
    elapsed_time_ += dt;
}

bool Auto_operation::is_enabled() const noexcept { return enabled_; }
void Auto_operation::set_enabled(bool enabled) noexcept { enabled_ = enabled; }

bool Auto_operation::is_ready() const noexcept {
    if (!enabled_) return false;
    const double required = first_execution_pending_ ? first_run_delay_ : interval_;
    return elapsed_time_ + 1e-8 >= required;
}

void Auto_operation::reset_timer() {
    elapsed_time_ = 0.0;
    first_execution_pending_ = false;
}

double Auto_operation::get_interval() const noexcept { return interval_; }
double Auto_operation::get_first_run_delay() const noexcept { return first_run_delay_; }
int Auto_operation::get_priority_level() const noexcept { return priority_level_; }
double Auto_operation::get_elapsed_time() const noexcept { return elapsed_time_; }
bool Auto_operation::is_first_execution_pending() const noexcept { return first_execution_pending_; }
const std::string& Auto_operation::get_operation_type() const noexcept { return operation_type_; }
int Auto_operation::get_bed_index() const noexcept { return bed_index_; }
int Auto_operation::get_equipment_index() const noexcept { return equipment_index_; }
double Auto_operation::get_effect() const noexcept { return effect_; }
void Auto_operation::restore_timer_state(double elapsed, bool first_pending) {
    if (elapsed < 0.0) throw Invalid_argument_exception("elapsed", "must be non-negative");
    elapsed_time_ = elapsed; first_execution_pending_ = first_pending;
}

void Auto_operation::set_interval(double value) {
    if (value <= 0.0) throw Invalid_argument_exception("interval", "must be positive");
    interval_ = value;
}

void Auto_operation::set_priority_level(int value) { priority_level_ = value; }
void Auto_operation::set_action(std::function<void()> action) { action_ = std::move(action); }

void Auto_operation::defer_next_run(double delay_hours) {
    if (!std::isfinite(delay_hours) || delay_hours <= 0.0) {
        throw Invalid_argument_exception("delay_hours", "must be finite and positive");
    }
    first_run_delay_ = delay_hours;
    elapsed_time_ = 0.0;
    first_execution_pending_ = true;
}
