#include <QDebug>
#include "Class/Manager/File_manager/Header/Path_utils.h"
#include "Class/Greenhouse/Header/Greenhouse_manager.h"
#include <fstream>
#include <filesystem>
#include <utility>
#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <limits>

namespace {
std::string encode_field(std::string_view value) {
    std::string out;
    for (const char character : value) {
        const auto byte = static_cast<std::byte>(static_cast<unsigned char>(character));
        const auto code = std::to_integer<unsigned int>(byte);
        if (code == '%' || code == '\t' || code == '\n' || code == '\r') {
            static constexpr char hex[] = "0123456789ABCDEF";
            out.push_back('%');
            out.push_back(hex[code >> 4]);
            out.push_back(hex[code & 15]);
        } else {
            out.push_back(static_cast<char>(code));
        }
    }
    return out;
}
std::string decode_field(std::string_view value) {
    std::string out;
    out.reserve(value.size());
    const auto digit = [](char character) {
        if (character >= '0' && character <= '9') return character - '0';
        if (character >= 'A' && character <= 'F') return character - 'A' + 10;
        if (character >= 'a' && character <= 'f') return character - 'a' + 10;
        return -1;
    };

    for (std::size_t index = 0; index < value.size();) {
        if (const auto current = static_cast<std::byte>(static_cast<unsigned char>(value[index]));
            current == static_cast<std::byte>('%') && index + 2 < value.size()) {
            const int high = digit(value[index + 1]);
            const int low = digit(value[index + 2]);
            if (high >= 0 && low >= 0) {
                const auto decoded = static_cast<unsigned char>((high << 4) | low);
                out.push_back(static_cast<char>(static_cast<std::byte>(decoded)));
                index += 3;
                continue;
            }
        }
        out.push_back(value[index]);
        ++index;
    }
    return out;
}

bool append_manifest_entry(std::string_view line, bool version_one,
                           std::vector<Greenhouse_entry>& entries) {
    const std::size_t separator = line.find('\t');
    if (separator == std::string_view::npos) return false;

    const auto name = decode_field(line.substr(0, separator));
    const std::size_t owner_separator = line.find('\t', separator + 1);
    if (!version_one && owner_separator == std::string_view::npos) return false;

    const std::size_t directory_length = owner_separator == std::string_view::npos
        ? std::string_view::npos : owner_separator - separator - 1;
    std::string directory = decode_field(line.substr(separator + 1, directory_length));
    std::string owner = owner_separator == std::string_view::npos
        ? std::string{} : decode_field(line.substr(owner_separator + 1));
    if (name.empty() || directory.empty()) return false;

    if (const bool duplicate_directory = std::any_of(entries.begin(), entries.end(),
            [&directory](const Greenhouse_entry& entry) {
                return entry.data_directory == directory;
            }); duplicate_directory) {
        return false;
    }

    entries.push_back({name, std::move(directory), std::move(owner)});
    return true;
}
}

bool Greenhouse_manager::add_greenhouse(std::string name, std::string directory) {
    if (name.empty() || directory.empty() || contains_directory(directory)) return false;
    greenhouses_.push_back({std::move(name), std::move(directory), {}});
    greenhouse_models_.push_back(nullptr);
    if (active_index_ == static_cast<std::size_t>(-1)) active_index_ = 0;
    return true;
}
bool Greenhouse_manager::set_active(std::size_t index) noexcept {
    if (index >= greenhouses_.size()) return false;
    active_index_ = index; return true;
}
bool Greenhouse_manager::remove_greenhouse(std::size_t index) noexcept {
    if (index >= greenhouses_.size() || index == active_index_) return false;
    greenhouses_.erase(greenhouses_.begin() + static_cast<std::ptrdiff_t>(index));
    if (index < greenhouse_models_.size()) greenhouse_models_.erase(greenhouse_models_.begin() + static_cast<std::ptrdiff_t>(index));
    if (greenhouses_.empty()) active_index_ = static_cast<std::size_t>(-1);
    else if (active_index_ > index) --active_index_;
    return true;
}
void Greenhouse_manager::clear() noexcept {
    greenhouses_.clear();
    greenhouse_models_.clear();
    active_index_ = static_cast<std::size_t>(-1);
}
const Greenhouse_entry* Greenhouse_manager::active() const noexcept {
    return active_index_ < greenhouses_.size() ? &greenhouses_[active_index_] : nullptr;
}
const std::vector<Greenhouse_entry>& Greenhouse_manager::all() const noexcept { return greenhouses_; }
std::size_t Greenhouse_manager::active_index() const noexcept { return active_index_; }
bool Greenhouse_manager::contains_directory(std::string_view directory) const {
    return std::any_of(greenhouses_.begin(), greenhouses_.end(), [directory](const auto& item) { return item.data_directory == directory; });
}
const std::string& Greenhouse_manager::owner_at(std::size_t index) const {
    if (index >= greenhouses_.size()) {
        qCritical() << "[DOMAIN_ERROR] Greenhouse_manager: индекс владельца теплицы вне диапазона:" << index;
        throw std::out_of_range("Greenhouse owner index out of range");
    }
    return greenhouses_[index].owner_operator;
}
bool Greenhouse_manager::assign_owner(std::size_t index, std::string_view operator_name) {
    if (index >= greenhouses_.size() || operator_name.empty()) return false;
    auto& owner = greenhouses_[index].owner_operator;
    if (!owner.empty() && owner != operator_name) return false;
    owner.assign(operator_name.data(), operator_name.size());
    return true;
}
void Greenhouse_manager::rename_owner(std::string_view old_operator_name, std::string_view new_operator_name) {
    if (old_operator_name.empty() || new_operator_name.empty()) return;
    for (auto& entry : greenhouses_) {
        if (entry.owner_operator == old_operator_name) {
            entry.owner_operator.assign(new_operator_name.data(), new_operator_name.size());
        }
    }
}

