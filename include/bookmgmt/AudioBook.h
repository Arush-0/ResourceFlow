#pragma once

#include <string>

#include "bookmgmt/ElectronicResource.h"

namespace bookmgmt {

// Q3 design choice: AudioBook derives from ElectronicResource (not Book).
// An audiobook is delivered digitally (streamed/downloaded from an access URL)
// and, like other online resources, is licensed per user seat, so it should get
// isDigital() == true, the seat-based costFor() (platformFee + unitPrice * seats)
// and the electronic-resource rules for discounts and tax added in Part B.
// Deriving from Book would wrongly make it a print item (it has no binding or
// printed copies), so print-only rules such as the hardcover surcharge and the
// print bulk discount would apply to it.
class AudioBook : public ElectronicResource {
public:
    AudioBook(std::string id, std::string title, std::string publisher, int year,
              Money pricePerSeat, std::string accessUrl, std::string narrator,
              int durationMinutes,
              LicenseModel license = LicenseModel::AnnualSubscription,
              Money platformFee = Money{});

    const std::string& narrator() const { return narrator_; }
    int durationMinutes() const { return durationMinutes_; }

protected:
    void printDetails(std::ostream& os) const override;

private:
    std::string narrator_;
    int durationMinutes_;
};

}  // namespace bookmgmt
