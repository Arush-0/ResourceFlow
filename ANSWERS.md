# Assignment_2 
# ARUSH SAMANTH
# MT26030
## Q1 - Journal
* Journal publicly inherits from Resource and represents a print journal subscription.

* It stores ISSN, issues per year, and subscription years.

* Subscription years default to 1. Values below 1 throw std::invalid\_argument.

* The unit price is the annual subscription price for one copy.

* Cost is calculated as unitPrice \* copies \* subscriptionYears.

* Issues per year do not multiply the annual subscription price.

* Journal has its own ResourceCategory and is registered in categoryName() and kAllCategories.

* Tests cover default and multi-year pricing, invalid inputs, polymorphism, printed fields, quotas, and unchanged state after rejected purchases. The demo shows a purchase and quota rejection.


## Q2 – EBook 
- `EBook` derives from `ElectronicResource`; fields: authors, ISBN, `FileFormat`
  (PDF/EPUB/HTML) and `drmProtected`. It does not override `costFor`, so pricing is
  inherited unchanged (platformFee + unitPrice × seats).
- New `ResourceCategory::EBook` (added to `categoryName()` and `kAllCategories`) lets
  e-books have a quota separate from other electronic resources.
- `printDetails()` calls `ElectronicResource::printDetails()` first, then prints the
  new fields.
- **Written answer:** Book and EBook now duplicate the authors/ISBN data members,
  their accessors and the code that prints them (both call `joinAuthors()`). This can
  be avoided by moving the shared bibliographic data and printing into a small class
  (e.g. `BookInfo`) that both hold as a member (composition). Inheriting EBook from
  both Book and ElectronicResource would create a diamond (two `Resource`
  sub-objects) and need virtual inheritance, so composition is the simpler fix.

## Q3 – AudioBook and Thesis 
- **AudioBook** (narrator, duration in minutes) derives from `ElectronicResource`. An
  audiobook is delivered digitally and licensed per user seat, so it should be
  `isDigital()`, use the seat-based `costFor()` (platformFee + unitPrice × seats) and
  later get the electronic rules for discounts and tax (Part B). Deriving from `Book`
  would make it a print item (it has no binding or printed copies), so print-only
  rules such as the hardcover surcharge and the print bulk discount would apply to it
  wrongly. It has no category of its own, so it counts under the `ElectronicResource`
  quota. Duration must be at least 1 minute (`std::invalid_argument` otherwise).
- **Thesis** (university, degree, supervisor, plus author) derives directly from
  `Resource`. It is neither a published print book (no ISBN, edition or binding) nor a
  licensed online resource (no access URL, seats or platform fee), so neither `Book`
  nor `ElectronicResource` fits. Its unit price defaults to zero, so the inherited
  `costFor()` returns 0 ("usually free"); a price can still be given. The university
  is stored as the Resource's publisher. It has its own `ResourceCategory::Thesis`
  (added to `categoryName()` and `kAllCategories`) because `category()` is pure virtual.

## Q4 – Hardcover surcharge 
- `Book` now overrides `costFor()`: paperbacks cost `unitPrice × copies` as before;
  hardcovers cost `unitPrice × copies × 1.20` (`kHardcoverSurchargePercent = 20`).
- The surcharge is computed in integer minor units and rounded half up, so `Money`
  stays exact (no floating point). The listed `unitPrice()` is unchanged; only the
  cost of buying is affected.
- The base-class `Resource::costFor()` is called first, so the existing validation
  (`copies > 0`, otherwise `std::invalid_argument`) is kept.
- Because the cost is virtual, quotes, quota checks and the budget all see the
  surcharged price automatically (existing hardcover items in the demo now cost 20%
  more, as the question requires).

## Q5 – Bulk discounts 
- **Print items** (`Book`, `Journal`, and `Thesis`, which is also a print item) get 10%
  off the total when 10 or more copies are bought at once. The rule lives in one
  helper, `Resource::applyPrintBulkDiscount()`, so it is not repeated in each class
  (constants `kPrintBulkThreshold = 10`, `kPrintBulkDiscountPercent = 10`).
- For a hardcover `Book`, the 20% surcharge (Q4) is applied first and the bulk discount
  is applied to the surcharged total. For a `Journal` the discount applies to the whole
  subscription cost (copies × annual price × years).
- **Electronic resources:** the first 50 seats cost the full unit price and every seat
  beyond the 50th costs half price (`kFullPriceSeats = 50`, `kExtraSeatPricePercent =
  50`). The platform fee is charged once and is not discounted. `EBook` and `AudioBook`
  inherit this from `ElectronicResource` without any extra code.
