#pragma once

#include <cmath>
#include <cstdio>
#include <string>

namespace boron::studio {

// "1.25 m"
inline std::string Amount(float value, const char* unit, int decimals = 2) {
    if (std::abs(value) < 0.5f * std::pow(10.0f, static_cast<float>(-decimals))) value = 0;  // never "-0.0"
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%.*f %s", decimals, static_cast<double>(value), unit);
    return buf;
}

}  // namespace boron::studio
