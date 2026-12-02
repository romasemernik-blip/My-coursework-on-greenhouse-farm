#pragma once
#include "Class/Manager/Authorization/Header/Password_hasher.h"

// Адаптер пользовательского AES-подобного алгоритма из предоставленного кода.
// Формат результата: hex(S-box[256] || IV[16] || check_cipher[16]).
class Custom_aes_password_hasher final : public Password_hasher {
public:
    std::string hash_password(const std::string& password,
                              const std::string& salt) const override;
    bool verify_password(const std::string& password,
                         const std::string& salt,
                         const std::string& encoded_hash) const override;
};