- All arithmetic is done in integer minor units and rounded half up, so `Money` stays
  exact. Because `costFor()` is virtual, quotes, quota checks and the budget all use the
  discounted price automatically.

## Q6 – Taxes 
- New `TaxPolicy` class (`Tax.h`) with two configurable rates in percent: one for
  print items (`Book`, `Journal`, `Thesis`) and one for electronic items
  (`ElectronicResource`, `EBook`, `AudioBook`); `Resource::isDigital()` chooses which
  applies. Both default to 0%, so existing behaviour is unchanged until a rate is set.
  Rates are stored exactly (basis points); tax is rounded half up to a minor unit;
  negative rates throw `std::invalid_argument`.
- `Resource::costFor()` stays the pre-tax price. `AcquisitionManager` owns the policy
  (`setTaxPolicy`) and works out preTax, tax and post-tax total for every request.
- **Quotas are checked against the post-tax cost:** `canPurchase`, `purchase` and
  `processBatch` pass the post-tax total to `Budget::check`/`commit`, so the unit
  quota, spend quota and overall budget all see taxed money. The `Budget` therefore
  tracks post-tax spending (the money actually paid).
- `quote()` returns the post-tax price; the new `quotePreTax()` returns the price
  before tax.
- `PurchaseRecord` keeps `preTaxCost`, `tax` and `cost` (post-tax). Changing the policy
  affects later orders only; earlier records keep the tax they were charged.
- `printReport()` shows pre-tax, tax and post-tax for each order and the totals
  `Total pre-tax`, `Total tax` and `Total spent (post-tax)`
  (`totalPreTax()`, `totalTax()`, `totalSpent()`).

## Q7 – Limit on different titles per category 
- `Quota` has a new optional field `maxTitles` (default: no limit), so existing
  `{units, spend}` quotas behave exactly as before. `setQuota` rejects a negative limit
  with `std::invalid_argument`; a limit of 0 blocks every purchase in that category.
- `Budget` remembers the set of distinct resource ids bought in each category.
  A title that was already bought in the category never counts as a new title, so
  buying more copies of it is always allowed; only a new title beyond the limit is
  refused. The limit applies to each category separately (e.g. `EBook` and
  `ElectronicResource` have independent limits).
- Check order: unit quota, spend quota, title quota, then the overall budget (the
  three original checks keep their order). A violation throws `QuotaExceededError`
  from `commit` and changes nothing; `check` reports it as "<Category> title quota
  exceeded: ...".
- `check()` and `commit()` take an optional `resourceId`; calls without one (as in
  the old API) are not tracked and exempt from the title limit. `AcquisitionManager`
  passes the id in `canPurchase`, `purchase` and `processBatch`, so all three enforce
  the limit and rejected batch requests record the reason.
- `usageFor(c).titles` and `titlesRemaining(c)` expose the counts, and
  `Budget::print()` has a new "Titles used/max" column.

## Q8 – Cancellation 
- `AcquisitionManager::cancel(orderNo)` cancels an approved order and returns the new
  cancellation record. It throws `std::invalid_argument` (changing nothing) if the
  order does not exist, was rejected, is itself a cancellation, or was already
  cancelled.
- **History:** the original record is kept unchanged. A separate record is appended
  with `isCancellation = true` and `cancelsOrderNo`; its quantity and amounts are the
  negatives of the original's, so `totalSpent()`, `totalPreTax()` and `totalTax()` net
  out and always equal the budget's figures. `isCancelled(orderNo)` tells whether an
  order has been cancelled, and `printReport()` marks both records
  (`CANCELLATION [cancels #N]` / `[cancelled by #M]`).
- **Refund:** the amount refunded is the cost stored in the original record, so tax,
  surcharges and discounts are returned exactly even if the tax policy has changed
  since. The new `Budget::refund()` is the exact reverse of `commit()`: it returns the
  units, spend and overall budget, and throws `std::invalid_argument` (changing
  nothing) if more is refunded than was recorded.
- **Title quota (Q7):** `Budget` now counts units per title, so cancelling the last
  units of a title frees a title slot, while cancelling only part of a title's
  purchases keeps the title counted.
- **Holdings** are reduced by the cancelled quantity. Everything that can fail
  (order checks, holdings, refund) is validated before any state is changed.


## Q9. Department Budgets

### Objective
To maintain a separate budget and quotas for each department, such as Computer Science and Physics, and ensure that every purchase request is charged to the department specified in the request.

