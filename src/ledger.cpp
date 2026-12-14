#include "ledger.hpp"

#include <cctype>
#include <stdexcept>

#include "money.hpp"

namespace split {
namespace {

std::string toLower(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

bool equalsIgnoreCase(std::string_view text, std::string_view expected) {
    return toLower(text) == expected;
}

// Removes a trailing '# comment' and surrounding whitespace.
std::string stripComment(std::string_view line) {
    const std::size_t hash = line.find('#');
    if (hash != std::string_view::npos) {
        line = line.substr(0, hash);
    }
    std::size_t begin = 0;
    std::size_t end = line.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(line[begin]))) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(line[end - 1]))) {
        --end;
    }
    return std::string(line.substr(begin, end - begin));
}

// Comma and whitespace are both separators, so "A, B" and "A B" tokenise the
// same way. Names therefore cannot contain either.
std::vector<std::string> tokenize(std::string_view line) {
    std::vector<std::string> tokens;
    std::string current;
    for (const char c : line) {
        if (c == ',' || std::isspace(static_cast<unsigned char>(c))) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) {
        tokens.push_back(current);
    }
    return tokens;
}

Paise amountOrThrow(const std::string& token, int line, const std::string& context) {
    try {
        return parseAmount(token);
    } catch (const std::invalid_argument& e) {
        throw ParseError(line, context + ": " + e.what());
    }
}

}  // namespace

int Ledger::indexOf(std::string_view name) const {
    for (std::size_t i = 0; i < people.size(); ++i) {
        if (people[i].name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::vector<Share> splitEqually(Paise total, const std::vector<int>& people) {
    if (people.empty()) {
        throw std::invalid_argument("cannot split among zero people");
    }
    const Paise count = static_cast<Paise>(people.size());
    const Paise base = total / count;
    // The first `remainder` people in the listed order absorb one extra paise,
    // so the shares always sum to exactly `total`.
    const Paise remainder = total % count;

    std::vector<Share> shares;
    shares.reserve(people.size());
    for (std::size_t i = 0; i < people.size(); ++i) {
        const Paise extra = static_cast<Paise>(i) < remainder ? 1 : 0;
        shares.push_back(Share{people[i], base + extra});
    }
    return shares;
}

std::vector<Paise> computeBalances(const Ledger& ledger) {
    std::vector<Paise> balances(ledger.people.size(), 0);
    for (const Expense& expense : ledger.expenses) {
        balances[expense.payer] += expense.total;
        for (const Share& share : expense.shares) {
            balances[share.person] -= share.amount;
        }
    }

    Paise sum = 0;
    for (const Paise balance : balances) {
        sum += balance;
    }
    if (sum != 0) {
        throw std::logic_error("internal error: balances do not sum to zero");
    }
    return balances;
}

Ledger parseLedger(std::istream& in) {
    Ledger ledger;
    std::string raw;
    int lineNumber = 0;

    while (std::getline(in, raw)) {
        ++lineNumber;
        const std::string line = stripComment(raw);
        if (line.empty()) {
            continue;
        }
        const std::vector<std::string> tokens = tokenize(line);

        if (equalsIgnoreCase(tokens[0], "people")) {
            if (tokens.size() < 2) {
                throw ParseError(lineNumber, "'people' needs at least one name");
            }
            for (std::size_t i = 1; i < tokens.size(); ++i) {
                if (ledger.indexOf(tokens[i]) != -1) {
                    throw ParseError(lineNumber, "duplicate person '" + tokens[i] + "'");
                }
                ledger.people.push_back(Person{tokens[i]});
            }
            continue;
        }

        if (tokens.size() < 5) {
            throw ParseError(lineNumber,
                             "expected '<name> paid <amount> for <people>', got '" + line + "'");
        }
        if (!equalsIgnoreCase(tokens[1], "paid")) {
            throw ParseError(lineNumber, "expected 'paid' after the payer name, got '" + tokens[1] + "'");
        }
        if (!equalsIgnoreCase(tokens[3], "for")) {
            throw ParseError(lineNumber, "expected 'for' after the amount, got '" + tokens[3] + "'");
        }

        const int payer = ledger.indexOf(tokens[0]);
        if (payer == -1) {
            throw ParseError(lineNumber, "unknown person '" + tokens[0] + "'");
        }
        const Paise total = amountOrThrow(tokens[2], lineNumber, "payer amount");

        // Every token after 'for' names a declared person -> equal split.
        std::vector<int> participants;
        bool allNames = true;
        for (std::size_t i = 4; i < tokens.size(); ++i) {
            const int index = ledger.indexOf(tokens[i]);
            if (index == -1) {
                allNames = false;
                break;
            }
            participants.push_back(index);
        }

        Expense expense;
        expense.payer = payer;
        expense.total = total;

        if (allNames) {
            expense.shares = splitEqually(total, participants);
        } else {
            // Otherwise: alternating <name> <amount> pairs.
            if ((tokens.size() - 4) % 2 != 0) {
                throw ParseError(lineNumber,
                                 "custom split needs '<name> <amount>' pairs after 'for'");
            }
            Paise sum = 0;
            for (std::size_t i = 4; i + 1 < tokens.size(); i += 2) {
                const int index = ledger.indexOf(tokens[i]);
                if (index == -1) {
                    throw ParseError(lineNumber, "unknown person '" + tokens[i] + "'");
                }
                const Paise share = amountOrThrow(tokens[i + 1], lineNumber, "share for '" + tokens[i] + "'");
                expense.shares.push_back(Share{index, share});
                sum += share;
            }
            if (sum != total) {
                throw ParseError(lineNumber, "shares add up to " + formatAmount(sum) + " but the payer paid " +
                                                 formatAmount(total));
            }
        }

        ledger.expenses.push_back(std::move(expense));
    }

    return ledger;
}

}  // namespace split
