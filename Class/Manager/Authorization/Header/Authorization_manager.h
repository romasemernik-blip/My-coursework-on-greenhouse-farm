#pragma once
#include <memory>
#include <string>
#include "Class/Manager/Authorization/Header/Password_hasher.h"
#include "Class/Manager/Authorization/Header/Custom_aes_password_hasher.h"

class Authorization_manager {
public:
    explicit Authorization_manager(std::string credentials_file);
    bool has_account(const std::string& operator_name) const;
    bool create_account(const std::string& operator_name,
                        const std::string& login,
                        const std::string& password,
                        std::string* error = nullptr) const;
    bool update_account(const std::string& operator_name, const std::string& login,
                        const std::string& password, std::string* error = nullptr) const;
    bool authenticate(const std::string& operator_name,
                      const std::string& login,
                      const std::string& password) const;
    bool authenticate_by_login(const std::string& login, const std::string& password,
                               std::string* operator_name) const;
private:
    std::string credentials_file_;
    std::shared_ptr<const Password_hasher> password_hasher_ = std::make_shared<Custom_aes_password_hasher>();
};
