#pragma once

#include <string>

class MainWindowCore;
class MainWindowState;
class Bed;
class QString;

class MainWindowRuntimeSupport final {
public:
    static int agronomist_rest_seconds(const MainWindowState& state, const std::string& full_name);
    static void register_agronomist_action(MainWindowCore& window, MainWindowState& state,
                                           const std::string& full_name);
    static bool is_agronomist_repairing(const MainWindowState& state, const std::string& full_name);
    static bool ensure_bed_agronomist_available(MainWindowCore& window, MainWindowState& state,
                                                Bed* bed);
    static bool confirm_greenhouse_owner(MainWindowCore& window, const MainWindowState& state,
                                         const QString& action_description);
};