bool Greenhouse_manager::save_manifest(const std::string& path) const {
    const auto target = path_from_utf8(path);
    auto temporary = target;
    temporary += ".tmp";
    std::ofstream out(temporary, std::ios::trunc);
    if (!out) return false;
    out << "GREENHOUSE_REGISTRY_V2\n" << active_index_ << '\n';
    for (const auto& item : greenhouses_) {
        out << encode_field(item.name) << '\t' << encode_field(item.data_directory)
            << '\t' << encode_field(item.owner_operator) << '\n';
    }
    out.flush();
    if (!out) {
        out.close();
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return false;
    }
    out.close();
    std::error_code error;
    std::filesystem::rename(temporary, target, error);
    if (error) {
        // Windows does not replace an existing target with rename; keep a rollback copy.
        auto backup = target;
        backup += ".bak";
        std::error_code backup_error;
        const bool had_target = std::filesystem::exists(target, backup_error) && !backup_error;
        if (had_target) {
            std::filesystem::remove(backup, backup_error);
            backup_error.clear();
            std::filesystem::rename(target, backup, backup_error);
            if (backup_error) {
                std::filesystem::remove(temporary, backup_error);
                return false;
            }
        }
        error.clear();
        std::filesystem::rename(temporary, target, error);
        if (error && had_target) {
            std::error_code restore_error;
            std::filesystem::rename(backup, target, restore_error);
        } else if (!error && had_target) {
            std::filesystem::remove(backup, backup_error);
        }
    }
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return false;
    }
    return true;
}
bool Greenhouse_manager::load_manifest(const std::string& path) {
    std::ifstream input(path_from_utf8(path));
    if (!input) return false;

    std::string magic;
    if (!std::getline(input, magic)) return false;
    const bool version_one = magic == "GREENHOUSE_REGISTRY_V1";
    if (!version_one && magic != "GREENHOUSE_REGISTRY_V2") return false;

    auto active = static_cast<std::size_t>(-1);
    if (!(input >> active)) return false;
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

    std::vector<Greenhouse_entry> loaded;
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        if (!append_manifest_entry(std::string_view(line), version_one, loaded)) return false;
    }
    if (!input.eof() ||
        (active != static_cast<std::size_t>(-1) && active >= loaded.size())) return false;

    greenhouses_ = std::move(loaded);
    greenhouse_models_.clear();
    greenhouse_models_.resize(greenhouses_.size());
    active_index_ = active == static_cast<std::size_t>(-1) && !greenhouses_.empty() ? 0 : active;
    return true;
}


Greenhouse& Greenhouse_manager::active_model() {
    if (active_index_ >= greenhouses_.size()) {
        qCritical() << "[DOMAIN_ERROR] Greenhouse_manager: активная теплица не выбрана или индекс повреждён:" << active_index_;
        throw std::out_of_range("No active greenhouse");
    }
    if (greenhouse_models_.size() < greenhouses_.size()) greenhouse_models_.resize(greenhouses_.size());
    if (!greenhouse_models_[active_index_]) greenhouse_models_[active_index_] = std::make_unique<Greenhouse>();
    return *greenhouse_models_[active_index_];
}
Greenhouse* Greenhouse_manager::model_at(std::size_t index) noexcept {
    if (index >= greenhouse_models_.size()) return nullptr;
    return greenhouse_models_[index].get();
}
const Greenhouse* Greenhouse_manager::model_at(std::size_t index) const noexcept {
    if (index >= greenhouse_models_.size()) return nullptr;
    return greenhouse_models_[index].get();
}
