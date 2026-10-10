#include "bookmgmt/Acquisition.h"

#include <iomanip>
#include <ostream>
#include <stdexcept>

#include "bookmgmt/Exceptions.h"

namespace bookmgmt {

AcquisitionManager::AcquisitionManager(Catalog& catalog, Budget& budget)
    : catalog_(catalog), budget_(budget) {
    departments_.emplace("Default", &budget_);
}
void AcquisitionManager::addVendorOffer(
    const std::string& resourceId,
    const std::string& vendorName,
    Money unitPrice) {

    if (vendorName.empty()) {
        throw std::invalid_argument("vendor name cannot be empty");
    }

    if (unitPrice.isNegative()) {
        throw std::invalid_argument("vendor price must not be negative");
    }

    catalog_.get(resourceId);

    auto& offers = vendorOffers_[resourceId];

    for (const auto& offer : offers) {
        if (offer.name == vendorName) {
            throw std::invalid_argument(
                "vendor already has an offer for resource: " + resourceId);
        }
    }

    offers.push_back(VendorOffer{vendorName, unitPrice});
}
void AcquisitionManager::addDepartment(const std::string& name, Budget& budget) {
    if (name.empty()) {
        throw std::invalid_argument("department name cannot be empty");
    }

    if (departments_.count(name) != 0) {
        throw std::invalid_argument("department already exists: " + name);
    }

    departments_.emplace(name, &budget);
}

Budget& AcquisitionManager::departmentBudget(const std::string& department) {
    const auto it = departments_.find(department);
    if (it == departments_.end()) {
        throw std::invalid_argument("unknown department: " + department);
    }
    return *it->second;
}

const Budget& AcquisitionManager::departmentBudget(
    const std::string& department) const {
    const auto it = departments_.find(department);
    if (it == departments_.end()) {
        throw std::invalid_argument("unknown department: " + department);
    }
    return *it->second;
}
AcquisitionManager::Price AcquisitionManager::priceFor(
    const Resource& r, int quantity) const {

    Price p;
    const auto it = vendorOffers_.find(r.id());

    if (it == vendorOffers_.end() || it->second.empty()) {
        p.preTax = r.costFor(quantity);
    } else {
        const VendorOffer* cheapest = &it->second.front();

        for (const auto& offer : it->second) {
            if (offer.unitPrice < cheapest->unitPrice ||
                (offer.unitPrice == cheapest->unitPrice &&
                 offer.name < cheapest->name)) {
                cheapest = &offer;
            }
        }

        p.preTax = r.costForAtPrice(quantity, cheapest->unitPrice);
        p.vendor = cheapest->name;
    }

    p.tax = taxes_.taxOn(r, p.preTax);
    p.total = p.preTax + p.tax;

    return p;
}

Money AcquisitionManager::quote(const std::string& id, int quantity) const {
    return priceFor(catalog_.get(id), quantity).total;
}

Money AcquisitionManager::quotePreTax(
    const std::string& id, int quantity) const {
    return priceFor(catalog_.get(id), quantity).preTax;
}

bool AcquisitionManager::canPurchase(const std::string& id, int quantity,
                                     std::string* reason) const {
    std::string why;
    if (const Resource* r = catalog_.find(id)) {
        if (quantity <= 0)
            why = "quantity must be positive";
        else
            why = budget_.check(r->category(), quantity, priceFor(*r, quantity).total, id);
    } else {
        why = "resource not found: " + id;
    }
    if (reason) *reason = why;
    return why.empty();
}

bool AcquisitionManager::canPurchase(const std::string& department,
                                     const std::string& id, int quantity,
                                     std::string* reason) const {
    std::string why;

    const auto dept = departments_.find(department);
    if (dept == departments_.end()) {
        why = "unknown department: " + department;
    } else if (const Resource* r = catalog_.find(id)) {
        if (quantity <= 0) {
            why = "quantity must be positive";
        } else {
            why = dept->second->check(
                r->category(), quantity, priceFor(*r, quantity).total, id);
        }
    } else {
        why = "resource not found: " + id;
    }

    if (reason) {
        *reason = why;
    }
    return why.empty();
}


PurchaseRecord& AcquisitionManager::record(const Resource* r, const std::string& id,
                                           int qty, Price price, bool approved,
                                           std::string reason) {
        history_.push_back(PurchaseRecord{
        nextOrderNo_++, id, r ? r->title() : std::string("(unknown)"),
        r ? r->category() : ResourceCategory::Book, qty, price.total, approved,
        std::move(reason), price.preTax, price.tax});

    history_.back().department = "Default";
history_.back().vendor = price.vendor;
    return history_.back();
    }

const PurchaseRecord& AcquisitionManager::purchase(const std::string& id, int quantity) {
    const Resource& r = catalog_.get(id);          // may throw NotFoundError
    const Price price = priceFor(r, quantity);     // may throw invalid_argument
    // Quotas and the overall budget are checked against the post-tax cost.
    budget_.commit(r.category(), quantity, price.total, id);  // may throw quota/budget errors
    catalog_.addHoldings(id, quantity);
    return record(&r, id, quantity, price, true, {});
}


const PurchaseRecord& AcquisitionManager::purchase(
    const std::string& department, const std::string& id, int quantity) {
    Budget& budget = departmentBudget(department);
    const Resource& r = catalog_.get(id);
    const Price price = priceFor(r, quantity);

    budget.commit(r.category(), quantity, price.total, id);
    catalog_.addHoldings(id, quantity);

    PurchaseRecord& rec = record(&r, id, quantity, price, true, {});
    rec.department = department;
    return rec;
}




std::vector<PurchaseRecord> AcquisitionManager::processBatch(
    const std::vector<PurchaseRequest>& reqs, bool allOrNothing) {
    // Q11: Validate the entire batch using copies of the real budgets.
    // The real budgets and catalogue are untouched during this check.
    if (allOrNothing) {
        std::map<std::string, Budget> simulatedBudgets;

        for (const auto& [name, budget] : departments_) {
            simulatedBudgets.emplace(name, *budget);
        }

        std::size_t failedIndex = reqs.size();
        std::string failureReason;

        for (std::size_t i = 0; i < reqs.size(); ++i) {
            const auto& req = reqs[i];
            const Resource* r = catalog_.find(req.resourceId);
            std::string why;

            const auto dept = simulatedBudgets.find(req.department);

            if (dept == simulatedBudgets.end()) {
                why = "unknown department: " + req.department;
            } else if (!r) {
                why = "resource not found: " + req.resourceId;
            } else if (req.quantity <= 0) {
                why = "quantity must be positive";
            } else {
                const Price price = priceFor(*r, req.quantity);
                why = dept->second.check(
                    r->category(), req.quantity, price.total, req.resourceId);

                if (why.empty()) {
                    dept->second.commit(
                        r->category(), req.quantity, price.total, req.resourceId);
                }
            }

            if (!why.empty()) {
                failedIndex = i;
                failureReason = why;
                break;
            }
        }

        // One rejection aborts the whole batch.
        if (failedIndex != reqs.size()) {
            std::vector<PurchaseRecord> results;
            results.reserve(reqs.size());

            for (std::size_t i = 0; i < reqs.size(); ++i) {
                const auto& req = reqs[i];
                const Resource* r = catalog_.find(req.resourceId);
                Price price{};

                if (r && req.quantity > 0) {
                    price = priceFor(*r, req.quantity);
                }

                std::string why;
                if (i == failedIndex) {
                    why = failureReason;
                } else {
                    why = "batch aborted because request " +
                          std::to_string(failedIndex + 1) +
                          " was rejected: " + failureReason;
                }

                PurchaseRecord& rec = record(
                    r, req.resourceId, req.quantity, price, false, why);
                rec.department = req.department;
                results.push_back(rec);
            }

            return results;
        }
    }

    // Original behavior: process each request independently.
    std::vector<PurchaseRecord> results;
    results.reserve(reqs.size());

    for (const auto& req : reqs) {
        const Resource* r = catalog_.find(req.resourceId);
        Price price{};
        std::string why;

        const auto dept = departments_.find(req.department);

        if (dept == departments_.end()) {
            why = "unknown department: " + req.department;
        } else if (!r) {
            why = "resource not found: " + req.resourceId;
        } else if (req.quantity <= 0) {
            why = "quantity must be positive";
        } else {
            price = priceFor(*r, req.quantity);
            why = dept->second->check(
                r->category(), req.quantity, price.total, req.resourceId);
        }

        if (why.empty()) {
            results.push_back(purchase(
                req.department, req.resourceId, req.quantity));
        } else {
            PurchaseRecord& rec = record(
                r, req.resourceId, req.quantity, price, false, why);
            rec.department = req.department;
            results.push_back(rec);
        }
    }

    return results;
}



const PurchaseRecord& AcquisitionManager::cancel(int orderNo) {
    const PurchaseRecord* found = nullptr;
    for (const auto& rec : history_)
        if (rec.orderNo == orderNo) found = &rec;
    if (!found) throw std::invalid_argument("order #" + std::to_string(orderNo) + " does not exist");
    const PurchaseRecord orig = *found;  // copy: record() below grows the history
    if (orig.isCancellation)
        throw std::invalid_argument("order #" + std::to_string(orderNo) + " is a cancellation");
    if (!orig.approved)
        throw std::invalid_argument("order #" + std::to_string(orderNo) +
                                    " was rejected and cannot be cancelled");
    if (isCancelled(orderNo))
        throw std::invalid_argument("order #" + std::to_string(orderNo) + " is already cancelled");

    // Validate everything that can fail before changing anything.
    if (catalog_.holdings(orig.resourceId) < orig.quantity)  // may throw NotFoundError
        throw std::invalid_argument("holdings of " + orig.resourceId +
                                    " are lower than the cancelled quantity");
    departmentBudget(orig.department).refund(
    orig.category, orig.quantity, orig.cost, orig.resourceId);
    catalog_.addHoldings(orig.resourceId, -orig.quantity);

const Price negated{
    Money{} - orig.preTaxCost,
    Money{} - orig.tax,
    Money{} - orig.cost,
    orig.vendor
};
    PurchaseRecord& c = record(catalog_.find(orig.resourceId), orig.resourceId,
                               -orig.quantity, negated, true,
                               "cancellation of order #" + std::to_string(orderNo));
    c.department=orig.department;
    c.isCancellation = true;
    c.cancelsOrderNo = orderNo;
    cancelledBy_[orderNo] = c.orderNo;
    return c;
}

Money AcquisitionManager::totalSpent() const {
    Money sum;
    for (const auto& rec : history_)
        if (rec.approved) sum += rec.cost;
    return sum;
}

Money AcquisitionManager::totalPreTax() const {
    Money sum;
    for (const auto& rec : history_)
        if (rec.approved) sum += rec.preTaxCost;
    return sum;
}

Money AcquisitionManager::totalTax() const {
    Money sum;
    for (const auto& rec : history_)
        if (rec.approved) sum += rec.tax;
    return sum;
}

void AcquisitionManager::printReport(std::ostream& os) const {
    os << "Order history (" << history_.size() << " orders)\n";
    for (const auto& rec : history_) {
        const char* status = !rec.approved ? "REJECTED"
                             : rec.isCancellation ? "CANCELLATION" : "APPROVED";
        os << "  #" << std::setw(3) << std::left << rec.orderNo << " " << std::setw(12)
           << status << " " << std::setw(6) << rec.resourceId << " x" << std::setw(3)
           << rec.quantity << " pre-tax " << std::setw(10) << std::right
           << rec.preTaxCost.toString() << "  tax " << std::setw(9) << rec.tax.toString()
           << "  post-tax " << std::setw(10) << rec.cost.toString() << std::left << "  "
           << rec.title;
if (!rec.vendor.empty()) {
    os << "  vendor: " << rec.vendor;
}
        if (rec.isCancellation) os << "  [cancels #" << rec.cancelsOrderNo << "]";
        if (auto it = cancelledBy_.find(rec.orderNo); it != cancelledBy_.end())
            os << "  [cancelled by #" << it->second << "]";
        if (!rec.approved) os << "\n        reason: " << rec.reason;
        os << "\n";
    }
    os << "Total pre-tax: " << totalPreTax() << "\n";
    os << "Total tax: " << totalTax() << "\n";
    os << "Total spent (post-tax): " << totalSpent() << "\n";
}


}  // namespace bookmgmt
