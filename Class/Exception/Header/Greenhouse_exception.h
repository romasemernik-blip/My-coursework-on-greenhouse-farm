#pragma once
#include <stdexcept>
#include <string>
#include <QDebug>

// Базовое исключение предметной области. Логирование здесь гарантирует,
// что любое исключение Greenhouse_exception и его наследников будет записано
// в системный журнал независимо от того, где оно было выброшено и перехвачено.
class Greenhouse_exception : public std::runtime_error {
public:
    explicit Greenhouse_exception(const std::string& message)
        : std::runtime_error(message) {
        qCritical().noquote() << "[DOMAIN_ERROR]" << QString::fromUtf8(message.c_str());
    }

    ~Greenhouse_exception() override = default;
};
