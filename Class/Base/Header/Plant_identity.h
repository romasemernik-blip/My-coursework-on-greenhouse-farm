#pragma once
#include <string>
#include <string_view>
class Plant_identity {
protected:
    std::string id_;
    std::string type_;
public:
    const std::string& get_id() const noexcept;
    const std::string& get_type() const noexcept;
    void set_id(std::string_view value);
    void set_type(std::string_view value);
};
