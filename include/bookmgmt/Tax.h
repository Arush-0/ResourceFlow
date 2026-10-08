#pragma once

#include <cmath>
#include <stdexcept>

#include "bookmgmt/Money.h"
#include "bookmgmt/Resource.h"

namespace bookmgmt {

// Q6: configurable tax rates. Print items (Book, Journal, Thesis) and electronic
// items (ElectronicResource, EBook, AudioBook) are taxed at different rates; which
// one applies is decided by Resource::isDigital(). Rates are given in percent
// (e.g. 12.5) and stored exactly as basis points (1/100 of a percent). Both
// default to 0%, so nothing changes until a rate is set.
class TaxPolicy {
public:
    TaxPolicy() = default;
    TaxPolicy(double printPercent, double electronicPercent) {
        setPrintRatePercent(printPercent);
        setElectronicRatePercent(electronicPercent);
    }

    // Throw std::invalid_argument for a negative (or NaN) rate.
    void setPrintRatePercent(double percent) { printBp_ = toBasisPoints(percent); }
    void setElectronicRatePercent(double percent) { electronicBp_ = toBasisPoints(percent); }
    double printRatePercent() const { return printBp_ / 100.0; }
    double electronicRatePercent() const { return electronicBp_ / 100.0; }

    // Tax due on `preTax` for this kind of resource, rounded half up to a minor unit.
    Money taxOn(const Resource& r, Money preTax) const {
        const std::int64_t bp = r.isDigital() ? electronicBp_ : printBp_;
        return Money::fromMinor((preTax.minorUnits() * bp + 5000) / 10000);
    }
    // preTax + taxOn(r, preTax)
    Money withTax(const Resource& r, Money preTax) const { return preTax + taxOn(r, preTax); }

private:
    static int toBasisPoints(double percent) {
        if (!(percent >= 0.0)) throw std::invalid_argument("tax rate must not be negative");
        return static_cast<int>(std::llround(percent * 100.0));
    }

    int printBp_ = 0;
    int electronicBp_ = 0;
};

}  // namespace bookmgmt
