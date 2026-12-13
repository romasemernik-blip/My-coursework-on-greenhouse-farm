#pragma once
#include <memory>
#include <string>
#include <string_view>
#include "Class/Manager/Authorization/Header/Password_hasher.h"
#include "Class/Manager/Authorization/Header/Custom_aes_password_hasher.h"

class Authorization_manager {
public:
    explicit Authorization_manager(std::string credentials_file);
    bool has_account(std::string_view operator_name) const;
    bool create_account(std::string_view operator_name,
                        std::string_view login,
                        std::string_view password,
                        std::string* error = nullptr) const;
    bool update_account(std::string_view operator_name, std::string_view login,
                        std::string_view password, std::string* error = nullptr) const;
    bool rename_account(std::string_view old_operator_name, std::string_view new_operator_name,
                        std::string_view login = {}, std::string_view password = {},
                        std::string* error = nullptr) const;
    bool remove_account(std::string_view operator_name, std::string* error = nullptr) const;
    bool authenticate(std::string_view operator_name,
                      std::string_view login,
                      std::string_view password) const;
    bool authenticate_by_login(std::string_view login, std::string_view password,
                               std::string* operator_name) const;
private:
    std::string credentials_file_;
    std::shared_ptr<const Password_hasher> password_hasher_ = std::make_shared<Custom_aes_password_hasher>();
};
