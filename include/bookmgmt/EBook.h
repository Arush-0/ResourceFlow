#pragma once

#include <string>
#include <vector>

#include "bookmgmt/ElectronicResource.h"

namespace bookmgmt {

enum class FileFormat { PDF, EPUB, HTML };

const char* fileFormatName(FileFormat f);

// Q2 answer: an e-book is also a kind of book, so Book and EBook now duplicate
//   - the data members authors_ and isbn_ and their accessors,
//   - the code that prints them in printDetails() (both use joinAuthors()).
// To avoid the duplication, move the shared bibliographic data and its printing
// into one place that both classes reuse, e.g. a small class `BookInfo
// { authors, isbn; void print(std::ostream&) const; }` that Book and EBook each
// hold as a member (composition). Having EBook inherit from both Book and
// ElectronicResource would instead create a "diamond" (two Resource sub-objects)
// and would need virtual inheritance, so composition is the simpler fix.
//
// An electronic resource licensed per seat, with book-like fields.
// Pricing is inherited unchanged from ElectronicResource:
// costFor(seats) = platformFee + unitPrice * seats.
class EBook : public ElectronicResource {
public:
    EBook(std::string id, std::string title, std::vector<std::string> authors,
          std::string isbn, std::string publisher, int year, Money pricePerSeat,
          std::string accessUrl, FileFormat format, bool drmProtected,
          LicenseModel license = LicenseModel::AnnualSubscription,
          Money platformFee = Money{});

    const std::vector<std::string>& authors() const { return authors_; }
    const std::string& isbn() const { return isbn_; }
    FileFormat format() const { return format_; }
    bool drmProtected() const { return drmProtected_; }

    // Own category so e-books can have a quota separate from other
    // electronic resources.
    ResourceCategory category() const override { return ResourceCategory::EBook; }

protected:
    void printDetails(std::ostream& os) const override;

private:
    std::vector<std::string> authors_;
    std::string isbn_;
    FileFormat format_;
    bool drmProtected_;
};

}  // namespace bookmgmt
