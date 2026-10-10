#include "bookmgmt/Book.h"

#include <ostream>
#include <stdexcept>

namespace bookmgmt {

std::string joinAuthors(const std::vector<std::string>& authors) {
    std::string out;
    for (std::size_t i = 0; i < authors.size(); ++i) {
        if (i > 0) out += (i + 1 == authors.size()) ? " and " : ", ";
        out += authors[i];
    }
    return out;
}

Book::Book(std::string id, std::string title, std::vector<std::string> authors,
           std::string isbn, std::string publisher, int year, Money unitPrice,
           int edition, Binding binding)
    : Resource(std::move(id), std::move(title), std::move(publisher), year, unitPrice),
      authors_(std::move(authors)),
      isbn_(std::move(isbn)),
      edition_(edition),
      binding_(binding) {
    if (edition_ < 1) throw std::invalid_argument("edition must be >= 1");
}

Money Book::costFor(int copies) const {
    Money total = Resource::costFor(copies);  // validates copies > 0
    if (binding_ == Binding::Hardcover) {     // Q4: +20% for hardcovers
        const std::int64_t scaled = total.minorUnits() * (100 + kHardcoverSurchargePercent);
        total = Money::fromMinor((scaled + 50) / 100);
    }
    return applyPrintBulkDiscount(total, copies);  // Q5: -10% from 10 copies
}

Money Book::costForAtPrice(int copies, Money vendorPrice) const {
    requirePositive(copies);

    if (vendorPrice.isNegative()) {
        throw std::invalid_argument("vendor price must not be negative");
    }

    Money total = vendorPrice * copies;

    if (binding_ == Binding::Hardcover) {
        const std::int64_t scaled =
            total.minorUnits() * (100 + kHardcoverSurchargePercent);
        total = Money::fromMinor((scaled + 50) / 100);
    }

    return applyPrintBulkDiscount(total, copies);
}


void Book::printDetails(std::ostream& os) const {
    os << "  authors: " << joinAuthors(authors_) << "\n"
       << "  isbn: " << isbn_ << "\n"
       << "  edition: " << edition_ << "\n"
       << "  binding: " << (binding_ == Binding::Hardcover ? "Hardcover" : "Paperback")
       << "\n";
}

}  // namespace bookmgmt
