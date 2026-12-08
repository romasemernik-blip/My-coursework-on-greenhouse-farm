#include "Class/Base/Header/Plant_identity.h"
#include "Class/Exception/Header/All_exception.h"
const std::string& Plant_identity::get_id() const noexcept { return id_; }
const std::string& Plant_identity::get_type() const noexcept { return type_; }
void Plant_identity::set_id(std::string_view value) {
    if (value.empty()) {
        throw Invalid_argument_exception("plant_id", "must not be empty");
    }
    id_ = value;
}

void Plant_identity::set_type(std::string_view value) {
    if (value.empty()) {
        throw Invalid_argument_exception("plant_type", "must not be empty");
    }
    type_ = value;
}
