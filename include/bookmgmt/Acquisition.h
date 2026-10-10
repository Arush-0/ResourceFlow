#pragma once
// AcquisitionManager: turns purchase requests into orders, enforcing the
// Budget's quotas, updating Catalog holdings and keeping an order history.

#include <iosfwd>
#include <map>
#include <string>
#include <vector>

#include "bookmgmt/Budget.h"
#include "bookmgmt/Catalog.h"
#include "bookmgmt/Tax.h"

namespace bookmgmt {

struct PurchaseRequest {
    std::string resourceId;
    int quantity;  // copies for print, seats for electronic
    std::string department = "Default";
};

struct PurchaseRecord {
    int orderNo;
    std::string resourceId;
    std::string title;
    ResourceCategory category;
    int quantity;
    Money cost;  // post-tax total: what is charged to the budget and quotas (Q6)
    bool approved;
    std::string reason;  // why it was rejected; empty if approved
    Money preTaxCost;    // Q6: cost before tax (cost == preTaxCost + tax)
    Money tax;           // Q6: tax charged on preTaxCost
    // Q8: a cancellation record has isCancellation == true and refers to the
    // order it cancels. Its quantity and amounts are the negatives of that
    // order's, so totals over the history net out.
    bool isCancellation = false;
    int cancelsOrderNo = 0;
    std::string department = "Default";
std::string vendor = "";
};

class AcquisitionManager {
public:
    AcquisitionManager(Catalog& catalog, Budget& budget);
void addVendorOffer(const std::string& resourceId,
                    const std::string& vendorName,
                    Money unitPrice);

    // Q6: tax rates used for every later request (default: 0% for both kinds).
    void setTaxPolicy(const TaxPolicy& policy) { taxes_ = policy; }
    const TaxPolicy& taxPolicy() const { return taxes_; }

    // Price of a request without buying anything. Throws NotFoundError.
    // quote() is the post-tax price (what would be charged and checked against
    // the quotas); quotePreTax() is the price before tax.
    Money quote(const std::string& id, int quantity) const;
    Money quotePreTax(const std::string& id, int quantity) const;

    // True if the purchase would be approved; if not, `reason` explains why.
    // Quotas and the budget are checked against the post-tax cost.
    bool canPurchase(const std::string& id, int quantity,
                     std::string* reason = nullptr) const;

    // Buys immediately. Throws NotFoundError, QuotaExceededError,
    // BudgetExceededError or std::invalid_argument. On success the budget
    // and holdings are updated and the record is added to history.
    const PurchaseRecord& purchase(const std::string& id, int quantity);

    // Processes requests in order; each is approved or rejected on its own
    // (never throws for a rejected request). Every outcome is recorded.
    // EXTENSION POINT: priority ordering, all-or-nothing batches, ...
// Processes requests independently by default.
// If allOrNothing is true, reject the entire batch if any request fails.
std::vector<PurchaseRecord> processBatch(
    const std::vector<PurchaseRequest>& reqs,
    bool allOrNothing = false);

    const std::vector<PurchaseRecord>& history() const { return history_; }

    // Q8: cancels an approved order. Refunds the budget and the category quota
    // usage (exactly what was charged, tax included), reduces the holdings and
    // appends a separate cancellation record; the original record stays in the
    // history unchanged. Throws std::invalid_argument if the order does not
    // exist, was rejected, is itself a cancellation, or was already cancelled.
    const PurchaseRecord& cancel(int orderNo);
    bool isCancelled(int orderNo) const { return cancelledBy_.count(orderNo) > 0; }
    Money totalSpent() const;    // post-tax total of approved orders
    Money totalPreTax() const;   // Q6: pre-tax total of approved orders
    Money totalTax() const;      // Q6: tax paid on approved orders

        // Q9: Register a department with its independent budget and quotas.
    void addDepartment(const std::string& name, Budget& budget);

    // Q9: Department-aware purchase operations.
    bool canPurchase(const std::string& department,
                     const std::string& id, int quantity,
                     std::string* reason = nullptr) const;

    const PurchaseRecord& purchase(const std::string& department,
                                   const std::string& id, int quantity);

    Budget& departmentBudget(const std::string& department);
    const Budget& departmentBudget(const std::string& department) const;
    void printReport(std::ostream& os) const;

private:
struct Price {
    Money preTax;
    Money tax;
    Money total;  // preTax + tax
    std::string vendor;
};
    Price priceFor(const Resource& r, int quantity) const;

    PurchaseRecord& record(const Resource* r, const std::string& id, int qty,
                           Price price, bool approved, std::string reason);

    Catalog& catalog_;
    Budget& budget_;
    std::map<std::string, Budget*> departments_;
    TaxPolicy taxes_;
    std::vector<PurchaseRecord> history_;
    int nextOrderNo_ = 1;
    std::map<int, int> cancelledBy_;  // Q8: order number -> its cancellation order number

struct VendorOffer {
    std::string name;
    Money unitPrice;
};

std::map<std::string, std::vector<VendorOffer>> vendorOffers_;
};
}  // namespace bookmgmt
