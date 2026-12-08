#include "Class/Manager/Authorization/Header/Custom_aes_password_hasher.h"
#include "Class/Manager/Authorization/Header/Custom_aes_file_encryptor.h"

#include <array>
#include <cstddef>
#include <string_view>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <QRandomGenerator>
#include <QCryptographicHash>
#include <QByteArray>
#include <string>
#include <vector>
#include <fstream>
#include <filesystem>
#include <iterator>

namespace custom_aes {
constexpr std::size_t block_size = 16;
constexpr std::size_t key_size = 32;
using block = std::array<std::uint8_t, block_size>;
using key_words = std::array<std::uint32_t, 60>;

using sbox_type = std::array<std::uint8_t, 256>;

void fill_secure_random(std::byte* destination, std::size_t size) {
    auto* generator = QRandomGenerator::system();
    for (std::size_t index = 0; index < size; ++index) {
        destination[index] = static_cast<std::byte>(generator->generate() & 0xFFu);
    }
}

void shuffle_sbox(sbox_type& sbox) {
    for (std::size_t i = 0; i < sbox.size(); ++i) {
        sbox[i] = static_cast<std::uint8_t>(i);
    }
    auto* generator = QRandomGenerator::system();
    for (std::size_t i = sbox.size() - 1; i > 0; --i) {
        const auto j = static_cast<std::size_t>(generator->bounded(static_cast<quint32>(i + 1)));
        std::swap(sbox[i], sbox[j]);
    }
}

std::uint8_t gf_mul(std::uint8_t a, std::uint8_t b) {
    std::uint8_t p = 0;
    for (int i = 0; i < 8; ++i) {
        if (b & 1) p ^= a;
        a = (a & 0x80) ? static_cast<std::uint8_t>((a << 1) ^ 0x1B)
                       : static_cast<std::uint8_t>(a << 1);
        b >>= 1;
    }
    return p;
}

std::uint32_t sub_word(std::uint32_t w, const sbox_type& sbox) {
    std::uint32_t result = 0;
    for (int i = 0; i < 4; ++i)
        result |= static_cast<std::uint32_t>(sbox[(w >> (8 * i)) & 0xff]) << (8 * i);
    return result;
}
std::uint32_t rot_word(std::uint32_t w) { return (w << 8) | (w >> 24); }

key_words expand_key(const std::array<std::uint8_t, key_size>& key, const sbox_type& sbox) {
    static constexpr std::array<std::uint32_t, 14> rcon{{
        0x01000000, 0x02000000, 0x04000000, 0x08000000,
        0x10000000, 0x20000000, 0x40000000, 0x80000000,
        0x1B000000, 0x36000000, 0x6C000000, 0xD8000000,
        0xAB000000, 0x4D000000
    }};
    key_words rk{};
    for (int i = 0; i < 8; ++i)
        rk[i] = (std::uint32_t(key[4*i]) << 24) | (std::uint32_t(key[4*i+1]) << 16) |
                (std::uint32_t(key[4*i+2]) << 8) | key[4*i+3];
    for (int i = 8; i < 60; ++i) {
        auto temp = rk[i-1];
        if (i % 8 == 0) temp = sub_word(rot_word(temp), sbox) ^ rcon[i/8-1];
        else if (i % 8 == 4) temp = sub_word(temp, sbox);
        rk[i] = rk[i-8] ^ temp;
    }
    return rk;
}
void add_round_key(block& s, const std::uint32_t* rk) {
    for (int i=0;i<4;++i) {
        auto k=rk[i]; s[4*i]^=(k>>24)&255; s[4*i+1]^=(k>>16)&255;
        s[4*i+2]^=(k>>8)&255; s[4*i+3]^=k&255;
    }
}
void sub_bytes(block& s,const sbox_type& b){for(auto& x:s)x=b[x];}
void inv_sub_bytes(block& s,const sbox_type& b){for(auto& x:s)x=b[x];}
void shift_rows(block& s){block t=s;for(int r=1;r<4;++r)for(int c=0;c<4;++c)s[4*((c-r+4)%4)+r]=t[4*c+r];}
void inv_shift_rows(block& s){block t=s;for(int r=1;r<4;++r)for(int c=0;c<4;++c)s[4*((c+r)%4)+r]=t[4*c+r];}
void mix_columns(block& state) {
    for (int column = 0; column < 4; ++column) {
        const auto a = state[4 * column];
        const auto b = state[4 * column + 1];
        const auto c = state[4 * column + 2];
        const auto d = state[4 * column + 3];
        state[4 * column] = gf_mul(a, 2) ^ gf_mul(b, 3) ^ c ^ d;
        state[4 * column + 1] = a ^ gf_mul(b, 2) ^ gf_mul(c, 3) ^ d;
        state[4 * column + 2] = a ^ b ^ gf_mul(c, 2) ^ gf_mul(d, 3);
        state[4 * column + 3] = gf_mul(a, 3) ^ b ^ c ^ gf_mul(d, 2);
    }
}

void inv_mix_columns(block& state) {
    for (int column = 0; column < 4; ++column) {
        const auto a = state[4 * column];
        const auto b = state[4 * column + 1];
        const auto c = state[4 * column + 2];
        const auto d = state[4 * column + 3];
        state[4 * column] = gf_mul(a, 14) ^ gf_mul(b, 11) ^ gf_mul(c, 13) ^ gf_mul(d, 9);
        state[4 * column + 1] = gf_mul(a, 9) ^ gf_mul(b, 14) ^ gf_mul(c, 11) ^ gf_mul(d, 13);
        state[4 * column + 2] = gf_mul(a, 13) ^ gf_mul(b, 9) ^ gf_mul(c, 14) ^ gf_mul(d, 11);
        state[4 * column + 3] = gf_mul(a, 11) ^ gf_mul(b, 13) ^ gf_mul(c, 9) ^ gf_mul(d, 14);
    }
}
block encrypt(const block& plain,const key_words& rk,const sbox_type& sbox){block s=plain;add_round_key(s,&rk[0]);for(int r=1;r<=13;++r){sub_bytes(s,sbox);shift_rows(s);mix_columns(s);add_round_key(s,&rk[r*4]);}sub_bytes(s,sbox);shift_rows(s);add_round_key(s,&rk[56]);return s;}
block decrypt(const block& cipher,const key_words& rk,const sbox_type& inv){block s=cipher;add_round_key(s,&rk[56]);inv_shift_rows(s);inv_sub_bytes(s,inv);for(int r=13;r>=1;--r){add_round_key(s,&rk[r*4]);inv_mix_columns(s);inv_shift_rows(s);inv_sub_bytes(s,inv);}add_round_key(s,&rk[0]);return s;}
std::array<std::uint8_t, key_size> password_key(std::string_view password) {
    std::array<std::uint8_t, key_size> key{};
    std::memcpy(key.data(), password.data(), std::min(password.size(), key.size()));
    return key;
}
std::string to_hex(const std::vector<std::uint8_t>& bytes) {
    static constexpr char hex_digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(bytes.size() * 2);
    for (const auto value : bytes) {
        const auto byte = static_cast<std::byte>(value);
        const auto numeric_value = std::to_integer<unsigned int>(byte);
        result.push_back(hex_digits[numeric_value >> 4]);
        result.push_back(hex_digits[numeric_value & 0x0fu]);
    }
    return result;
}

bool from_hex(const std::string& source, std::vector<std::uint8_t>& output) {
    if (source.size() % 2 != 0) {
        return false;
    }
    output.clear();
    output.reserve(source.size() / 2);
    const auto value_of = [](char character) {
        if (character >= '0' && character <= '9') return character - '0';
        if (character >= 'a' && character <= 'f') return character - 'a' + 10;
        if (character >= 'A' && character <= 'F') return character - 'A' + 10;
        return -1;
    };
    for (std::size_t index = 0; index < source.size(); index += 2) {
        const int high = value_of(source[index]);
        const int low = value_of(source[index + 1]);
        if (high < 0 || low < 0) {
            output.clear();
            return false;
        }
        const auto decoded = static_cast<std::byte>((high << 4) | low);
        output.push_back(std::to_integer<std::uint8_t>(decoded));
    }
    return true;
}
}

