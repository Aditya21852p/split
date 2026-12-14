#pragma once

#include <string>
#include <string_view>

#include "model.hpp"

namespace split {

// Parses a decimal rupee amount into paise.
//   "900"    -> 90000
//   "251.5"  -> 25150
//   "0.07"   -> 7
// Throws std::invalid_argument for anything else, including negative values,
// empty strings and more than two decimal places.
Paise parseAmount(std::string_view text);

// Renders paise as rupees without trailing zeros:
//   90000 -> "900", 25150 -> "251.50", 7 -> "0.07", -3400 -> "-34"
std::string formatAmount(Paise paise);

}  // namespace split
