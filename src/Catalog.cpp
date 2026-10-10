#include "bookmgmt/Catalog.h"
#include "bookmgmt/Book.h"
#include "bookmgmt/EBook.h"
#include "bookmgmt/Journal.h"
#include "bookmgmt/Thesis.h"
#include <algorithm>
#include <cctype>
#include <stdexcept>

#include "bookmgmt/Exceptions.h"

namespace bookmgmt {

namespace {
std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return s;
}
}  // namespace

Resource& Catalog::add(std::unique_ptr<Resource> r) {
    if (!r) throw std::invalid_argument("cannot add a null resource");
    const std::string id = r->id();
    if (items_.count(id)) throw DuplicateIdError(id);
    Entry& e = items_[id];
    e.resource = std::move(r);
    return *e.resource;
}

bool Catalog::contains(const std::string& id) const { return items_.count(id) > 0; }

Resource* Catalog::find(const std::string& id) {
    auto it = items_.find(id);
    return it == items_.end() ? nullptr : it->second.resource.get();
}

const Resource* Catalog::find(const std::string& id) const {
    auto it = items_.find(id);
    return it == items_.end() ? nullptr : it->second.resource.get();
}

Resource& Catalog::get(const std::string& id) {
    if (Resource* r = find(id)) return *r;
    throw NotFoundError(id);
}

const Resource& Catalog::get(const std::string& id) const {
    if (const Resource* r = find(id)) return *r;
    throw NotFoundError(id);
}

void Catalog::remove(const std::string& id) {
    if (items_.erase(id) == 0) throw NotFoundError(id);
}

int Catalog::holdings(const std::string& id) const {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);
    return it->second.holdings;
}

void Catalog::addHoldings(const std::string& id, int units) {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);
    if (it->second.holdings + units < 0)
        throw std::invalid_argument("holdings cannot become negative");
    it->second.holdings += units;
}

void Catalog::borrow(const std::string& id) {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);

    Entry& entry = it->second;
    if (entry.resource->isDigital())
        throw std::invalid_argument("cannot borrow a digital resource as a print copy");
    if (entry.borrowed >= entry.holdings)
        throw std::invalid_argument("no print copies available to borrow");

    ++entry.borrowed;
}

void Catalog::returnCopy(const std::string& id) {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);

    Entry& entry = it->second;
    if (entry.resource->isDigital())
        throw std::invalid_argument("cannot return a print copy of a digital resource");
    if (entry.borrowed == 0)
        throw std::invalid_argument("no borrowed copies to return");

    --entry.borrowed;
}

void Catalog::openSession(const std::string& id) {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);

    Entry& entry = it->second;
    if (!entry.resource->isDigital())
        throw std::invalid_argument("cannot open an electronic session for a print resource");
    if (entry.activeSessions >= entry.holdings)
        throw std::invalid_argument("no electronic seats available");

    ++entry.activeSessions;
}

void Catalog::closeSession(const std::string& id) {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);

    Entry& entry = it->second;
    if (!entry.resource->isDigital())
        throw std::invalid_argument("cannot close an electronic session for a print resource");
    if (entry.activeSessions == 0)
        throw std::invalid_argument("no active sessions to close");

    --entry.activeSessions;
}

int Catalog::borrowedCopies(const std::string& id) const {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);
    return it->second.borrowed;
}

int Catalog::activeSessions(const std::string& id) const {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);
    return it->second.activeSessions;
}

std::vector<const Resource*> Catalog::where(
    const std::function<bool(const Resource&)>& pred) const {
    std::vector<const Resource*> out;
    for (const auto& [id, entry] : items_)
        if (pred(*entry.resource)) out.push_back(entry.resource.get());
    return out;
}

std::vector<const Resource*> Catalog::all() const {
    return where([](const Resource&) { return true; });
}

std::vector<const Resource*> Catalog::byCategory(ResourceCategory c) const {
    return where([c](const Resource& r) { return r.category() == c; });
}

std::vector<const Resource*> Catalog::searchTitle(const std::string& text) const {
    const std::string needle = lower(text);
    return where([&needle](const Resource& r) {
        return lower(r.title()).find(needle) != std::string::npos;
    });
}


std::vector<const Resource*> Catalog::searchAuthor(
    const std::string& text) const {
    const std::string needle = lower(text);
    if (needle.empty()) return {};

    return where([&needle](const Resource& r) {
        if (const auto* book = dynamic_cast<const Book*>(&r)) {
            for (const auto& author : book->authors()) {
                if (lower(author).find(needle) != std::string::npos)
                    return true;
            }
        }

        if (const auto* ebook = dynamic_cast<const EBook*>(&r)) {
            for (const auto& author : ebook->authors()) {
                if (lower(author).find(needle) != std::string::npos)
                    return true;
            }
        }

        if (const auto* thesis = dynamic_cast<const Thesis*>(&r)) {
            return lower(thesis->author()).find(needle) != std::string::npos;
        }

        return false;
    });
}

std::vector<const Resource*> Catalog::searchIsbnIssn(
    const std::string& text) const {
    const std::string needle = lower(text);
    if (needle.empty()) return {};

    return where([&needle](const Resource& r) {
        if (const auto* book = dynamic_cast<const Book*>(&r))
            return lower(book->isbn()).find(needle) != std::string::npos;

        if (const auto* ebook = dynamic_cast<const EBook*>(&r))
            return lower(ebook->isbn()).find(needle) != std::string::npos;

        if (const auto* journal = dynamic_cast<const Journal*>(&r))
            return lower(journal->issn()).find(needle) != std::string::npos;

        return false;
    });
}

std::vector<const Resource*> Catalog::searchYearRange(
    int startYear, int endYear) const {
    if (startYear > endYear)
        throw std::invalid_argument("Start year must not exceed end year");

    return where([startYear, endYear](const Resource& r) {
        return r.year() >= startYear && r.year() <= endYear;
    });
}


}  // namespace bookmgmt
