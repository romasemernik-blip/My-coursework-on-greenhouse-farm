#pragma once
#include <string>
#include <fstream>

class System_logger {
private:
    static System_logger* active_logger_;
    std::ofstream file_;
public:
    explicit System_logger(const std::string& filepath); 
    ~System_logger() noexcept;
    void log(const std::string& message);
    static void log_dialog_error(const std::string& title, const std::string& message, const std::string& level);
};