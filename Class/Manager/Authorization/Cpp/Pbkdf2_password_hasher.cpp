#include "Class/Manager/Authorization/Header/Pbkdf2_password_hasher.h"
#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QByteArray>
#include <algorithm>
#include <cstddef>

namespace {
constexpr int kIterations = 600000;
constexpr int kDerivedKeySize = 32;

QByteArray hmac_sha256(const QByteArray& key, const QByteArray& message) {
    return QMessageAuthenticationCode::hash(message, key, QCryptographicHash::Sha256);
}

QByteArray derive_key(const QByteArray& password, const QByteArray& salt) {
    QByteArray output;
    output.reserve(kDerivedKeySize);
    quint32 block_index = 1;
    while (output.size() < kDerivedKeySize) {
        QByteArray input = salt;
        input.append(static_cast<char>((block_index >> 24) & 0xff));
        input.append(static_cast<char>((block_index >> 16) & 0xff));
        input.append(static_cast<char>((block_index >> 8) & 0xff));
        input.append(static_cast<char>(block_index & 0xff));
        QByteArray current = hmac_sha256(password, input);
        QByteArray accumulated = current;
        for (int iteration = 1; iteration < kIterations; ++iteration) {
            current = hmac_sha256(password, current);
            for (int index = 0; index < accumulated.size(); ++index) {
                const auto left = static_cast<std::byte>(static_cast<unsigned char>(accumulated.at(index)));
                const auto right = static_cast<std::byte>(static_cast<unsigned char>(current.at(index)));
                accumulated[index] = static_cast<char>(std::to_integer<unsigned char>(left ^ right));
            }
        }
        output.append(accumulated.constData(), std::min(kDerivedKeySize - output.size(), accumulated.size()));
        ++block_index;
    }
    return output;
}

bool constant_time_equal(const QByteArray& lhs, const QByteArray& rhs) {
    if (lhs.size() != rhs.size()) return false;
    std::byte difference{0};
    for (int index = 0; index < lhs.size(); ++index) {
        const auto left = static_cast<std::byte>(static_cast<unsigned char>(lhs.at(index)));
        const auto right = static_cast<std::byte>(static_cast<unsigned char>(rhs.at(index)));
        difference |= left ^ right;
    }
    return difference == std::byte{0};
}
}

std::string Pbkdf2_password_hasher::hash_password(const std::string& password,
                                                  const std::string& salt) const {
    if (password.empty() || salt.empty()) return {};
    return derive_key(QByteArray(password.data(), static_cast<int>(password.size())),
                      QByteArray(salt.data(), static_cast<int>(salt.size())))
        .toHex().toStdString();
}

bool Pbkdf2_password_hasher::verify_password(const std::string& password,
                                              const std::string& salt,
                                              const std::string& encoded_hash) const {
    if (password.empty() || salt.empty() || encoded_hash.size() != kDerivedKeySize * 2) return false;
    const QByteArray encoded = QByteArray::fromStdString(encoded_hash);
    const QByteArray expected = QByteArray::fromHex(encoded);
    if (expected.size() != kDerivedKeySize || expected.toHex() != encoded.toLower()) return false;
    const QByteArray actual = derive_key(QByteArray(password.data(), static_cast<int>(password.size())),
                                         QByteArray(salt.data(), static_cast<int>(salt.size())));
    return constant_time_equal(expected, actual);
}