### Implementation
1. **Department-specific budgets:** Added support for registering departments with their own `Budget` objects using `addDepartment()`. Each department maintains its own total budget, spending limits, and category-wise quotas.

2. **Department identification:** Added a `department` field to `PurchaseRequest` and `PurchaseRecord`. This identifies which department is responsible for a purchase and records the department in the purchase history.

3. **Department-aware purchase validation:** Implemented an overloaded `canPurchase()` method that checks whether the requested department exists and whether the purchase satisfies its budget and quota restrictions.

4. **Department-specific purchases:** Implemented `purchase(department, id, quantity)` to charge the purchase cost to the selected department's budget and update the resource holdings.

5. **Batch processing:** Updated `processBatch()` to process each request using the budget and quotas of the department specified in that request. If a department is unknown or its budget or quotas are exceeded, the request is rejected with an appropriate reason.

6. **Cancellation and refunds:** Updated the cancellation mechanism so that the refund is returned to the original purchasing department. The cancellation record also retains the original department name.

7. **Backward compatibility:** Preserved the existing purchase operations by retaining the `Default` department, which uses the original budget.

### Testing
Added `testDepartmentBudgets()` in `tests/test_main.cpp` to verify independent department spending, quota enforcement, batch purchase processing, rejection of unknown departments, and correct department-specific refunds and cancellation records.

Added a Q9 demonstration in `examples/demo.cpp` using Computer Science and Physics departments with different budgets and quotas.

### Result
The implementation successfully maintains independent budgets and quotas for different departments. Purchases are charged to the correct department, rejected requests do not increase spending, and cancellations refund the original department correctly. All **304 test checks passed** after implementing Q9.

## Q10. Year-end Budget Rollover

- **Objective:** Create the next year's budget by carrying forward a configurable percentage of the current year's unspent amount.
- **Implementation:** Added `Budget::rollover(double carryForwardPercent) const`.
- **Calculation:** The carried amount is calculated as:

  `carried amount = unspent amount × carry-forward percentage / 100`

- **Validation:** The method accepts percentages from 0% to 100%, inclusive. Invalid percentages throw `std::invalid_argument`.
- **New budget:** The next year's total equals the calculated carried amount. Spending and usage start at zero, while category quota settings are preserved.
- **Original budget:** The current year's budget remains unchanged.
- **Testing:** Verified 0%, 50%, and 100% rollover, invalid percentages, quota preservation, reset usage, and preservation of the original budget.
- **Demo:** A budget of ₹10,000 with ₹6,000 spent has ₹4,000 unspent. Carrying forward 50% creates a next-year budget of ₹2,000.

**Result:** All 316 checks passed, and the demo compiled and ran successfully.

## Q11. All-or-Nothing Batch Processing

### Objective
Add an option to `processBatch()` so that if any request in a batch would be rejected, no purchase from that batch is made.

### Implementation
1. **Optional mode:** Added the `allOrNothing` parameter to `processBatch()`, defaulting to `false`. Existing calls continue to process requests independently.
2. **Pre-validation:** In all-or-nothing mode, requests are checked in order using copies of the registered department budgets.
3. **Cumulative validation:** Each valid simulated request is committed to the corresponding budget copy. This accounts for earlier requests in the same batch, including category quotas, spending quotas, title quotas, and the overall budget.
4. **Abort on failure:** If any request fails validation, every request in the batch is recorded as rejected. No real budget is changed and no catalogue holdings are added.
5. **Successful batch:** If every request passes validation, the original processing logic executes and all requests are purchased.
6. **Backward compatibility:** The default mode retains the existing independent approval or rejection behavior.

### Testing
Added `testAtomicBatch()` to verify that a failed atomic batch changes neither budget spending, quota usage, nor catalogue holdings; a valid atomic batch succeeds; and the original independent mode remains available.

Added a Q11 demonstration in `examples/demo.cpp` showing that a batch exceeding its spending quota is entirely rejected without changing spending or holdings.

### Result
The implementation and Q11 tests compile successfully. The test suite reports 334/334 checks passed before the demo and documentation updates.
## Q12. Vendors and Cheapest-Price Purchasing

### Objective
Allow the same resource title to be offered by multiple vendors at different prices. Each purchase should use the cheapest available vendor, and the order record should identify the selected vendor.

