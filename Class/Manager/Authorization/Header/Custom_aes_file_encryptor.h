#pragma once
#include <string>

// Файловый адаптер к пользовательскому CBC-алгоритму.
// Формат: [256 байт S-box][16 байт IV][16 байт check block][ciphertext].
class Custom_aes_file_encryptor {
public:
    bool encrypt_file(const std::string& input_path, const std::string& output_path,
                      const std::string& password) const;
    bool decrypt_file(const std::string& input_path, const std::string& output_path,
                      const std::string& password) const;
};
