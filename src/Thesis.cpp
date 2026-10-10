#include "bookmgmt/Thesis.h"

#include <ostream>

namespace bookmgmt {

// The university acts as the Resource's publisher.
Thesis::Thesis(std::string id, std::string title, std::string author,
               std::string university, std::string degree, std::string supervisor,
               int year, Money unitPrice)
    : Resource(std::move(id), std::move(title), university, year, unitPrice),
      author_(std::move(author)),
      university_(std::move(university)),
      degree_(std::move(degree)),
      supervisor_(std::move(supervisor)) {}

Money Thesis::costFor(int copies) const {
    return applyPrintBulkDiscount(Resource::costFor(copies), copies);
}

Money Thesis::costForAtPrice(int copies, Money vendorPrice) const {
    requirePositive(copies);

    if (vendorPrice.isNegative()) {
        throw std::invalid_argument("vendor price must not be negative");
    }

    return applyPrintBulkDiscount(vendorPrice * copies, copies);
}

void Thesis::printDetails(std::ostream& os) const {
    os << "  author: " << author_ << "\n"
       << "  university: " << university_ << "\n"
       << "  degree: " << degree_ << "\n"
       << "  supervisor: " << supervisor_ << "\n";
}

}  // namespace bookmgmt
