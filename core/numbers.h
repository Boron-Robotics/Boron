#pragma once

#include <optional>
#include <string>
#include <string_view>

// Numbers as people read and write them.
namespace boron::core {

// "0.25", "0,25", "3e-4" or "0.25 kg" when the unit is kg. Nothing for text that is not clearly one number.
std::optional<double> ParseNumber(std::string_view text, std::string_view unit = {});
// As short as possible, without an exponent: 0.0003, 20, 1.5.
std::string FormatNumber(double value);

}  // namespace boron::core
