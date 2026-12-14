// Self-contained test suite: no external framework, no network, no test data
// files. Build with CMake and run the split_tests target, or `ctest`.
#include <algorithm>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "ledger.hpp"
#include "model.hpp"
#include "money.hpp"

namespace {

int g_checks = 0;
int g_failures = 0;

void expect(bool ok, const std::string& what, int line) {
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::cout << "FAIL (line " << line << "): " << what << '\n';
    }
}

template <typename A, typename B>
void expectEq(const A& actual, const B& expected, const std::string& what, int line) {
    ++g_checks;
    if (!(actual == expected)) {
        ++g_failures;
        std::cout << "FAIL (line " << line << "): " << what << "\n  actual:   " << actual << "\n  expected: "
                  << expected << '\n';
    }
}

#define CHECK(cond) expect((cond), #cond, __LINE__)
#define CHECK_EQ(actual, expected) expectEq((actual), (expected), #actual " == " #expected, __LINE__)

std::string joinBalances(const std::vector<split::Paise>& balances) {
    std::string out;
    for (std::size_t i = 0; i < balances.size(); ++i) {
        if (i != 0) {
            out += ',';
        }
        out += std::to_string(balances[i]);
    }
    return out;
}

// `from` pays `to`, so from's balance rises towards zero and to's falls.
std::vector<split::Paise> applyTransfers(std::vector<split::Paise> balances,
                                         const std::vector<split::Transfer>& transfers) {
    for (const split::Transfer& transfer : transfers) {
        balances[transfer.from] += transfer.amount;
        balances[transfer.to] -= transfer.amount;
    }
    return balances;
}

bool allZero(const std::vector<split::Paise>& balances) {
    return std::all_of(balances.begin(), balances.end(), [](split::Paise p) { return p == 0; });
}

int nonZeroCount(const std::vector<split::Paise>& balances) {
    int count = 0;
    for (const split::Paise balance : balances) {
        if (balance != 0) {
            ++count;
        }
    }
    return count;
}

split::Ledger parse(const std::string& text) {
    std::istringstream in(text);
    return split::parseLedger(in);
}