namespace {
QByteArray hmac_sha256(const QByteArray& key, const QByteArray& message) {
    constexpr int block_size = 64;
    QByteArray normalized_key = key;
    if (normalized_key.size() > block_size) {
        normalized_key = QCryptographicHash::hash(normalized_key, QCryptographicHash::Sha256);
    }
    normalized_key.resize(block_size);

    QByteArray inner_pad(block_size, '\0');
    QByteArray outer_pad(block_size, '\0');
    for (int i = 0; i < block_size; ++i) {
        const auto key_byte = static_cast<std::byte>(
            static_cast<unsigned char>(normalized_key.at(i)));
        inner_pad[i] = static_cast<char>(std::to_integer<unsigned int>(key_byte ^ std::byte{0x36}));
        outer_pad[i] = static_cast<char>(std::to_integer<unsigned int>(key_byte ^ std::byte{0x5c}));
    }

    inner_pad.append(message);
    const QByteArray inner_hash = QCryptographicHash::hash(
        inner_pad, QCryptographicHash::Sha256);
    outer_pad.append(inner_hash);
    return QCryptographicHash::hash(outer_pad, QCryptographicHash::Sha256);
}

QByteArray pbkdf2_hmac_sha256(const QByteArray& password,
                              const QByteArray& salt,
                              int iterations,
                              int derived_key_size) {
    if (iterations <= 0 || derived_key_size <= 0) {
        return {};
    }

    constexpr int hash_size = 32;
    const int block_count = (derived_key_size + hash_size - 1) / hash_size;
    QByteArray derived_key;
    derived_key.reserve(block_count * hash_size);

    for (int block_index = 1; block_index <= block_count; ++block_index) {
        QByteArray salt_block = salt;
        salt_block.append(static_cast<char>((block_index >> 24) & 0xff));
        salt_block.append(static_cast<char>((block_index >> 16) & 0xff));
        salt_block.append(static_cast<char>((block_index >> 8) & 0xff));
        salt_block.append(static_cast<char>(block_index & 0xff));

        QByteArray u = hmac_sha256(password, salt_block);
        QByteArray accumulator = u;
        for (int iteration = 1; iteration < iterations; ++iteration) {
            u = hmac_sha256(password, u);
            for (int i = 0; i < hash_size; ++i) {
                accumulator[i] = static_cast<char>(
                    static_cast<unsigned char>(accumulator.at(i)) ^
                    static_cast<unsigned char>(u.at(i)));
            }
        }
        derived_key.append(accumulator);
    }

    derived_key.resize(derived_key_size);
    return derived_key;
}
}

