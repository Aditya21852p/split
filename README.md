# split

A command-line expense splitter. You record who paid for what, it works out
everyone's net position and prints the payments that settle the group.

```
$ split examples/flatmates.txt
Balances (paid - owed):
  A                +474.50
  B                 -33.34
  C                -307.83
  D                -133.33

Settlements:
  C pays A 307.83
  D pays A 133.33
  B pays A 33.34
```

C++17, no dependencies outside the standard library.

## Build

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Or without CMake:

```sh
g++ -std=c++17 -O2 -Isrc src/*.cpp -o split
g++ -std=c++17 -O2 -Isrc tests/test_split.cpp src/money.cpp src/ledger.cpp src/settle.cpp -o split_tests
```

## Input format

One statement per line. Blank lines and `# comments` are ignored.

```
people A, B, C, D
A paid 900 for A, B, C
A paid 1000 for A 200, B 800
```

| Line | Meaning |
| --- | --- |
| `people A, B, C` | declares the group, in this order. Must come before any expense. |
| `NAME paid AMOUNT for A, B, C` | equal split of `AMOUNT` across the listed people |
| `NAME paid AMOUNT for A 200, B 800` | custom split; the shares must add up to `AMOUNT` |

Names may not contain spaces or commas. `paid` and `for` are case-insensitive.
Amounts are decimal rupees (`900`, `251.5`, `0.07`); more than two decimal
places is an error, because there is no such thing as a third of a paisa here.

Malformed input is reported with a line number and a non-zero exit code:

```
$ echo 'A paid 100 for C' | split
error: line 1: unknown person 'A'
```

Run `split --help` for a reminder, or pass a file path; with no argument it
reads standard input.

## Data model

```
Expense { payer, total, shares[] }   // shares[i].amount sums to total
Transfer { from, to, amount }        // from pays to amount
```

`settleUp()` takes only a balance vector, not a list of expenses. Settlement
needs nothing else, and keeping it that narrow is what makes it easy to test
with plain integers.

## How it works

### 1. Money is an integer

Every amount is stored as `long long` **paise** (1 rupee = 100 paise). There is
no floating point anywhere in the program, including the parser: `"251.5"` is
split on the decimal point and built digit by digit into `25150`.

The reason is a hard invariant. Balances must sum to **exactly** zero, or the
settlement loop leaves a stray paise that no payment can clear. `double` cannot
promise that (`0.1 + 0.2 != 0.3`), so `computeBalances()` asserts the sum and
throws if it is ever non-zero.

### 2. Splitting an expense

```
base      = total / participants
remainder = total % participants
```

The first `remainder` people, in the order listed, pay `base + 1`; everyone
else pays `base`. So 400 rupees among B, C, D is `133.34, 133.33, 133.33`.

Someone has to absorb the odd paise. Picking the first listed person makes the
rule deterministic and easy to state, which matters more than which person it
is: the shares always sum to the amount paid, so no value is created or lost.

### 3. Balances

```
balance[i] = sum(i paid) - sum(i owes)
```

Positive means the person is owed money (creditor), negative means they owe
(debtor), zero means they are already even and can be dropped entirely.

### 4. Settlement

Two max-heaps: one of creditors keyed by credit, one of debtors keyed by debt.

```
while both heaps non-empty:
    (credit, c) = pop largest creditor
    (debt,   d) = pop largest debtor
    paid = min(credit, debt)
    print "d pays c paid"
    push back c with credit - paid if non-zero
    push back d with debt   - paid if non-zero
```

Paying the minimum is what keeps the loop sane: the smaller balance lands on
exactly zero and the larger one shrinks without changing sign, so a creditor
never turns into a debtor mid-run. At least one person is fully settled per
iteration, so the loop runs at most `n - 1` times and never cycles.

Both heaps hold `(amount, index)` pairs, so equal amounts are ordered by index.
Without that tie-break the output order would depend on heap internals and the
golden tests in `tests/test_split.cpp` would be flaky.

### 5. Complexity

With `n` people:

- building both heaps: `O(n)`
- at most `n - 1` iterations, each `O(log n)` heap work
- **time `O(n log n)`, space `O(n)`, at most `n - 1` printed payments**

Parsing is separate and larger in practice: `O(E * k)` for `E` expenses with
`k` participants each.

### 6. Why greedy, and where it stops being optimal

What holds for any input:

- the sum of balances is zero before and after every payment
- no balance ever changes sign
- the number of payments is at most `n - 1`

The theoretical floor is `ceil(z / 2)` payments for `z` non-zero people, since
one payment clears at most two balances, so greedy is within roughly a factor
of two. It is exactly optimal for the common shapes: one person fronting a bill,
two-person debts, and any set that reduces to a chain.

It is **not** guaranteed to find the minimum. The true minimum is
`z - k`, where `k` is the largest number of disjoint groups that each sum to
zero. Finding `k` contains subset-sum, so it is NP-hard. Greedy can destroy a
zero-sum group by grabbing the largest pair first:

```
X = +6, Y = +5, P = -5, Q = -4, R = -2     (rupees)

optimal (3 payments):  P pays Y 5, Q pays X 4, R pays X 2
                       groups {5,-5} and {6,-4,-2}
greedy  (4 payments):  P pays X 5, Q pays Y 4, R pays X 1, R pays Y 1
```

`testGreedyIsNotOptimal()` pins that behaviour down, so the limitation is
documented rather than implied. A production system would run greedy, then
search for zero-sum groups among the leftovers.

## Edge cases covered

| Case | Behaviour |
| --- | --- |
| everyone already even | prints `Everyone is settled up.`, no payments |
| one person paid for the group | `n - 1` payments, all pointing at that payer |
| uneven split (`400` among three) | remainder paise go to the first listed people |
| single paise debt | one transfer of 1 paise, no rounding to zero |
| custom split does not add up | parse error naming both totals |
| unknown or duplicate person | parse error with line number |
| payer not in the group | parse error with line number |

## Tests

`tests/test_split.cpp` is self-contained (no framework, no network, no data
files) and covers money parsing and formatting, the equal-split remainder rule,
the full worked example, custom splits, the one-payer case, zero balances, the
single-paise case, the greedy counterexample, every parser error path, and a
500-case randomized property check: for random balances summing to zero, the
transfers must zero every balance, stay positive, and number at most `z - 1`.

```
$ ./split_tests
All 7367 checks passed.
```

## Layout

```
src/model.hpp    Person, Share, Expense, Transfer, settleUp() contract
src/money.hpp/.cpp   paise parsing and formatting
src/ledger.hpp/.cpp  input parser, equal splitting, balance computation
src/settle.cpp       greedy settlement
src/main.cpp         CLI and output formatting
tests/test_split.cpp test suite
examples/            sample ledgers
```

## Limitations

- one currency, no exchange rates
- no persistence: the ledger is re-read on every run
- no per-person "who owes whom" history, only the final settlement
- greedy settlement, as described above: at most `n - 1` payments, not always
  the provable minimum
