#include <cmath>
#include <cstdint>
#include "bookmgmt/Budget.h"

#include <iomanip>
#include <ostream>
#include <stdexcept>

#include "bookmgmt/Exceptions.h"

namespace bookmgmt {

namespace {
// Every category, in the order Budget::print() lists them.
const ResourceCategory kAllCategories[] = {
    ResourceCategory::Book,    ResourceCategory::ElectronicResource,
    ResourceCategory::Journal, ResourceCategory::EBook,
    ResourceCategory::Thesis};
}

Budget::Budget(Money total) : total_(total) {
    if (total_.isNegative()) throw std::invalid_argument("budget must not be negative");
}

void Budget::setQuota(ResourceCategory c, Quota q) {
    if (q.maxUnits < 0 || q.maxSpend.isNegative() || (q.maxTitles && *q.maxTitles < 0))
        throw std::invalid_argument("quota limits must not be negative");
    quotas_[c] = q;
}

void Budget::removeQuota(ResourceCategory c) { quotas_.erase(c); }

std::optional<Quota> Budget::quotaFor(ResourceCategory c) const {
    auto it = quotas_.find(c);
    if (it == quotas_.end()) return std::nullopt;
    return it->second;
}

Usage Budget::usageFor(ResourceCategory c) const {
    Usage u;
    if (auto it = usage_.find(c); it != usage_.end()) u = it->second;
    if (auto it = titles_.find(c); it != titles_.end())
        u.titles = static_cast<int>(it->second.size());
    return u;
}

std::optional<int> Budget::unitsRemaining(ResourceCategory c) const {
    auto q = quotaFor(c);
    if (!q) return std::nullopt;
    return q->maxUnits - usageFor(c).units;
}

std::optional<Money> Budget::spendRemaining(ResourceCategory c) const {
    auto q = quotaFor(c);
    if (!q) return std::nullopt;
    return q->maxSpend - usageFor(c).spent;
}

std::optional<int> Budget::titlesRemaining(ResourceCategory c) const {
    auto q = quotaFor(c);
    if (!q || !q->maxTitles) return std::nullopt;
    return *q->maxTitles - usageFor(c).titles;
}

Budget::Failure Budget::evaluate(ResourceCategory c, int units, Money cost,
                                 const std::string& resourceId, std::string& why) const {
    if (units <= 0) {
        why = "quantity must be positive";
        return Failure::BadInput;
    }
    if (cost.isNegative()) {
        why = "cost must not be negative";
        return Failure::BadInput;
    }
    if (auto left = unitsRemaining(c); left && units > *left) {
        why = std::string(categoryName(c)) + " unit quota exceeded: requested " +
              std::to_string(units) + ", " + std::to_string(*left) + " remaining";
        return Failure::Quota;
    }
    if (auto left = spendRemaining(c); left && cost > *left) {
        why = std::string(categoryName(c)) + " spend quota exceeded: cost " +
              cost.toString() + ", " + left->toString() + " remaining";
        return Failure::Quota;
    }
    // Q7: only a title not yet bought in this category counts against the limit.
    if (auto left = titlesRemaining(c); left && !resourceId.empty()) {
        const auto it = titles_.find(c);
        const bool alreadyBought = it != titles_.end() && it->second.count(resourceId) > 0;
        if (!alreadyBought && *left <= 0) {
            why = std::string(categoryName(c)) + " title quota exceeded: '" + resourceId +
                  "' would be a new title, " + std::to_string(*quotaFor(c)->maxTitles) +
                  " different titles already bought";
            return Failure::Quota;
        }
    }
    if (cost > remaining()) {
        why = "overall budget exceeded: cost " + cost.toString() + ", " +
              remaining().toString() + " remaining";
        return Failure::Overall;
    }
    why.clear();
    return Failure::None;
}

std::string Budget::check(ResourceCategory c, int units, Money cost,
                          const std::string& resourceId) const {
    std::string why;
    evaluate(c, units, cost, resourceId, why);
    return why;
}

void Budget::commit(ResourceCategory c, int units, Money cost,
                    const std::string& resourceId) {
    std::string why;
    switch (evaluate(c, units, cost, resourceId, why)) {
        case Failure::None: break;
        case Failure::BadInput: throw std::invalid_argument(why);
        case Failure::Quota: throw QuotaExceededError(why);
        case Failure::Overall: throw BudgetExceededError(why);
    }
    Usage& u = usage_[c];
    u.units += units;
    u.spent += cost;
    spent_ += cost;
    if (!resourceId.empty()) titles_[c][resourceId] += units;
}

void Budget::refund(ResourceCategory c, int units, Money cost,
                    const std::string& resourceId) {
    if (units <= 0) throw std::invalid_argument("refund: quantity must be positive");
    if (cost.isNegative()) throw std::invalid_argument("refund: cost must not be negative");
    const Usage u = usageFor(c);
    if (units > u.units || cost > u.spent || cost > spent_)
        throw std::invalid_argument("refund exceeds what was recorded for " +
                                    std::string(categoryName(c)));
    auto titleIt = titles_.find(c);
    std::map<std::string, int>::iterator unitsIt;
    if (!resourceId.empty()) {
        if (titleIt == titles_.end() || (unitsIt = titleIt->second.find(resourceId)) ==
                                            titleIt->second.end() ||
            unitsIt->second < units)
            throw std::invalid_argument("refund exceeds what was recorded for title " +
                                        resourceId);
    }
    // All checks passed: apply the refund.
    usage_[c].units -= units;
    usage_[c].spent -= cost;
    spent_ -= cost;
    if (!resourceId.empty()) {
        unitsIt->second -= units;
        if (unitsIt->second == 0) titleIt->second.erase(unitsIt);  // frees a title slot
    }
}

void Budget::print(std::ostream& os) const {
    os << "Budget: total " << total_ << ", spent " << spent_ << ", remaining "
       << remaining() << "\n";
    os << std::left << std::setw(22) << "  Category" << std::setw(18) << "Units used/max"
       << std::setw(24) << "Spend used/max" << "Titles used/max\n";
    for (ResourceCategory c : kAllCategories) {
        const Usage u = usageFor(c);
        const auto q = quotaFor(c);
        const std::string units =
            std::to_string(u.units) + "/" + (q ? std::to_string(q->maxUnits) : "-");
        const std::string spend =
            u.spent.toString() + "/" + (q ? q->maxSpend.toString() : "-");
        const std::string titles =
            std::to_string(u.titles) + "/" +
            (q && q->maxTitles ? std::to_string(*q->maxTitles) : "-");
        os << "  " << std::setw(20) << categoryName(c) << std::setw(18) << units
           << std::setw(24) << spend << titles << "\n";
    }
}

Budget Budget::rollover(double carryForwardPercent) const {
    if (!(carryForwardPercent >= 0.0) || carryForwardPercent > 100.0) {
        throw std::invalid_argument(
            "carry-forward percentage must be between 0 and 100");
    }

    const auto unspent = remaining().minorUnits();
    const auto carried = static_cast<std::int64_t>(
        std::llround(unspent * carryForwardPercent / 100.0));

Budget nextYear(Money::fromMinor(carried));
nextYear.quotas_ = quotas_;
return nextYear;
}

}  // namespace bookmgmt