std::string Custom_aes_password_hasher::hash_password(const std::string& password,
                                                        const std::string& salt) const {
    if (password.empty() || salt.empty()) {
        return {};
    }

    constexpr int iterations = 600000;
    constexpr int derived_key_size = 32;
    const QByteArray password_bytes(password.data(), static_cast<int>(password.size()));
    const QByteArray salt_bytes = QByteArray::fromStdString(salt);
    const QByteArray derived = pbkdf2_hmac_sha256(
        password_bytes, salt_bytes, iterations, derived_key_size);

    return derived.toHex().toStdString();
}

bool Custom_aes_password_hasher::verify_password(const std::string& password,
                                                   const std::string& salt,
                                                   const std::string& encoded_hash) const {
    if (password.empty() || salt.empty()) {
        return false;
    }

    // Новые записи используют PBKDF2-HMAC-SHA-256 (32 байта в hex).
    if (encoded_hash.size() == 64) {
        constexpr int iterations = 600000;
        constexpr int derived_key_size = 32;
        const QByteArray password_bytes(password.data(), static_cast<int>(password.size()));
        const QByteArray salt_bytes = QByteArray::fromStdString(salt);
        const QByteArray expected = QByteArray::fromHex(QByteArray::fromStdString(encoded_hash));
        const QByteArray actual = pbkdf2_hmac_sha256(
            password_bytes, salt_bytes, iterations, derived_key_size);
        if (expected.size() != actual.size()) {
            return false;
        }

        std::byte difference{};
        for (int index = 0; index < expected.size(); ++index) {
            const auto expected_byte = static_cast<std::byte>(static_cast<unsigned char>(expected.at(index)));
            const auto actual_byte = static_cast<std::byte>(static_cast<unsigned char>(actual.at(index)));
            difference |= expected_byte ^ actual_byte;
        }
        return difference == std::byte{0};
    }

    // Совместимость с ранее созданными учётными записями. После смены пароля
    // запись автоматически перейдёт на PBKDF2.
    std::vector<std::uint8_t> record;
    if (!custom_aes::from_hex(encoded_hash, record) || record.size() != 288) {
        return false;
    }
    custom_aes::sbox_type sbox{};
    std::copy_n(record.begin(), 256, sbox.begin());
    std::array<bool, 256> seen{};
    if (const bool is_permutation = std::all_of(sbox.cbegin(), sbox.cend(), [&seen](const auto byte) {
            if (seen[byte]) return false;
            seen[byte] = true;
            return true;
        }); !is_permutation) {
        return false;
    }

    std::array<std::uint8_t, 256> inverse{};
    for (std::size_t i = 0; i < sbox.size(); ++i) {
        inverse[sbox[i]] = static_cast<std::uint8_t>(i);
    }
    custom_aes::block cipher{};
    std::copy_n(record.begin() + 272, 16, cipher.begin());
    const auto round_keys = custom_aes::expand_key(custom_aes::password_key(password), sbox);
    const auto plain = custom_aes::decrypt(cipher, round_keys, inverse);
    return std::all_of(plain.cbegin(), plain.cend(), [](const auto byte) {
        return byte == 0;
    });
}

