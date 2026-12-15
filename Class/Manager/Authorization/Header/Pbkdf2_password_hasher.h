#pragma once
#include "Class/Manager/Authorization/Header/Password_hasher.h"

// PBKDF2-HMAC-SHA-256 для хранения проверочных хешей паролей.
class Pbkdf2_password_hasher final : public Password_hasher {
public:
    std::string hash_password(const std::string& password,
                              const std::string& salt) const override;
    bool verify_password(const std::string& password,
                         const std::string& salt,
                         const std::string& encoded_hash) const override;
};
