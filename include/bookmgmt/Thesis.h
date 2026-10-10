#pragma once

#include <string>

#include "bookmgmt/Resource.h"

namespace bookmgmt {

// Q3 design choice: Thesis derives directly from Resource.
// A thesis is neither a published print book (no ISBN, edition or binding, so
// Book does not fit) nor a licensed online resource (no access URL, seats or
// platform fee, so ElectronicResource does not fit). It only needs the common
// Resource data (id, title, institution as publisher, year, price). It is usually
// free, so the unit price defaults to zero and the inherited
// Resource::costFor() (unitPrice * quantity) gives 0. It needs its own category
// because Resource::category() is pure virtual.
class Thesis : public Resource {
public:
    Thesis(std::string id, std::string title, std::string author,
           std::string university, std::string degree, std::string supervisor,
           int year, Money unitPrice = Money{});

    const std::string& author() const { return author_; }
    const std::string& university() const { return university_; }
    const std::string& degree() const { return degree_; }
    const std::string& supervisor() const { return supervisor_; }

    ResourceCategory category() const override { return ResourceCategory::Thesis; }

    // Q5: a thesis is a print item, so the print bulk discount applies.
    Money costFor(int copies) const override;
Money costForAtPrice(int copies, Money vendorPrice) const override;

protected:
    void printDetails(std::ostream& os) const override;

private:
    std::string author_;
    std::string university_;
    std::string degree_;
    std::string supervisor_;
};

}  // namespace bookmgmt
