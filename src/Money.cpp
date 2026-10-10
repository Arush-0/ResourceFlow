#include "bookmgmt/Money.h"

#include <ostream>
#include <stdexcept>

namespace bookmgmt {

Money Money::of(std::int64_t major, int minor,
                const std::string& currency) {
    if (minor < 0 || minor > 99)
        throw std::invalid_argument("minor part must be in 0..99");
    if (currency.empty())
        throw std::invalid_argument("currency code cannot be empty");

    const std::int64_t sign = major < 0 ? -1 : 1;
    return Money(major * 100 + sign * minor, currency);
}

std::string Money::toString() const {
    const std::int64_t absMinor = minor_ < 0 ? -minor_ : minor_;
    std::string s = std::to_string(absMinor / 100);
    const auto frac = absMinor % 100;
    s += '.';
    if (frac < 10) s += '0';
    s += std::to_string(frac);
    return minor_ < 0 ? "-" + s : s;
}

static void checkCurrency(const Money& a, const Money& b) {
    if (a.currency() != b.currency())
        throw std::invalid_argument("currency mismatch");
}

Money& Money::operator+=(Money o) {
    checkCurrency(*this, o);
    minor_ += o.minor_;
    return *this;
}

Money& Money::operator-=(Money o) {
    checkCurrency(*this, o);
    minor_ -= o.minor_;
    return *this;
}

bool operator==(const Money& a, const Money& b) {
    checkCurrency(a, b);
    return a.minorUnits() == b.minorUnits();
}

bool operator!=(const Money& a, const Money& b) {
    return !(a == b);
}

bool operator<(const Money& a, const Money& b) {
    checkCurrency(a, b);
    return a.minorUnits() < b.minorUnits();
}

bool operator<=(const Money& a, const Money& b) {
    return (a < b) || (a == b);
}

bool operator>(const Money& a, const Money& b) {
    return b < a;
}

bool operator>=(const Money& a, const Money& b) {
    return (b < a) || (a == b);
}

std::ostream& operator<<(std::ostream& os, Money m) { return os << m.toString(); }

}  // namespace bookmgmt
