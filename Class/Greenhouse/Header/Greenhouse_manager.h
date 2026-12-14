#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include "Class/Base/Header/Greenhouse.h"

struct Greenhouse_entry {
    std::string name;
    std::string data_directory;
    std::string owner_operator;
};

// Реестр теплиц. Модель активной теплицы остаётся в MainWindow,
// а менеджер хранит независимые каталоги исходных данных.
class Greenhouse_manager {
public:
    bool add_greenhouse(std::string name, std::string data_directory);
    bool set_active(std::size_t index) noexcept;
    bool remove_greenhouse(std::size_t index) noexcept;
    void clear() noexcept;
    const Greenhouse_entry* active() const noexcept;
    const std::vector<Greenhouse_entry>& all() const noexcept;
    std::size_t active_index() const noexcept;
    bool save_manifest(const std::string& file_path) const;
    bool load_manifest(const std::string& file_path);
    bool contains_directory(std::string_view data_directory) const;
    const std::string& owner_at(std::size_t index) const;
    bool assign_owner(std::size_t index, std::string_view operator_name);
    void rename_owner(std::string_view old_operator_name, std::string_view new_operator_name);
    Greenhouse& active_model();
    Greenhouse* model_at(std::size_t index) noexcept;
    const Greenhouse* model_at(std::size_t index) const noexcept;
private:
    std::vector<Greenhouse_entry> greenhouses_;
    std::vector<std::unique_ptr<Greenhouse>> greenhouse_models_;
    std::size_t active_index_ = static_cast<std::size_t>(-1);
};
