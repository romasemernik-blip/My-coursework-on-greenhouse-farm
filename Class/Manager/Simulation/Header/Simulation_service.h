#pragma once
#include <string>
#include <vector>
#include "Class/Base/Header/Greenhouse.h"
#include "Class/Base/Header/Schedule.h"

struct Simulation_tick_result {
    double effective_light = 0.0;
    bool sensor_updated = false;
    bool repair_state_changed = false;
    std::vector<std::string> completed_repairs;
};

// Предметная логика одного шага симуляции. UI только передаёт время и отображает результат.
class Simulation_service {
public:
    Simulation_tick_result advance(Greenhouse& greenhouse, const Schedule& schedule,
        double elapsed_hours, double total_hours, bool global_light_on) const;
};
