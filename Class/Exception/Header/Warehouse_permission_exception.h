#pragma once
#include "Class/Exception/Header/Greenhouse_exception.h"
class Warehouse_permission_exception : public Greenhouse_exception {
public:
    Warehouse_permission_exception() : Greenhouse_exception("Недостаточно прав: управление складами доступно только администратору.") {}
};
