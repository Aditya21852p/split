#pragma once

#include <istream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "model.hpp"

namespace split {

// Thrown by parseLedger with the 1-based line number of the offending line.
class ParseError : public std::runtime_error {
public:
    ParseError(int line, const std::string& message)
        : std::runtime_error("line " + std::to_string(line) + ": " + message), line_(line) {}

    int line() const { return line_; }

private:
    int line_;
};

struct Ledger {
    std::vector<Person> people;
    std::vector<Expense> expenses;

    // Index of `name` in `people`, or -1 when the person is not declared.
    int indexOf(std::string_view name) const;
};

// Reads the ledger format:
//
//   # comment
//   people A, B, C
//   A paid 900 for A, B, C          <- equal split
//   A paid 1000 for A 200, B 800    <- custom split (shares must sum to the total)
//
// Blank lines and lines whose first non-space character is '#' are ignored.
// Names may not contain spaces or commas, and must be declared before use.
std::vector<Share> splitEqually(Paise total, const std::vector<int>& people);

// balances[i] = (what i paid) - (what i owes), in paise. Always sums to zero.
std::vector<Paise> computeBalances(const Ledger& ledger);

Ledger parseLedger(std::istream& in);

}  // namespace split