bool rejects(const std::string& text) {
    try {
        parse(text);
    } catch (const split::ParseError&) {
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------

void testMoneyParsing() {
    CHECK_EQ(split::parseAmount("900"), 90000);
    CHECK_EQ(split::parseAmount("251.5"), 25150);
    CHECK_EQ(split::parseAmount("0.07"), 7);
    CHECK_EQ(split::parseAmount(" 12 "), 1200);
    CHECK_EQ(split::parseAmount("0"), 0);

    CHECK_EQ(split::formatAmount(90000), std::string("900"));
    CHECK_EQ(split::formatAmount(25150), std::string("251.50"));
    CHECK_EQ(split::formatAmount(7), std::string("0.07"));
    CHECK_EQ(split::formatAmount(3410), std::string("34.10"));
    CHECK_EQ(split::formatAmount(-3400), std::string("-34"));

    // 0.1 + 0.2 style problems cannot happen, but bad input must be rejected.
    CHECK(rejects("people A, B\nA paid 1.234 for A\n"));
    bool threw = false;
    try {
        split::parseAmount("abc");
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

void testEqualSplit() {
    const std::vector<split::Share> shares = split::splitEqually(100, {0, 1, 2});
    CHECK_EQ(static_cast<int>(shares.size()), 3);
    CHECK_EQ(shares[0].amount, 34);
    CHECK_EQ(shares[1].amount, 33);
    CHECK_EQ(shares[2].amount, 33);

    // A single paise still has to land somewhere.
    const std::vector<split::Share> one = split::splitEqually(1, {5, 6, 7});
    CHECK_EQ(one[0].amount, 1);
    CHECK_EQ(one[1].amount, 0);
    CHECK_EQ(one[2].amount, 0);

    // Large amounts stay exact.
    const std::vector<split::Share> big = split::splitEqually(100000000000000, {0, 1, 2});
    split::Paise sum = 0;
    for (const split::Share& share : big) {
        sum += share.amount;
    }
    CHECK_EQ(sum, 100000000000000);
}

void testDocumentedExample() {
    const split::Ledger ledger = parse(
        "# flat share\n"
        "people A, B, C, D\n"
        "A paid 900 for A, B, C\n"
        "B paid 400 for B, C, D\n"
        "C paid 251 for A, C\n");
    CHECK_EQ(static_cast<int>(ledger.people.size()), 4);
    CHECK_EQ(static_cast<int>(ledger.expenses.size()), 3);
    // 40000 paise / 3 = 13333 with 1 paise left over, absorbed by B as first listed.
    CHECK_EQ(ledger.expenses[1].shares[0].amount, 13334);

    const std::vector<split::Paise> balances = split::computeBalances(ledger);
    CHECK_EQ(joinBalances(balances), std::string("47450,-3334,-30783,-13333"));
}

void testDocumentedSettlement() {
    const std::vector<split::Paise> balances{47450, -3334, -30783, -13333};
    const std::vector<split::Transfer> transfers = split::settleUp(balances);

    CHECK_EQ(static_cast<int>(transfers.size()), 3);
    CHECK_EQ(transfers[0].from, 2);
    CHECK_EQ(transfers[0].to, 0);
    CHECK_EQ(transfers[0].amount, 30783);
    CHECK_EQ(transfers[1].from, 3);
    CHECK_EQ(transfers[1].to, 0);
    CHECK_EQ(transfers[1].amount, 13333);
    CHECK_EQ(transfers[2].from, 1);
    CHECK_EQ(transfers[2].to, 0);
    CHECK_EQ(transfers[2].amount, 3334);

    CHECK(allZero(applyTransfers(balances, transfers)));
}

void testCustomSplit() {
    const split::Ledger ledger = parse("people A B\nA paid 1000 for A 200, B 800\n");
    const std::vector<split::Paise> balances = split::computeBalances(ledger);
    CHECK_EQ(joinBalances(balances), std::string("80000,-80000"));

    const std::vector<split::Transfer> transfers = split::settleUp(balances);
    CHECK_EQ(static_cast<int>(transfers.size()), 1);
    CHECK_EQ(transfers[0].from, 1);
    CHECK_EQ(transfers[0].to, 0);
    CHECK_EQ(transfers[0].amount, 80000);
}

void testOnePayer() {
    const split::Ledger ledger = parse("people A B C D\nA paid 900 for A, B, C, D\n");
    const std::vector<split::Paise> balances = split::computeBalances(ledger);
    CHECK_EQ(joinBalances(balances), std::string("67500,-22500,-22500,-22500"));

    const std::vector<split::Transfer> transfers = split::settleUp(balances);
    CHECK_EQ(static_cast<int>(transfers.size()), 3);
    for (const split::Transfer& transfer : transfers) {
        CHECK_EQ(transfer.to, 0);
        CHECK_EQ(transfer.amount, 22500);
    }
    CHECK(allZero(applyTransfers(balances, transfers)));
}

void testZeroBalances() {
    const std::vector<split::Paise> balances{0, 0, 0};
    CHECK(split::settleUp(balances).empty());
    CHECK(split::settleUp({}).empty());

    // Two people who already net out need no payment at all.
    const split::Ledger ledger = parse("people A B\nA paid 100 for A, B\nB paid 100 for A, B\n");
    CHECK(allZero(split::computeBalances(ledger)));
    CHECK(split::settleUp(split::computeBalances(ledger)).empty());
}

void testSinglePaise() {
    const std::vector<split::Paise> balances{1, -1};
    const std::vector<split::Transfer> transfers = split::settleUp(balances);
    CHECK_EQ(static_cast<int>(transfers.size()), 1);
    CHECK_EQ(transfers[0].amount, 1);
    CHECK(allZero(applyTransfers(balances, transfers)));
}

void testGreedyIsNotOptimal() {
    // X=+6, Y=+5, P=-5, Q=-4, R=-2 (shown in rupees).
    // Optimal: P->Y 5, Q->X 4, R->X 2 (3 payments, two zero-sum groups).
    // Greedy takes the largest pair first that breaks both groups: 4 payments.
    const std::vector<split::Paise> balances{600, 500, -500, -400, -200};
    const std::vector<split::Transfer> transfers = split::settleUp(balances);
    CHECK_EQ(static_cast<int>(transfers.size()), 4);
    CHECK(allZero(applyTransfers(balances, transfers)));
}

void testRandomProperties() {
    std::mt19937 rng(20260101u);
    std::uniform_int_distribution<int> peopleDist(2, 12);
    std::uniform_int_distribution<int> amountDist(-5000, 5000);

    for (int trial = 0; trial < 500; ++trial) {
        const int n = peopleDist(rng);
        std::vector<split::Paise> balances(static_cast<std::size_t>(n), 0);
        split::Paise sum = 0;
        for (int i = 0; i + 1 < n; ++i) {
            balances[i] = amountDist(rng);
            sum += balances[i];
        }
        balances[n - 1] = -sum;

        const std::vector<split::Paise> before = balances;
        const std::vector<split::Transfer> transfers = split::settleUp(balances);

        CHECK_EQ(joinBalances(balances), joinBalances(before));  // caller's vector untouched
        CHECK(allZero(applyTransfers(balances, transfers)));
        CHECK(static_cast<int>(transfers.size()) <= std::max(0, nonZeroCount(balances) - 1));
        for (const split::Transfer& transfer : transfers) {
            CHECK(transfer.amount > 0);
            CHECK(transfer.from != transfer.to);
        }
        if (g_failures > 0) {
            break;  // one report is enough, do not repeat 499 times
        }
    }
}

void testParserAcceptance() {
    // Keywords are case-insensitive and comments may follow an expense.
    const split::Ledger ledger = parse("PEOPLE A B\n\nA PAID 100 FOR A, B   # lunch\n");
    CHECK_EQ(static_cast<int>(ledger.expenses.size()), 1);
    CHECK_EQ(joinBalances(split::computeBalances(ledger)), std::string("5000,-5000"));

    // A one-person custom split is legal.
    CHECK(!rejects("people A B\nA paid 100 for A 100\n"));
}

void testParserErrors() {
    CHECK(rejects("people A, B\nA paid 100 for C\n"));            // unknown participant
    CHECK(rejects("A paid 100 for A\n"));                         // no people line
    CHECK(rejects("people A, A\n"));                              // duplicate person
    CHECK(rejects("people A, B\nA paid 100 for A 10, B 20\n"));   // shares != total
    CHECK(rejects("people A, B\nA payed 100 for A\n"));           // misspelled keyword
    CHECK(rejects("people A, B\nA paid 1.234 for A\n"));          // three decimals
    CHECK(rejects("people A, B\nA paid 100 for A 50 B\n"));       // dangling pair
    CHECK(rejects("people A\nB paid 100 for A\n"));               // unknown payer
}

}  // namespace

int main() {
    testMoneyParsing();
    testEqualSplit();
    testDocumentedExample();
    testDocumentedSettlement();
    testCustomSplit();
    testOnePayer();
    testZeroBalances();
    testSinglePaise();
    testGreedyIsNotOptimal();
    testRandomProperties();
    testParserAcceptance();
    testParserErrors();

    if (g_failures == 0) {
        std::cout << "All " << g_checks << " checks passed.\n";
        return 0;
    }
    std::cout << g_failures << " of " << g_checks << " checks failed.\n";
    return 1;
}
