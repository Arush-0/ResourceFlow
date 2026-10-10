#pragma once
// Budget: an overall spending limit plus optional per-category purchase quotas.
//
// A quota caps how many units (copies/seats), how much money and (Q7) how many
// different titles may be bought in one category. Categories with no quota are
// limited only by the total budget.

#include <iosfwd>
#include <map>
#include <optional>
#include <set>
#include <string>

#include "bookmgmt/Money.h"
#include "bookmgmt/Resource.h"

namespace bookmgmt {

struct Quota {
    int maxUnits;    // maximum copies/seats that may be bought
    Money maxSpend;  // maximum money that may be spent
    // Q7: maximum number of different titles (resource ids) that may be bought in
    // the category; nullopt means "no limit on titles".
    std::optional<int> maxTitles = std::nullopt;
};

struct Usage {
    int units = 0;
    Money spent;
    int titles = 0;  // Q7: number of different titles bought so far
};

class Budget {
public:
    explicit Budget(Money total);

    Money total() const { return total_; }
    Money spent() const { return spent_; }
    Money remaining() const { return total_ - spent_; }

    void setQuota(ResourceCategory c, Quota q);
    void removeQuota(ResourceCategory c);
    std::optional<Quota> quotaFor(ResourceCategory c) const;
    Usage usageFor(ResourceCategory c) const;

    // Remaining allowance in a category; nullopt means "no quota set"
    // (titlesRemaining: no quota, or a quota without a title limit).
    std::optional<int> unitsRemaining(ResourceCategory c) const;
    std::optional<Money> spendRemaining(ResourceCategory c) const;
    std::optional<int> titlesRemaining(ResourceCategory c) const;

    // Returns an empty string if the purchase fits, otherwise the reason it
    // does not. Does not change state. A purchase fits if it fits (in this
    // order) the category's unit quota, spend quota and title quota, and then
    // the overall remaining budget.
    // `resourceId` identifies the title being bought (Q7). A title that was
    // already bought in this category never counts as a new title; an empty id
    // is not tracked and is exempt from the title quota.
    std::string check(ResourceCategory c, int units, Money cost,
                      const std::string& resourceId = {}) const;

    // Records a purchase. Throws QuotaExceededError / BudgetExceededError
    // (and changes nothing) if it would not fit.
    void commit(ResourceCategory c, int units, Money cost,
                const std::string& resourceId = {});

    // Q8: exact reverse of commit(): gives back the units, spend and overall
    // budget of an earlier purchase, and frees a title slot when the last units
    // bought of that title are refunded. Throws std::invalid_argument (and changes
    // nothing) if more is refunded than was recorded.
    void refund(ResourceCategory c, int units, Money cost,
                const std::string& resourceId = {});

    // Q10: Create next year's budget using a percentage of the unspent amount.
    Budget rollover(double carryForwardPercent) const;    void print(std::ostream& os) const;

private:
    enum class Failure { None, BadInput, Quota, Overall };
    Failure evaluate(ResourceCategory c, int units, Money cost,
                     const std::string& resourceId, std::string& why) const;

    Money total_;
    Money spent_;
    std::map<ResourceCategory, Quota> quotas_;
    std::map<ResourceCategory, Usage> usage_;
    std::map<ResourceCategory, std::map<std::string, int>> titles_;  // Q7/Q8: units bought per title
};

}  // namespace bookmgmt
