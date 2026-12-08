#include "Class/Greenhouse/Header/Greenhouse_manager.h"
#include <fstream>
#include <filesystem>
#include <utility>
#include <algorithm>
#include <stdexcept>

namespace {
std::string encode_field(const std::string& value) {
    std::string out;
    for (unsigned char c : value) {
        if (c == '%' || c == '\t' || c == '\n' || c == '\r') {
            static const char hex[] = "0123456789ABCDEF";
            out.push_back('%'); out.push_back(hex[c >> 4]); out.push_back(hex[c & 15]);
        } else out.push_back(static_cast<char>(c));
    }
    return out;
}
std::string decode_field(const std::string& value) {
    std::string out;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            auto digit = [](char c) {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                return -1;
            };
            const int hi = digit(value[i + 1]);
            const int lo = digit(value[i + 2]);
            if (hi >= 0 && lo >= 0) { out.push_back(static_cast<char>((hi << 4) | lo)); i += 2; continue; }
        }
        out.push_back(value[i]);
    }
    return out;
}
}

bool Greenhouse_manager::add_greenhouse(std::string name, std::string directory) {
    if (name.empty() || directory.empty() || contains_directory(directory)) return false;
    greenhouses_.push_back({std::move(name), std::move(directory)});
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
const Greenhouse_entry* Greenhouse_manager::active() const noexcept {
    return active_index_ < greenhouses_.size() ? &greenhouses_[active_index_] : nullptr;
}
const std::vector<Greenhouse_entry>& Greenhouse_manager::all() const noexcept { return greenhouses_; }
std::size_t Greenhouse_manager::active_index() const noexcept { return active_index_; }
bool Greenhouse_manager::contains_directory(const std::string& directory) const {
    return std::any_of(greenhouses_.begin(), greenhouses_.end(), [&](const auto& item) { return item.data_directory == directory; });
}
bool Greenhouse_manager::save_manifest(const std::string& path) const {
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;
    out << "GREENHOUSE_REGISTRY_V1\n" << active_index_ << '\n';
    for (const auto& item : greenhouses_) out << encode_field(item.name) << '\t' << encode_field(item.data_directory) << '\n';
    return static_cast<bool>(out);
}
bool Greenhouse_manager::load_manifest(const std::string& path) {
    std::ifstream in(std::filesystem::u8path(path));
    if (!in) return false;
    std::string magic; std::getline(in, magic);
    if (magic != "GREENHOUSE_REGISTRY_V1") return false;
    std::size_t active = static_cast<std::size_t>(-1);
    in >> active; in.ignore(1, '\n');
    std::vector<Greenhouse_entry> loaded;
    std::string line;
    while (std::getline(in, line)) {
        const auto sep = line.find('\t');
        if (sep == std::string::npos) continue;
        auto name = decode_field(line.substr(0, sep));
        auto dir = decode_field(line.substr(sep + 1));
        if (!name.empty() && !dir.empty()) loaded.push_back({std::move(name), std::move(dir)});
    }
    greenhouses_ = std::move(loaded);
    greenhouse_models_.clear();
    greenhouse_models_.resize(greenhouses_.size());
    if (active < greenhouses_.size()) {
        active_index_ = active;
    } else if (greenhouses_.empty()) {
        active_index_ = static_cast<std::size_t>(-1);
    } else {
        active_index_ = 0;
    }
    return true;
}


Greenhouse& Greenhouse_manager::active_model() {
    if (active_index_ >= greenhouses_.size()) throw std::out_of_range("No active greenhouse");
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
