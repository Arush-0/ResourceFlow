#include "bookmgmt/Journal.h"

#include <ostream>
#include <stdexcept>
#include <utility>

namespace bookmgmt {

Journal::Journal(std::string id, std::string title, std::string issn,
                 std::string publisher, int year, Money annualPrice,
                 int issuesPerYear, int subscriptionYears)
    : Resource(std::move(id), std::move(title), std::move(publisher),
               year, annualPrice),
      issn_(std::move(issn)),
      issuesPerYear_(issuesPerYear),
      subscriptionYears_(subscriptionYears) {
    if (subscriptionYears_ < 1) {
        throw std::invalid_argument("subscription years must be >= 1");
    }
}

Money Journal::costFor(int copies) const {
    requirePositive(copies);
    return applyPrintBulkDiscount(unitPrice() * copies * subscriptionYears_, copies);
}

Money Journal::costForAtPrice(int copies, Money vendorPrice) const {
    requirePositive(copies);

    if (vendorPrice.isNegative()) {
        throw std::invalid_argument("vendor price must not be negative");
    }

    return applyPrintBulkDiscount(
        vendorPrice * copies * subscriptionYears_, copies);
}

void Journal::printDetails(std::ostream& os) const {
    os << "  issn: " << issn_ << "\n"
       << "  issues per year: " << issuesPerYear_ << "\n"
       << "  subscription years: " << subscriptionYears_ << "\n";
}

}  // namespace bookmgmt
