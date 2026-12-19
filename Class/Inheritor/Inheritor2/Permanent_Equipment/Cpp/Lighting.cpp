#include "Class/Inheritor/Inheritor2/Permanent_Equipment/Header/Lighting.h"
#include "Class/Exception/Header/All_exception.h"
#include <cmath>

Lighting::Lighting(std::string_view name, double energy_requirement, double brightness, double spectrum_nm)
    : Permanent_equipment(name, energy_requirement), brightness_(brightness), spectrum_nm_(spectrum_nm) 
{
    if (!std::isfinite(brightness) || brightness < 0.0 || brightness > 100.0)
        throw Invalid_argument_exception("brightness", "must be finite and in [0, 100]");
    if (!std::isfinite(spectrum_nm) || spectrum_nm < 380.0 || spectrum_nm > 780.0)
        throw Invalid_argument_exception("spectrum_nm", "must be finite and in [380, 780]");
}

std::string Lighting::get_type() const { return "Lighting"; }

double Lighting::get_brightness()  const noexcept { return brightness_; }
double Lighting::get_spectrum_nm() const noexcept { return spectrum_nm_; }

void Lighting::set_brightness(double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 100.0)
        throw Invalid_argument_exception("brightness", "must be finite and in [0, 100]");
    brightness_ = value;
}

void Lighting::set_spectrum(double nm) {
    if (!std::isfinite(nm) || nm < 380.0 || nm > 780.0)
        throw Invalid_argument_exception("spectrum_nm", "must be finite and in [380, 780]");
    spectrum_nm_ = nm;
}