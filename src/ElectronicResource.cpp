#include "bookmgmt/ElectronicResource.h"

#include <ostream>
#include <stdexcept>

namespace bookmgmt {

const char* licenseName(LicenseModel m) {
    switch (m) {
        case LicenseModel::Perpetual: return "Perpetual";
        case LicenseModel::AnnualSubscription: return "Annual subscription";
    }
    return "Unknown";
}

ElectronicResource::ElectronicResource(std::string id, std::string title,
                                       std::string publisher, int year,
                                       Money pricePerSeat, std::string accessUrl,
                                       LicenseModel license, Money platformFee)
    : Resource(std::move(id), std::move(title), std::move(publisher), year, pricePerSeat),
      accessUrl_(std::move(accessUrl)),
      license_(license),
      platformFee_(platformFee) {
    if (platformFee_.isNegative())
        throw std::invalid_argument("platform fee must not be negative");
}

Money ElectronicResource::costFor(int seats) const {
    requirePositive(seats);
    const int fullSeats = seats < kFullPriceSeats ? seats : kFullPriceSeats;
    const int extraSeats = seats - fullSeats;
    Money seatCost = unitPrice() * fullSeats;
    if (extraSeats > 0) {
        const std::int64_t scaled =
            unitPrice().minorUnits() * extraSeats * kExtraSeatPricePercent;
        seatCost += Money::fromMinor((scaled + 50) / 100);  // rounded half up
    }
    return platformFee_ + seatCost;
}

Money ElectronicResource::costForAtPrice(
    int seats, Money vendorPrice) const {
    requirePositive(seats);

    if (vendorPrice.isNegative()) {
        throw std::invalid_argument("vendor price must not be negative");
    }

    const int fullSeats = seats < kFullPriceSeats ? seats : kFullPriceSeats;
    const int extraSeats = seats - fullSeats;

    Money seatCost = vendorPrice * fullSeats;

    if (extraSeats > 0) {
        const std::int64_t scaled =
            vendorPrice.minorUnits() * extraSeats * kExtraSeatPricePercent;
        seatCost += Money::fromMinor((scaled + 50) / 100);
    }

    return platformFee_ + seatCost;
}

void ElectronicResource::printDetails(std::ostream& os) const {
    os << "  access url: " << accessUrl_ << "\n"
       << "  license: " << licenseName(license_) << "\n"
       << "  platform fee: " << platformFee_ << "\n";
}

}  // namespace bookmgmt
