#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "ledger.hpp"
#include "model.hpp"
#include "money.hpp"

namespace {

void printUsage(std::ostream& out, const char* program) {
    out << "Usage: " << program << " [file]\n\n"
        << "Reads a ledger from `file`, or from standard input when no file is given.\n\n"
        << "Format:\n"
        << "  # comments and blank lines are ignored\n"
        << "  people A, B, C\n"
        << "  A paid 900 for A, B, C           equal split\n"
        << "  A paid 1000 for A 200, B 800     custom split\n";
}

std::string signedAmount(split::Paise paise) {
    const std::string text = split::formatAmount(paise);
    return paise > 0 ? "+" + text : text;
}

}  // namespace

int main(int argc, char** argv) {
    std::string path;
    if (argc > 2) {
        printUsage(std::cerr, argv[0]);
        return 2;
    }
    if (argc == 2) {
        const std::string arg = argv[1];
        if (arg == "-h" || arg == "--help") {
            printUsage(std::cout, argv[0]);
            return 0;
        }
        path = arg;
    }

    std::ifstream file;
    std::istream* input = &std::cin;
    if (!path.empty()) {
        file.open(path);
        if (!file) {
            std::cerr << "error: cannot open '" << path << "'\n";
            return 1;
        }
        input = &file;
    }

    try {
        const split::Ledger ledger = split::parseLedger(*input);
        const std::vector<split::Paise> balances = split::computeBalances(ledger);
        const std::vector<split::Transfer> transfers = split::settleUp(balances);

        std::cout << "Balances (paid - owed):\n";
        for (std::size_t i = 0; i < ledger.people.size(); ++i) {
            std::cout << "  " << std::left << std::setw(12) << ledger.people[i].name << std::right << std::setw(12)
                      << signedAmount(balances[i]) << '\n';
        }
        std::cout << '\n';

        if (transfers.empty()) {
            std::cout << "Everyone is settled up.\n";
            return 0;
        }

        std::cout << "Settlements:\n";
        for (const split::Transfer& transfer : transfers) {
            std::cout << "  " << ledger.people[transfer.from].name << " pays "
                      << ledger.people[transfer.to].name << ' ' << split::formatAmount(transfer.amount) << '\n';
        }
        return 0;
    } catch (const split::ParseError& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
