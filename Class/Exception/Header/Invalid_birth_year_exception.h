#pragma once
#include "Class/Exception/Header/Greenhouse_exception.h"
#include <string>
#include <cstddef>
class Invalid_birth_year_exception : public Greenhouse_exception {
public:
    explicit Invalid_birth_year_exception(std::size_t year)
        : Greenhouse_exception("Год рождения должен быть не раньше 1900 года и не позже текущего года: " + std::to_string(year)) {}
};
