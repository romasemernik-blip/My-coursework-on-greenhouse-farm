#pragma once
#include "Class/Exception/Header/Greenhouse_exception.h"
#include <string>
#include <utility>

class Invalid_argument_exception : public Greenhouse_exception {
private:
    std::string argument_name_;
    std::string value_repr_;
public:
    Invalid_argument_exception(const std::string& argument_name,
                               const std::string& value_repr)
        : Greenhouse_exception(
              "Недопустимое значение параметра «" + argument_name +
              "»: " + localize_detail(value_repr))
        , argument_name_(argument_name)
        , value_repr_(value_repr)
    {}

    const std::string& argument_name() const noexcept { return argument_name_; }
    const std::string& value_repr()    const noexcept { return value_repr_; }

private:
    static std::string localize_detail(const std::string& detail) {
        if (detail == "out of range") return "значение вне допустимого диапазона";
        if (detail == "must be non-negative") return "значение не может быть отрицательным";
        if (detail == "must be positive") return "значение должно быть положительным";
        if (detail == "must not be null") return "значение не может быть пустым";
        if (detail == "must not be empty") return "значение не должно быть пустым";
        if (detail == "no resource left") return "ресурс закончился";
        if (detail == "must be finite") return "значение должно быть конечным числом";
        if (detail == "must be in [0, 100]") return "значение должно находиться в диапазоне от 0 до 100";
        if (detail == "must be in [380, 780]") return "значение должно находиться в диапазоне от 380 до 780";
        if (detail == "must be less than max_value") return "значение должно быть меньше максимального";
        if (detail == "must be greater than min_value") return "значение должно быть больше минимального";
        if (detail == "plant is not mature") return "растение ещё не созрело";
        if (detail == "is not set") return "значение не задано";
        return detail;
    }
};