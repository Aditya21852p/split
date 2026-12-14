#include "model.hpp"

#include <algorithm>
#include <queue>
#include <stdexcept>
#include <utility>
#include <vector>

namespace split {

std::vector<Transfer> settleUp(std::vector<Paise> balances) {
    // Both heaps store (amount, person index). Using a pair means ties break on
    // the index, so the same input always produces the same output.
    using Item = std::pair<Paise, int>;

    std::priority_queue<Item> creditors;  // person is owed this much
    std::priority_queue<Item> debtors;    // person owes this much

    for (int person = 0; person < static_cast<int>(balances.size()); ++person) {
        if (balances[person] > 0) {
            creditors.emplace(balances[person], person);
        } else if (balances[person] < 0) {
            debtors.emplace(-balances[person], person);
        }
        // Exactly zero: already settled, never enters either heap.
    }

    std::vector<Transfer> transfers;
    while (!creditors.empty() && !debtors.empty()) {
        const Item creditor = creditors.top();
        creditors.pop();
        const Item debtor = debtors.top();
        debtors.pop();

        // Paying the minimum keeps both balances on their original side: the
        // smaller one lands exactly on zero, the larger one shrinks.
        const Paise paid = std::min(creditor.first, debtor.first);
        transfers.push_back(Transfer{debtor.second, creditor.second, paid});

        if (creditor.first > paid) {
            creditors.emplace(creditor.first - paid, creditor.second);
        }
        if (debtor.first > paid) {
            debtors.emplace(debtor.first - paid, debtor.second);
        }
    }

    // Invariant: balances sum to zero, so one heap cannot drain before the
    // other. If this trips, the caller passed inconsistent balances.
    if (!creditors.empty() || !debtors.empty()) {
        throw std::invalid_argument("settleUp: balances do not sum to zero");
    }
    return transfers;
}

}  // namespace split