### Implementation
1. **Vendor offers:** Added `addVendorOffer(resourceId, vendorName, unitPrice)` to register a vendor's price for a resource.
2. **Validation:** Rejects empty vendor names, negative prices, unknown resource IDs, and duplicate offers from the same vendor for a resource.
3. **Cheapest vendor selection:** When offers exist, the acquisition manager chooses the vendor with the lowest unit price. If prices tie, the vendor name is used alphabetically as the tie-breaker.
4. **Resource-specific pricing:** Added `costForAtPrice()` so resource-specific pricing rules, including hardcover surcharges, print bulk discounts, subscription duration, and electronic-resource pricing, can still be applied using the selected vendor's price.
5. **Purchase records:** Added a vendor field to `PurchaseRecord` so approved and rejected purchase records can retain the selected vendor when a vendor offer is applicable.
6. **Backward compatibility:** If no vendor offer exists for a resource, its original resource price is used.
7. **Reports:** Purchase reports display the selected vendor when one is recorded.

### Testing
Added `testVendors()` to verify cheapest-vendor selection, alphabetical tie-breaking, quote prices, purchase records, report output, and invalid vendor offers.

### Result
The vendor feature builds successfully, and the test suite reports **347/347 checks passed**.
## Q13. Catalogue Searches

### Implementation

Added three search methods to the `Catalog` class:

1. **Search by author — `searchAuthor(text)`**
   - Searches authors of `Book` and `EBook` resources, and the author of `Thesis`.
   - Uses case-insensitive substring matching.
   - Returns an empty result for empty search text.

2. **Search by ISBN/ISSN — `searchIsbnIssn(text)`**
   - Searches ISBN values of `Book` and `EBook`, and ISSN values of `Journal`.
   - Uses case-insensitive substring matching.
   - Returns an empty result for empty search text.

3. **Search by publication-year range — `searchYearRange(startYear, endYear)`**
   - Returns resources whose publication year is between the specified years, including both boundaries.
   - Throws `std::invalid_argument` when the starting year exceeds the ending year.

### Design and Testing

The search methods reuse the existing `Catalog::where()` function, preserving the catalogue's ID-ordered results. Added tests for matching, case-insensitive author searches, empty queries, missing matches, ISBN/ISSN searches, inclusive year boundaries, invalid year ranges, and result ordering.

The demo illustrates all three search methods. All **367 checks passed** after implementing Q13.
## Q14. Lending

- The `Catalog` tracks total holdings separately from the number of borrowed print copies and active electronic sessions.
- `borrow(id)` allows borrowing a print copy only when an unborrowed copy is available.
- `returnCopy(id)` returns a borrowed print copy and rejects a return when no copies are borrowed.
- `openSession(id)` starts an electronic-resource session only when a licensed seat is available.
- `closeSession(id)` closes an active session and rejects the operation when no session is active.
- Print-copy operations cannot be used on electronic resources, and electronic-session operations cannot be used on print resources.
- Unknown resource IDs raise `NotFoundError`. Invalid operations and capacity violations raise `std::invalid_argument`.
- The `borrowedCopies(id)` and `activeSessions(id)` methods report current usage without changing total holdings.

The Q14 tests cover capacity limits, returns, session closure, resource-type validation, unknown IDs, and preservation of total holdings.

## Q15. Currency-aware Money

- `Money` now stores a currency code alongside its amount in minor units.
- The default currency is `INR`, preserving existing calls such as `Money::of(100)`.
- `Money::of()` and `Money::fromMinor()` accept an optional currency code.
- Addition and subtraction reject different currencies by throwing `std::invalid_argument`.
- All six comparison operators (`==`, `!=`, `<`, `<=`, `>`, `>=`) reject different currencies.
- Arithmetic and comparisons using the same currency continue to work normally.
- Multiplication preserves the currency code.
- Empty currency codes are rejected.

Tests cover same-currency arithmetic and comparisons, mixed-currency exceptions, multiplication, default currency behavior, and empty currency validation.
## Q16 – Replace test macros with `assert` 

- - Replaced the custom test-checking macros' condition-checking logic with the standard C++ `assert` macro by including `<cassert>`.
- The `CHECK(cond)` macro increments the check counter and uses `assert(cond)` to verify that the condition is true.
- The `CHECK_THROWS(expr, ExType)` macro executes the expression, catches the expected exception type, and uses `assert(thrown_)` to verify that the expected exception was thrown. Other exception types are caught and treated as a failed check.
- Kept the existing test cases and their conditions unchanged, preserving the intended meaning of the checks.
- Verified the changes by rebuilding the project and running the test suite. All 415 checks passed.