bool Custom_aes_file_encryptor::encrypt_file(const std::string& input_path,
        const std::string& output_path, const std::string& password) const {
    std::ifstream input(input_path, std::ios::binary);
    if (!input) return false;
    std::ofstream output(output_path, std::ios::binary);
    if (!output) return false;
    custom_aes::sbox_type sbox{};
    custom_aes::shuffle_sbox(sbox);
    std::array<std::uint8_t,16> iv{};
    custom_aes::fill_secure_random(reinterpret_cast<std::byte*>(iv.data()), iv.size());
    const auto rk=custom_aes::expand_key(custom_aes::password_key(password),sbox);
    output.write(reinterpret_cast<const char*>(sbox.data()),static_cast<std::streamsize>(sbox.size()));
    output.write(reinterpret_cast<const char*>(iv.data()),static_cast<std::streamsize>(iv.size()));
    custom_aes::block check_plain{};
    const auto check_cipher=custom_aes::encrypt(check_plain,rk,sbox);
    output.write(reinterpret_cast<const char*>(check_cipher.data()),static_cast<std::streamsize>(check_cipher.size()));
    std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    const std::size_t pad=16-(data.size()%16);
    data.insert(data.end(),pad,static_cast<std::uint8_t>(pad));
    custom_aes::block previous=iv;
    for(std::size_t offset=0;offset<data.size();offset+=16){
        custom_aes::block block{};std::memcpy(block.data(),data.data()+offset,16);
        for(std::size_t i=0;i<16;++i)block[i]^=previous[i];
        const auto cipher=custom_aes::encrypt(block,rk,sbox);
        output.write(reinterpret_cast<const char*>(cipher.data()),16);previous=cipher;
    }
    return static_cast<bool>(output);
}

bool Custom_aes_file_encryptor::decrypt_file(const std::string& input_path,
        const std::string& output_path, const std::string& password) const {
    std::ifstream input(input_path,std::ios::binary);if(!input)return false;
    custom_aes::sbox_type sbox{};
    if(!input.read(reinterpret_cast<char*>(sbox.data()),256))return false;
    std::array<bool, 256> seen{};
    if (!std::all_of(sbox.cbegin(), sbox.cend(), [&seen](const auto value) {
            if (seen[value]) return false;
            seen[value] = true;
            return true;
        })) {
        return false;
    }
    std::array<std::uint8_t, 256> inverse{};
    for (std::size_t index = 0; index < inverse.size(); ++index) {
        inverse[sbox[index]] = static_cast<std::uint8_t>(index);
    }
    std::array<std::uint8_t,16> iv{};if(!input.read(reinterpret_cast<char*>(iv.data()),16))return false;
    custom_aes::block check_cipher{};if(!input.read(reinterpret_cast<char*>(check_cipher.data()),16))return false;
    const auto rk=custom_aes::expand_key(custom_aes::password_key(password),sbox);
    const auto check_plain=custom_aes::decrypt(check_cipher,rk,inverse);
    for(auto b:check_plain)if(b!=0)return false;
    std::vector<std::uint8_t> cipher((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    if(cipher.empty()||cipher.size()%16!=0)return false;
    std::vector<std::uint8_t> plain;plain.reserve(cipher.size());custom_aes::block previous=iv;
    for(std::size_t offset=0;offset<cipher.size();offset+=16){
        custom_aes::block current{};std::memcpy(current.data(),cipher.data()+offset,16);
        auto block=custom_aes::decrypt(current,rk,inverse);
        for(std::size_t i=0;i<16;++i)block[i]^=previous[i];
        plain.insert(plain.end(),block.begin(),block.end());previous=current;
    }
    const auto pad=plain.back();if(pad==0||pad>16||pad>plain.size())return false;
    for(std::size_t i=plain.size()-pad;i<plain.size();++i)if(plain[i]!=pad)return false;
    plain.resize(plain.size()-pad);
    std::ofstream output(output_path,std::ios::binary);if(!output)return false;
    if(!plain.empty())output.write(reinterpret_cast<const char*>(plain.data()),static_cast<std::streamsize>(plain.size()));
    return static_cast<bool>(output);
}
