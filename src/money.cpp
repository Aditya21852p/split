#include "money.hpp"

#include <limits>
#include <stdexcept>

namespace split {
namespace {

std::string_view trim(std::string_view text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t' || text[begin] == '\r')) {
        ++begin;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\r')) {
        --end;
    }
    return text.substr(begin, end - begin);
}

bool isDigit(char c) { return c >= '0' && c <= '9'; }

}  // namespace

Paise parseAmount(std::string_view text) {
    const std::string_view s = trim(text);
    if (s.empty()) {
        throw std::invalid_argument("amount is empty");
    }

    // Split on the decimal point. Integer paise, so no floating point anywhere.
    const std::size_t dot = s.find('.');
    const std::string_view whole = (dot == std::string_view::npos) ? s : s.substr(0, dot);
    const std::string_view frac = (dot == std::string_view::npos) ? std::string_view{} : s.substr(dot + 1);

    if (whole.empty()) {
        throw std::invalid_argument("amount needs a digit before the decimal point: '" + std::string(s) + "'");
    }
    if (frac.size() > 2) {
        throw std::invalid_argument("amount has more than two decimal places: '" + std::string(s) + "'");
    }

    Paise rupees = 0;
    for (const char c : whole) {
        if (!isDigit(c)) {
            throw std::invalid_argument("amount is not a number: '" + std::string(s) + "'");
        }
        // Check before multiplying so a long digit string cannot overflow.
        if (rupees > (std::numeric_limits<Paise>::max() - 9) / 10) {
            throw std::invalid_argument("amount is too large: '" + std::string(s) + "'");
        }
        rupees = rupees * 10 + (c - '0');
    }
    if (rupees > std::numeric_limits<Paise>::max() / 100) {
        throw std::invalid_argument("amount is too large: '" + std::string(s) + "'");
    }

    Paise paise = rupees * 100;
    for (std::size_t i = 0; i < frac.size(); ++i) {
        const char c = frac[i];
        if (!isDigit(c)) {
            throw std::invalid_argument("amount is not a number: '" + std::string(s) + "'");
        }
        paise += static_cast<Paise>(c - '0') * (i == 0 ? 10 : 1);
    }
    return paise;
}

std::string formatAmount(Paise paise) {
    std::string out;
    if (paise < 0) {
        out.push_back('-');
        paise = -paise;
    }
    out += std::to_string(paise / 100);
    const Paise cents = paise % 100;
    if (cents != 0) {
        out.push_back('.');
        out.push_back(static_cast<char>('0' + cents / 10));
        out.push_back(static_cast<char>('0' + cents % 10));
    }
    return out;
}

}  // namespace split
