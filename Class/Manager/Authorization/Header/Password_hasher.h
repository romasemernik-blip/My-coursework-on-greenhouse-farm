#pragma once
#include <string>

// Контракт проверки пароля. Реализация может хранить проверочный блок,
// созданный пользовательским алгоритмом.
class Password_hasher {
public:
    virtual ~Password_hasher() = default;
    virtual std::string hash_password(const std::string& password,
                                      const std::string& salt) const = 0;
    virtual bool verify_password(const std::string& password,
                                 const std::string& salt,
                                 const std::string& encoded_hash) const = 0;
};
