#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace split {

// All money is integer paise. 1 rupee == 100 paise.
// Never use double: balances must sum to exactly zero.
using Paise = std::int64_t;

struct Person {
    std::string name;
};

// One person's share of one expense.
struct Share {
    int person;    // index into the people vector
    Paise amount;  // what this person owes for this expense
};

struct Expense {
    int payer;                  // index into the people vector
    Paise total;                // amount the payer actually paid
    std::vector<Share> shares;  // invariant: sum(shares[i].amount) == total
};

// One settlement payment: `from` pays `to` `amount` paise.
// Applying a payment to a balance vector is:
//   balances[from] += amount;   // a debtor moves towards zero
//   balances[to]   -= amount;   // a creditor moves towards zero
struct Transfer {
    int from;
    int to;
    Paise amount;
};

// balances[i] = (what i paid) - (what i owes), in paise.
// Precondition: sum(balances) == 0.
// Postcondition: applying every returned Transfer to `balances` yields all
// zeros. People already at exactly 0 never appear in the output.
// The input vector must not be modified.
std::vector<Transfer> settleUp(std::vector<Paise> balances);

}  // namespace split
