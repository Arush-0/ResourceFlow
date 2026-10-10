// Minimal self-contained test runner (no external framework needed).

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "bookmgmt/bookmgmt.h"

using namespace bookmgmt;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) {                                                           \
            ++g_failures;                                                        \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #cond \
                      << "\n";                                                   \
        }                                                                        \
    } while (0)

#define CHECK_THROWS(expr, ExType)            \
    do {                                      \
        bool thrown_ = false;                 \
        try {                                 \
            (void)(expr);                     \
        } catch (const ExType&) {             \
            thrown_ = true;                   \
        } catch (...) {                       \
        }                                     \
        CHECK(thrown_ && "expected " #ExType); \
    } while (0)

static void testMoney() {
    CHECK(Money::of(12, 5).toString() == "12.05");
    CHECK(Money::of(-3, 50).toString() == "-3.50");
    CHECK(Money::fromMinor(7).toString() == "0.07");
    CHECK(Money::of(10) + Money::of(0, 50) == Money::fromMinor(1050));
    CHECK(Money::of(3) * 4 == Money::of(12));
    CHECK(Money::of(1) < Money::of(2));
    CHECK_THROWS(Money::of(1, 100), std::invalid_argument);
}

static void testResourcesAndCost() {
    Book b("B1", "T", {"A", "B", "C"}, "isbn", "P", 2020, Money::of(100));
    CHECK(b.category() == ResourceCategory::Book);
    CHECK(!b.isDigital());
    CHECK(b.costFor(3) == Money::of(300));
    CHECK_THROWS(b.costFor(0), std::invalid_argument);
    CHECK(joinAuthors(b.authors()) == "A, B and C");

    ElectronicResource e("R1", "DB", "P", 2026, Money::of(10), "url",
                         LicenseModel::AnnualSubscription, Money::of(100));
    CHECK(e.isDigital());
    CHECK(e.costFor(5) == Money::of(150));

    CHECK(e.category() == ResourceCategory::ElectronicResource);

    // Polymorphism through a base-class reference
    const Resource& r = e;
    CHECK(r.costFor(1) == Money::of(110));
    std::ostringstream os;
    os << r;
    CHECK(os.str().find("platform fee: 100.00") != std::string::npos);

    CHECK_THROWS(Book("", "T", {}, "", "", 2000, Money::of(1)), std::invalid_argument);
    CHECK_THROWS(Book("B", "T", {}, "", "", 2000, Money::fromMinor(-1)),
                 std::invalid_argument);
}


static void testCatalogSearches() {
    Catalog c;

    c.emplace<Book>("B1", "Clean Code",
                    std::vector<std::string>{"Robert Martin"},
                    "9780132350884", "Prentice Hall", 2008, Money::of(1));

    c.emplace<EBook>("E1", "Modern C++",
                     std::vector<std::string>{"Bjarne Stroustrup"},
                     "9780321563842", "Publisher", 2013, Money::of(1),
                     "https://example.com", FileFormat::PDF, false);

    c.emplace<Journal>("J1", "Computing Journal", "2049-3630",
                       "Publisher", 2020, Money::of(1), 4);

    c.emplace<Thesis>("T1", "Machine Learning Research",
                      "Alice Johnson", "Example University",
                      "MTech", "Dr Smith", 2022);

    // Author search: Book, EBook and Thesis.
    CHECK(c.searchAuthor("robert").size() == 1);
    CHECK(c.searchAuthor("BJARNE").size() == 1);
    CHECK(c.searchAuthor("alice").size() == 1);
    CHECK(c.searchAuthor("unknown").empty());
    CHECK(c.searchAuthor("").empty());

    // ISBN/ISSN search: Book, EBook and Journal.
    CHECK(c.searchIsbnIssn("9780132350884").size() == 1);
    CHECK(c.searchIsbnIssn("9780321563842").size() == 1);
    CHECK(c.searchIsbnIssn("2049-3630").size() == 1);
    CHECK(c.searchIsbnIssn("unknown").empty());
    CHECK(c.searchIsbnIssn("").empty());

    // Inclusive publication-year range.
    CHECK(c.searchYearRange(2008, 2022).size() == 4);
    CHECK(c.searchYearRange(2013, 2020).size() == 2);
    CHECK(c.searchYearRange(2010, 2019).size() == 1);
    CHECK(c.searchYearRange(2008, 2008).size() == 1);
    CHECK_THROWS(c.searchYearRange(2022, 2008), std::invalid_argument);

    // Results remain in catalogue ID order.
    const auto results = c.searchYearRange(2008, 2022);
    CHECK(results.size() == 4);
    CHECK(results[0]->id() == "B1");
    CHECK(results[1]->id() == "E1");
    CHECK(results[2]->id() == "J1");
    CHECK(results[3]->id() == "T1");
}


static void testCatalog() {
    Catalog c;
    c.emplace<Book>("B1", "Clean Code", std::vector<std::string>{"M"}, "i", "P", 2008,
                    Money::of(1));
    c.emplace<Book>("B2", "Clean Architecture", std::vector<std::string>{"M"}, "i", "P",
                    2017, Money::of(1));
    c.emplace<ElectronicResource>("R1", "ACM Digital Library", "ACM", 2026, Money::of(1),
                                  "url");

    CHECK(c.size() == 3);
    CHECK(c.contains("B1"));
    CHECK(c.find("nope") == nullptr);
    CHECK_THROWS(c.get("nope"), NotFoundError);
    CHECK_THROWS(c.emplace<Book>("B1", "dup", std::vector<std::string>{}, "", "", 1,
                                 Money::of(1)),
                 DuplicateIdError);

    CHECK(c.searchTitle("clean").size() == 2);
    CHECK(c.byCategory(ResourceCategory::ElectronicResource).size() == 1);
    CHECK(c.where([](const Resource& r) { return r.isDigital(); }).size() == 1);

    CHECK(c.holdings("B1") == 0);
    c.addHoldings("B1", 3);
    CHECK(c.holdings("B1") == 3);
    CHECK_THROWS(c.addHoldings("B1", -5), std::invalid_argument);

    c.remove("R1");
    CHECK(c.size() == 2);
    CHECK_THROWS(c.remove("R1"), NotFoundError);
}


static void testCatalogLending() {
    Catalog c;

    c.emplace<Book>("B1", "Clean Code",
                    std::vector<std::string>{"Robert Martin"},
                    "9780132350884", "Prentice Hall", 2008, Money::of(1));

    c.emplace<ElectronicResource>("R1", "Digital Library",
                                  "Publisher", 2026, Money::of(1), "url");

    c.addHoldings("B1", 2);
    c.addHoldings("R1", 2);

    // Print-copy borrowing respects the number of copies held.
    c.borrow("B1");
    c.borrow("B1");
    CHECK(c.borrowedCopies("B1") == 2);
    CHECK(c.holdings("B1") == 2);
    CHECK_THROWS(c.borrow("B1"), std::invalid_argument);

    // Returning a copy makes it available again.
    c.returnCopy("B1");
    CHECK(c.borrowedCopies("B1") == 1);
    c.returnCopy("B1");
    CHECK(c.borrowedCopies("B1") == 0);
    CHECK_THROWS(c.returnCopy("B1"), std::invalid_argument);

    // Electronic sessions respect licensed seats.
    c.openSession("R1");
    c.openSession("R1");
    CHECK(c.activeSessions("R1") == 2);
    CHECK(c.holdings("R1") == 2);
    CHECK_THROWS(c.openSession("R1"), std::invalid_argument);

    // Closing a session releases a seat.
    c.closeSession("R1");
    CHECK(c.activeSessions("R1") == 1);
    c.closeSession("R1");
    CHECK(c.activeSessions("R1") == 0);
    CHECK_THROWS(c.closeSession("R1"), std::invalid_argument);

    // Do not allow the wrong operation for a resource type.
    CHECK_THROWS(c.borrow("R1"), std::invalid_argument);
    CHECK_THROWS(c.returnCopy("R1"), std::invalid_argument);
    CHECK_THROWS(c.openSession("B1"), std::invalid_argument);
    CHECK_THROWS(c.closeSession("B1"), std::invalid_argument);

    // Unknown resource IDs must fail.
    CHECK_THROWS(c.borrow("UNKNOWN"), NotFoundError);
    CHECK_THROWS(c.openSession("UNKNOWN"), NotFoundError);
    CHECK_THROWS(c.borrowedCopies("UNKNOWN"), NotFoundError);
    CHECK_THROWS(c.activeSessions("UNKNOWN"), NotFoundError);
}


static void testBudget() {
    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::Book, {5, Money::of(400)});

    CHECK(b.check(ResourceCategory::Book, 2, Money::of(200)).empty());
    CHECK(!b.check(ResourceCategory::Book, 6, Money::of(10)).empty());   // units
    CHECK(!b.check(ResourceCategory::Book, 1, Money::of(401)).empty());  // spend
    CHECK(!b.check(ResourceCategory::ElectronicResource, 1, Money::of(1001)).empty());  // overall
    CHECK(b.check(ResourceCategory::ElectronicResource, 1, Money::of(900)).empty());    // no quota

    b.commit(ResourceCategory::Book, 4, Money::of(300));
    CHECK(b.spent() == Money::of(300));
    CHECK(*b.unitsRemaining(ResourceCategory::Book) == 1);
    CHECK(*b.spendRemaining(ResourceCategory::Book) == Money::of(100));
    CHECK(!b.unitsRemaining(ResourceCategory::ElectronicResource).has_value());

    CHECK_THROWS(b.commit(ResourceCategory::Book, 2, Money::of(10)), QuotaExceededError);
    CHECK_THROWS(b.commit(ResourceCategory::ElectronicResource, 1, Money::of(800)),
                 BudgetExceededError);
    CHECK_THROWS(b.commit(ResourceCategory::ElectronicResource, 0, Money::of(1)),
                 std::invalid_argument);
    CHECK(b.spent() == Money::of(300));  // failed commits changed nothing
}


static void testBudgetRollover() {
    Budget current(Money::of(10000));
    current.setQuota(ResourceCategory::Book, {5, Money::of(10000)});

    current.commit(ResourceCategory::Book, 2, Money::of(6000));

    // Carry forward 50% of the unspent amount.
    Budget next = current.rollover(50.0);
    CHECK(next.total() == Money::of(2000));
    CHECK(next.spent() == Money::of(0));
    CHECK(next.remaining() == Money::of(2000));

    // Category quotas are preserved, but usage starts fresh.
    CHECK(next.unitsRemaining(ResourceCategory::Book).has_value());
    CHECK(*next.unitsRemaining(ResourceCategory::Book) == 5);
    CHECK(next.usageFor(ResourceCategory::Book).units == 0);

    // The original budget remains unchanged.
    CHECK(current.total() == Money::of(10000));
    CHECK(current.spent() == Money::of(6000));

    // Boundary percentages.
    CHECK(current.rollover(0.0).total() == Money::of(0));
    CHECK(current.rollover(100.0).total() == Money::of(4000));

    // Invalid percentages must be rejected.
    CHECK_THROWS(current.rollover(-1.0), std::invalid_argument);
    CHECK_THROWS(current.rollover(101.0), std::invalid_argument);
}


static void testAcquisition() {
    Catalog c;
    c.emplace<Book>("B1", "Book", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(100));
    c.emplace<ElectronicResource>("R1", "DB", "P", 2026, Money::of(10), "url",
                                  LicenseModel::AnnualSubscription, Money::of(50));
    Budget b(Money::of(500));
    b.setQuota(ResourceCategory::Book, {3, Money::of(1000)});
    AcquisitionManager acq(c, b);

    CHECK(acq.quote("R1", 5) == Money::of(100));
    std::string why;
    CHECK(acq.canPurchase("B1", 3, &why) && why.empty());
    CHECK(!acq.canPurchase("B1", 4, &why) && !why.empty());
    CHECK(!acq.canPurchase("nope", 1, &why));

    const auto& rec = acq.purchase("B1", 2);
    CHECK(rec.approved && rec.cost == Money::of(200) && rec.orderNo == 1);
    CHECK(c.holdings("B1") == 2);

    CHECK_THROWS(acq.purchase("B1", 2), QuotaExceededError);
    CHECK_THROWS(acq.purchase("nope", 1), NotFoundError);
    CHECK(acq.history().size() == 1);  // exceptions don't record

    auto res = acq.processBatch({{"R1", 10}, {"R1", 100}, {"B1", 1}, {"zzz", 1}, {"B1", 0}});
    CHECK(res.size() == 5);
    CHECK(res[0].approved && res[0].cost == Money::of(150));
    CHECK(!res[1].approved);  // 1050 > remaining 150
    CHECK(res[2].approved);
    CHECK(!res[3].approved && res[3].reason.find("not found") != std::string::npos);
    CHECK(!res[4].approved);
    CHECK(acq.totalSpent() == Money::of(450));
    CHECK(b.spent() == acq.totalSpent());
    CHECK(c.holdings("R1") == 10 && c.holdings("B1") == 3);
    CHECK(acq.history().size() == 6);
}

static void testAtomicBatch() {
    Catalog catalog;
    catalog.emplace<Book>(
        "B1", "Book", std::vector<std::string>{"A"},
        "i", "P", 2020, Money::of(100));

    Budget budget(Money::of(1000));
    budget.setQuota(ResourceCategory::Book, {5, Money::of(250)});

    AcquisitionManager acq(catalog, budget);

    // Q11: One request exceeds the cumulative spending quota.
    const auto rejected = acq.processBatch({
        {"B1", 1},
        {"B1", 2}
    }, true);

    CHECK(rejected.size() == 2);
    CHECK(!rejected[0].approved);
    CHECK(!rejected[1].approved);
    CHECK(rejected[1].reason.find("quota") != std::string::npos);
    CHECK(budget.spent() == Money{});
    CHECK(budget.usageFor(ResourceCategory::Book).units == 0);
    CHECK(catalog.holdings("B1") == 0);

    // A valid atomic batch should buy every request.
    const auto approved = acq.processBatch({
        {"B1", 1},
        {"B1", 1}
    }, true);

    CHECK(approved.size() == 2);
    CHECK(approved[0].approved);
    CHECK(approved[1].approved);
    CHECK(budget.spent() == Money::of(200));
    CHECK(budget.usageFor(ResourceCategory::Book).units == 2);
    CHECK(catalog.holdings("B1") == 2);

// The original one-argument behavior remains independent per request.
const auto independent = acq.processBatch({
    {"B1", 1},
    {"B1", 2}
});

CHECK(independent.size() == 2);
CHECK(!independent[0].approved);
CHECK(!independent[1].approved);
CHECK(budget.spent() == Money::of(200));
CHECK(catalog.holdings("B1") == 2);
}

static void testJournal() {
    Journal j("J1", "Computing Research", "1234-5678",
              "University Press", 2026, Money::of(500), 12);

    CHECK(j.category() == ResourceCategory::Journal);
    CHECK(!j.isDigital());
    CHECK(j.issn() == "1234-5678");
    CHECK(j.issuesPerYear() == 12);
    CHECK(j.subscriptionYears() == 1);
    CHECK(j.costFor(3) == Money::of(1500));

    Journal multi("J2", "Systems Research", "8765-4321",
                  "University Press", 2026, Money::of(500), 4, 2);

    CHECK(multi.costFor(3) == Money::of(3000));

    // Journal pricing must work through a Resource reference too.
    const Resource& resource = multi;
    CHECK(resource.costFor(3) == Money::of(3000));

    CHECK_THROWS(j.costFor(0), std::invalid_argument);
    CHECK_THROWS(j.costFor(-1), std::invalid_argument);

    CHECK_THROWS(
        Journal("J3", "Invalid", "1111-2222", "P",
                2026, Money::of(100), 4, 0),
        std::invalid_argument);

    CHECK_THROWS(
        Journal("J4", "Invalid", "1111-2222", "P",
                2026, Money::of(100), 4, -1),
        std::invalid_argument);

    std::ostringstream details;
    details << multi;

    CHECK(details.str().find("issn: 8765-4321") != std::string::npos);
    CHECK(details.str().find("issues per year: 4") != std::string::npos);
    CHECK(details.str().find("subscription years: 2") != std::string::npos);

    Catalog catalog;
    catalog.emplace<Journal>(
        "J5", "Library Journal", "2222-3333",
        "P", 2026, Money::of(100), 6);

    Budget budget(Money::of(1000));
    budget.setQuota(ResourceCategory::Journal, {2, Money::of(250)});

    AcquisitionManager acq(catalog, budget);
    acq.purchase("J5", 2);

    CHECK(catalog.holdings("J5") == 2);
    CHECK(budget.usageFor(ResourceCategory::Journal).units == 2);
    CHECK(budget.usageFor(ResourceCategory::Journal).spent == Money::of(200));

    CHECK_THROWS(acq.purchase("J5", 1), QuotaExceededError);
    CHECK(catalog.holdings("J5") == 2);
    CHECK(budget.spent() == Money::of(200));

    // Test spending quota separately from the unit quota.
    Budget spendBudget(Money::of(1000));
    spendBudget.setQuota(ResourceCategory::Journal, {10, Money::of(150)});

    AcquisitionManager spendAcq(catalog, spendBudget);
    CHECK_THROWS(spendAcq.purchase("J5", 2), QuotaExceededError);
    CHECK(spendBudget.spent() == Money::of(0));
    CHECK(catalog.holdings("J5") == 2);

    std::ostringstream report;
    budget.print(report);
    CHECK(report.str().find("Journal") != std::string::npos);

    // Q5: print bulk discount applies to journal subscriptions too.
    CHECK(multi.costFor(9) == multi.costFor(1) * 9);    // no discount below 10
    CHECK(multi.costFor(10) == multi.costFor(1) * 9);   // 10 copies: 10% off
    CHECK(multi.costFor(20) == multi.costFor(1) * 18);  // 20 copies: 10% off
}

static void testEBook() {
    EBook e("E1", "Clean Code (e)", {"Robert C. Martin"}, "978-0132350884", "PH", 2008,
            Money::of(10), "https://example.org/e1", FileFormat::EPUB, true,
            LicenseModel::AnnualSubscription, Money::of(100));
    CHECK(e.category() == ResourceCategory::EBook);
    CHECK(e.isDigital());
    CHECK(e.format() == FileFormat::EPUB && e.drmProtected());
    CHECK(e.isbn() == "978-0132350884");
    CHECK(joinAuthors(e.authors()) == "Robert C. Martin");
    CHECK(std::string(categoryName(ResourceCategory::EBook)) == "EBook");

    // Pricing is inherited unchanged: platformFee + unitPrice * seats.
    CHECK(e.costFor(5) == Money::of(150));
    CHECK_THROWS(e.costFor(0), std::invalid_argument);
    const ElectronicResource& asElectronic = e;  // works through the parent type
    CHECK(asElectronic.costFor(5) == Money::of(150));

    // printDetails(): inherited fields first, then the new ones.
    std::ostringstream os;
    os << e;
    const std::string out = os.str();
    CHECK(out.find("access url") != std::string::npos);
    CHECK(out.find("platform fee") != std::string::npos);
    CHECK(out.find("authors: Robert C. Martin") != std::string::npos);
    CHECK(out.find("isbn: 978-0132350884") != std::string::npos);
    CHECK(out.find("format: EPUB") != std::string::npos);
    CHECK(out.find("drm protected: yes") != std::string::npos);
    CHECK(out.find("access url") < out.find("authors:"));

    // E-books have a quota separate from other electronic resources.
    Catalog c;
    c.emplace<EBook>("E1", "T", std::vector<std::string>{"A"}, "i", "P", 2020,
                     Money::of(10), "url", FileFormat::PDF, false);
    c.emplace<ElectronicResource>("R1", "DB", "P", 2026, Money::of(10), "url");
    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::EBook, {2, Money::of(100)});
    AcquisitionManager acq(c, b);
    CHECK(acq.canPurchase("E1", 2));
    CHECK(!acq.canPurchase("E1", 3));  // over the EBook unit quota
    CHECK(acq.canPurchase("R1", 50));  // ElectronicResource has no quota
    acq.purchase("E1", 2);
    CHECK(b.usageFor(ResourceCategory::EBook).units == 2);
    CHECK(b.usageFor(ResourceCategory::ElectronicResource).units == 0);
}

static void testAudioBookAndThesis() {
    // AudioBook: a digital, per-seat resource.
    AudioBook a("A1", "Clean Code (audio)", "PH", 2020, Money::of(10), "url",
                "Narrator N", 600, LicenseModel::AnnualSubscription, Money::of(100));
    CHECK(a.narrator() == "Narrator N");
    CHECK(a.durationMinutes() == 600);
    CHECK(a.isDigital());
    CHECK(a.costFor(5) == Money::of(150));  // platformFee + unitPrice * seats
    CHECK_THROWS(a.costFor(0), std::invalid_argument);
    CHECK_THROWS(AudioBook("A2", "T", "P", 2020, Money::of(1), "url", "N", 0),
                 std::invalid_argument);
    const ElectronicResource& asElectronic = a;
    CHECK(asElectronic.costFor(2) == Money::of(120));
    std::ostringstream aos;
    aos << a;
    CHECK(aos.str().find("access url") != std::string::npos);
    CHECK(aos.str().find("narrator: Narrator N") != std::string::npos);
    CHECK(aos.str().find("duration: 600 min") != std::string::npos);

    // Thesis: free by default.
    Thesis t("T1", "Graph Algorithms", "A. Student", "IIIT Delhi", "PhD", "Prof. S", 2024);
    CHECK(t.category() == ResourceCategory::Thesis);
    CHECK(std::string(categoryName(ResourceCategory::Thesis)) == "Thesis");
    CHECK(!t.isDigital());
    CHECK(t.unitPrice() == Money{});
    CHECK(t.costFor(3) == Money{});
    CHECK_THROWS(t.costFor(0), std::invalid_argument);
    CHECK(t.university() == "IIIT Delhi" && t.degree() == "PhD" &&
          t.supervisor() == "Prof. S");
    std::ostringstream tos;
    tos << t;
    CHECK(tos.str().find("university: IIIT Delhi") != std::string::npos);
    CHECK(tos.str().find("degree: PhD") != std::string::npos);
    CHECK(tos.str().find("supervisor: Prof. S") != std::string::npos);

    // A thesis can also carry a price, and works through the budget.
    Thesis paid("T2", "Paid Thesis", "B", "U", "MTech", "S", 2023, Money::of(25));
    CHECK(paid.costFor(2) == Money::of(50));

    Catalog c;
    c.emplace<Thesis>("T1", "Graph Algorithms", "A. Student", "IIIT Delhi", "PhD",
                      "Prof. S", 2024);
    Budget b(Money::of(100));
    b.setQuota(ResourceCategory::Thesis, {2, Money::of(10)});
    AcquisitionManager acq(c, b);
    CHECK(acq.quote("T1", 2) == Money{});
    CHECK(acq.canPurchase("T1", 2));
    CHECK(!acq.canPurchase("T1", 3));  // unit quota still applies
    acq.purchase("T1", 2);
    CHECK(b.spent() == Money{});
    CHECK(c.holdings("T1") == 2);
}

static void testHardcoverSurcharge() {
    Book paper("B1", "T", {"A"}, "i", "P", 2020, Money::of(100));
    Book hard("B2", "T", {"A"}, "i", "P", 2020, Money::of(100), 1, Binding::Hardcover);
    CHECK(paper.costFor(3) == Money::of(300));          // paperback unchanged
    CHECK(hard.costFor(1) == Money::of(120));           // 100 + 20%
    CHECK(hard.costFor(3) == Money::of(360));
    CHECK(hard.unitPrice() == Money::of(100));          // listed price unchanged
    CHECK_THROWS(hard.costFor(0), std::invalid_argument);

    // Rounding to the nearest minor unit (half up).
    Book cheap("B3", "T", {"A"}, "i", "P", 2020, Money::fromMinor(1), 1, Binding::Hardcover);
    CHECK(cheap.costFor(1) == Money::fromMinor(1));     // 1.2 -> 1
    Book odd("B4", "T", {"A"}, "i", "P", 2020, Money::fromMinor(7), 1, Binding::Hardcover);
    CHECK(odd.costFor(1) == Money::fromMinor(8));       // 8.4 -> 8

    // Works through a Resource reference and through the budget.
    const Resource& r = hard;
    CHECK(r.costFor(2) == Money::of(240));
    Catalog c;
    c.emplace<Book>("B2", "T", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(100), 1, Binding::Hardcover);
    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::Book, {5, Money::of(210)});
    AcquisitionManager acq(c, b);
    CHECK(acq.quote("B2", 2) == Money::of(240));
    CHECK(acq.canPurchase("B2", 1));    // 120 <= 210 spend quota
    CHECK(!acq.canPurchase("B2", 2));   // 240 > 210 (would fit at the listed 200)
    acq.purchase("B2", 1);
    CHECK(b.spent() == Money::of(120));
}

static void testBulkDiscounts() {
    // Print books: 10% off from 10 copies.
    Book paper("B1", "T", {"A"}, "i", "P", 2020, Money::of(100));
    CHECK(paper.costFor(9) == Money::of(900));    // no discount below 10
    CHECK(paper.costFor(10) == Money::of(900));   // 1000 - 10%
    CHECK(paper.costFor(20) == Money::of(1800));  // 2000 - 10%

    // Hardcover surcharge (+20%) is applied first, then the bulk discount (-10%).
    Book hard("B2", "T", {"A"}, "i", "P", 2020, Money::of(100), 1, Binding::Hardcover);
    CHECK(hard.costFor(9) == Money::of(1080));    // 900 * 1.2
    CHECK(hard.costFor(12) == Money::of(1296));   // 1200 * 1.2 * 0.9

    // Thesis is a print item too.
    Thesis paidThesis("T1", "T", "A", "U", "PhD", "S", 2024, Money::of(10));
    CHECK(paidThesis.costFor(9) == Money::of(90));
    CHECK(paidThesis.costFor(10) == Money::of(90));  // 100 - 10%
    Thesis freeThesis("T2", "T", "A", "U", "PhD", "S", 2024);
    CHECK(freeThesis.costFor(10) == Money{});

    // Electronic resources: every seat beyond the 50th costs half price;
    // the platform fee is charged once and is not discounted.
    ElectronicResource e("R1", "DB", "P", 2026, Money::of(10), "url",
                         LicenseModel::AnnualSubscription, Money::of(100));
    CHECK(e.costFor(10) == Money::of(200));       // no print discount for seats
    CHECK(e.costFor(49) == Money::of(590));
    CHECK(e.costFor(50) == Money::of(600));       // 100 + 50 * 10
    CHECK(e.costFor(51) == Money::of(605));       // 51st seat at 5
    CHECK(e.costFor(60) == Money::of(650));       // 100 + 500 + 10 * 5
    CHECK(e.costFor(100) == Money::of(850));      // 100 + 500 + 50 * 5

    // Half-price seats are rounded to the nearest minor unit (half up).
    ElectronicResource cheap("R2", "DB", "P", 2026, Money::fromMinor(3), "url");
    CHECK(cheap.costFor(51) == Money::fromMinor(3 * 50 + 2));  // 1.5 -> 2

    // Subclasses of ElectronicResource inherit the rule.
    EBook eb("E1", "T", {"A"}, "i", "P", 2020, Money::of(10), "url", FileFormat::PDF,
             false, LicenseModel::AnnualSubscription, Money::of(100));
    CHECK(eb.costFor(60) == Money::of(650));
    AudioBook ab("A1", "T", "P", 2020, Money::of(10), "url", "N", 60,
                 LicenseModel::AnnualSubscription, Money::of(100));
    CHECK(ab.costFor(60) == Money::of(650));
    const Resource& r = eb;                       // through a base-class reference
    CHECK(r.costFor(60) == Money::of(650));

    // The discounted price is what quotes and quotas see.
    Catalog c;
    c.emplace<Book>("B1", "T", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(100));
    Budget b(Money::of(5000));
    b.setQuota(ResourceCategory::Book, {20, Money::of(900)});
    AcquisitionManager acq(c, b);
    CHECK(acq.quote("B1", 10) == Money::of(900));
    CHECK(acq.canPurchase("B1", 10));             // 900 <= 900 only thanks to the discount
    CHECK(!acq.canPurchase("B1", 11));            // 990 > 900
}

static void testTaxes() {
    // --- TaxPolicy: separate print / electronic rates, rounding, validation ---
    TaxPolicy policy(10.0, 18.0);
    CHECK(policy.printRatePercent() == 10.0 && policy.electronicRatePercent() == 18.0);
    Book book("B1", "T", {"A"}, "i", "P", 2020, Money::of(100));
    ElectronicResource db("R1", "DB", "P", 2026, Money::of(10), "url",
                          LicenseModel::AnnualSubscription, Money::of(100));
    CHECK(policy.taxOn(book, Money::of(300)) == Money::of(30));
    CHECK(policy.withTax(book, Money::of(300)) == Money::of(330));
    CHECK(policy.taxOn(db, Money::of(150)) == Money::of(27));
    CHECK(policy.withTax(db, Money::of(150)) == Money::of(177));
    CHECK(policy.taxOn(book, Money::fromMinor(25)) == Money::fromMinor(3));  // 2.5 -> 3
    CHECK(TaxPolicy().taxOn(book, Money::of(300)) == Money{});               // default 0%
    CHECK_THROWS(TaxPolicy(-1.0, 0.0), std::invalid_argument);
    CHECK_THROWS(policy.setElectronicRatePercent(-0.5), std::invalid_argument);

    // Rates per kind: print = Book/Journal/Thesis, electronic = ElectronicResource/EBook/AudioBook.
    Thesis thesis("T1", "T", "A", "U", "PhD", "S", 2024, Money::of(10));
    EBook eb("E1", "T", {"A"}, "i", "P", 2020, Money::of(10), "url", FileFormat::PDF, false);
    AudioBook ab("A1", "T", "P", 2020, Money::of(10), "url", "N", 60);
    CHECK(policy.taxOn(thesis, Money::of(100)) == Money::of(10));
    CHECK(policy.taxOn(eb, Money::of(100)) == Money::of(18));
    CHECK(policy.taxOn(ab, Money::of(100)) == Money::of(18));

    // --- AcquisitionManager: quotes, quotas and records use the post-tax cost ---
    Catalog c;
    c.emplace<Book>("B1", "Clean Code", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(100));
    c.emplace<ElectronicResource>("R1", "DB", "P", 2026, Money::of(10), "url",
                                  LicenseModel::AnnualSubscription, Money::of(100));
    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::Book, {10, Money::of(320)});
    AcquisitionManager acq(c, b);

    CHECK(acq.canPurchase("B1", 3));               // no tax yet: 300 <= 320
    acq.setTaxPolicy(policy);
    CHECK(acq.quotePreTax("B1", 3) == Money::of(300));
    CHECK(acq.quote("B1", 3) == Money::of(330));   // post-tax
    std::string why;
    CHECK(!acq.canPurchase("B1", 3, &why));        // 330 > 320 spend quota
    CHECK(why.find("spend quota") != std::string::npos);
    CHECK_THROWS(acq.purchase("B1", 3), QuotaExceededError);
    CHECK(acq.history().empty() && b.spent() == Money{} && c.holdings("B1") == 0);

    CHECK(acq.canPurchase("B1", 2));               // 220 <= 320
    const PurchaseRecord& rec = acq.purchase("B1", 2);
    CHECK(rec.approved && rec.preTaxCost == Money::of(200) && rec.tax == Money::of(20) &&
          rec.cost == Money::of(220));
    CHECK(b.spent() == Money::of(220));            // the budget tracks post-tax money
    CHECK(b.usageFor(ResourceCategory::Book).spent == Money::of(220));

    // The overall budget is checked against the post-tax cost as well.
    Budget tight(Money::of(105));
    AcquisitionManager acq2(c, tight);
    acq2.setTaxPolicy(policy);
    CHECK(!acq2.canPurchase("B1", 1, &why));       // 110 > 105
    CHECK(why.find("overall budget") != std::string::npos);
    CHECK_THROWS(acq2.purchase("B1", 1), BudgetExceededError);

    // Electronic items use the electronic rate; changing the policy only affects
    // later orders.
    const PurchaseRecord& erec = acq.purchase("R1", 5);   // 150 pre-tax at 18%
    CHECK(erec.preTaxCost == Money::of(150) && erec.tax == Money::of(27) &&
          erec.cost == Money::of(177));
    acq.setTaxPolicy(TaxPolicy(0.0, 0.0));
    CHECK(acq.purchase("R1", 5).tax == Money{});
    CHECK(acq.history()[0].tax == Money::of(20));  // earlier record unchanged

    // Totals and report show both pre-tax and post-tax figures.
    CHECK(acq.totalPreTax() == Money::of(200 + 150 + 150));
    CHECK(acq.totalTax() == Money::of(20 + 27));
    CHECK(acq.totalSpent() == Money::of(220 + 177 + 150));
    CHECK(acq.totalSpent() == acq.totalPreTax() + acq.totalTax());
    CHECK(b.spent() == acq.totalSpent());
    std::ostringstream os;
    acq.printReport(os);
    CHECK(os.str().find("Total pre-tax: 500.00") != std::string::npos);
    CHECK(os.str().find("Total tax: 47.00") != std::string::npos);
    CHECK(os.str().find("Total spent (post-tax): 547.00") != std::string::npos);

    // processBatch rejects on the post-tax cost.
    Catalog c3;
    c3.emplace<Book>("B1", "T", std::vector<std::string>{"A"}, "i", "P", 2020,
                     Money::of(100));
    Budget b3(Money::of(1000));
    b3.setQuota(ResourceCategory::Book, {10, Money::of(315)});
    AcquisitionManager acq3(c3, b3);
    acq3.setTaxPolicy(policy);
    auto res = acq3.processBatch({{"B1", 1}, {"B1", 1}, {"B1", 1}});
    CHECK(res[0].approved && res[1].approved && !res[2].approved);  // 330 > 315 (300 untaxed would fit)
    CHECK(res[2].preTaxCost == Money::of(100) && res[2].cost == Money::of(110));
}

static void testTitleQuota() {
    // --- Budget level ---
    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::Book, {10, Money::of(500), 2});  // at most 2 titles
    CHECK(b.quotaFor(ResourceCategory::Book)->maxTitles == 2);
    CHECK(b.titlesRemaining(ResourceCategory::Book) == 2);
    b.commit(ResourceCategory::Book, 1, Money::of(10), "B1");
    b.commit(ResourceCategory::Book, 1, Money::of(10), "B1");  // same title again: not new
    CHECK(b.usageFor(ResourceCategory::Book).titles == 1);
    CHECK(b.titlesRemaining(ResourceCategory::Book) == 1);
    CHECK(b.check(ResourceCategory::Book, 1, Money::of(10), "B2").empty());
    b.commit(ResourceCategory::Book, 1, Money::of(10), "B2");
    CHECK(b.usageFor(ResourceCategory::Book).titles == 2);
    CHECK(b.titlesRemaining(ResourceCategory::Book) == 0);

    // A third different title is refused and nothing changes...
    const std::string why = b.check(ResourceCategory::Book, 1, Money::of(10), "B3");
    CHECK(why.find("title quota exceeded") != std::string::npos);
    CHECK_THROWS(b.commit(ResourceCategory::Book, 1, Money::of(10), "B3"),
                 QuotaExceededError);
    CHECK(b.usageFor(ResourceCategory::Book).units == 3);
    CHECK(b.usageFor(ResourceCategory::Book).titles == 2);
    CHECK(b.spent() == Money::of(30));
    // ...but the two titles already bought can still be bought again.
    CHECK(b.check(ResourceCategory::Book, 2, Money::of(20), "B1").empty());
    CHECK(b.check(ResourceCategory::Book, 2, Money::of(20), "B2").empty());

    // The unit quota is still checked first, then spend, then titles.
    CHECK(b.check(ResourceCategory::Book, 8, Money::of(10), "B3").find("unit quota") !=
          std::string::npos);

    // Title limits are per category; no limit means unlimited titles.
    CHECK(b.check(ResourceCategory::EBook, 1, Money::of(10), "E1").empty());
    CHECK(!b.titlesRemaining(ResourceCategory::EBook).has_value());
    b.setQuota(ResourceCategory::Journal, {5, Money::of(500)});  // quota without a title limit
    for (const char* id : {"J1", "J2", "J3", "J4"})
        b.commit(ResourceCategory::Journal, 1, Money::of(1), id);
    CHECK(b.usageFor(ResourceCategory::Journal).titles == 4);
    CHECK(!b.titlesRemaining(ResourceCategory::Journal).has_value());

    // Calls without a title id are not tracked (existing behaviour).
    b.commit(ResourceCategory::Book, 1, Money::of(10));
    CHECK(b.usageFor(ResourceCategory::Book).titles == 2);

    // A limit of 0 titles blocks every purchase in the category; negatives are invalid.
    Budget none(Money::of(100));
    none.setQuota(ResourceCategory::Book, {5, Money::of(100), 0});
    CHECK(!none.check(ResourceCategory::Book, 1, Money::of(1), "B1").empty());
    CHECK_THROWS(none.setQuota(ResourceCategory::Book, {5, Money::of(100), -1}),
                 std::invalid_argument);

    // The report lists titles used/max.
    std::ostringstream os;
    b.print(os);
    CHECK(os.str().find("Titles used/max") != std::string::npos);
    CHECK(os.str().find("2/2") != std::string::npos);

    // --- AcquisitionManager level ---
    Catalog c;
    for (const char* id : {"B1", "B2", "B3"})
        c.emplace<Book>(id, std::string("Title ") + id, std::vector<std::string>{"A"}, "i",
                        "P", 2020, Money::of(10));
    c.emplace<EBook>("E1", "T", std::vector<std::string>{"A"}, "i", "P", 2020, Money::of(10),
                     "url", FileFormat::PDF, false);
    Budget b2(Money::of(1000));
    b2.setQuota(ResourceCategory::Book, {50, Money::of(1000), 2});
    AcquisitionManager acq(c, b2);
    acq.purchase("B1", 1);
    acq.purchase("B2", 1);
    acq.purchase("B1", 2);                              // repeat title: approved
    std::string reason;
    CHECK(!acq.canPurchase("B3", 1, &reason));
    CHECK(reason.find("title quota exceeded") != std::string::npos);
    CHECK_THROWS(acq.purchase("B3", 1), QuotaExceededError);
    CHECK(acq.history().size() == 3 && c.holdings("B3") == 0);
    CHECK(acq.canPurchase("E1", 5));                    // e-books have their own category

    auto res = acq.processBatch({{"B2", 1}, {"B3", 1}, {"E1", 1}});
    CHECK(res[0].approved && !res[1].approved && res[2].approved);
    CHECK(res[1].reason.find("title quota exceeded") != std::string::npos);
    CHECK(b2.usageFor(ResourceCategory::Book).titles == 2);
    CHECK(b2.usageFor(ResourceCategory::Book).units == 5);
}

static void testCancellation() {
    Catalog c;
    c.emplace<Book>("B1", "Clean Code", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(100));
    c.emplace<Book>("B2", "Refactoring", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(50));
    c.emplace<Book>("B3", "Third", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(10));
    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::Book, {10, Money::of(800), 2});  // max 2 titles
    AcquisitionManager acq(c, b);
    acq.setTaxPolicy(TaxPolicy(10.0, 0.0));

    acq.purchase("B1", 3);   // order #1: 300 + 30 tax = 330
    acq.purchase("B2", 2);   // order #2: 100 + 10 tax = 110
    CHECK(b.spent() == Money::of(440) && c.holdings("B1") == 3);
    CHECK(!acq.canPurchase("B3", 1));  // title quota: B1 and B2 already bought

    // Changing the tax rate later must not change what is refunded.
    acq.setTaxPolicy(TaxPolicy(50.0, 0.0));
    const PurchaseRecord& cancel = acq.cancel(1);
    CHECK(cancel.orderNo == 3 && cancel.isCancellation && cancel.cancelsOrderNo == 1);
    CHECK(cancel.approved && cancel.quantity == -3 && cancel.cost == Money::of(-330));
    CHECK(cancel.preTaxCost == Money::of(-300) && cancel.tax == Money::of(-30));
    CHECK(cancel.resourceId == "B1" && cancel.title == "Clean Code");

    // Budget, quota usage and holdings are refunded.
    CHECK(b.spent() == Money::of(110));
    CHECK(b.usageFor(ResourceCategory::Book).units == 2);
    CHECK(b.usageFor(ResourceCategory::Book).spent == Money::of(110));
    CHECK(c.holdings("B1") == 0 && c.holdings("B2") == 2);
    // ...and the freed title slot lets a new title be bought (Q7).
    CHECK(b.usageFor(ResourceCategory::Book).titles == 1);
    CHECK(acq.canPurchase("B3", 1));

    // The original record is kept unchanged, and a separate record was added.
    CHECK(acq.history().size() == 3);
    CHECK(acq.history()[0].orderNo == 1 && acq.history()[0].approved &&
          !acq.history()[0].isCancellation && acq.history()[0].cost == Money::of(330));
    CHECK(acq.isCancelled(1) && !acq.isCancelled(2));
    // Totals net out and agree with the budget.
    CHECK(acq.totalSpent() == Money::of(110) && b.spent() == acq.totalSpent());
    CHECK(acq.totalPreTax() == Money::of(100) && acq.totalTax() == Money::of(10));

    // Invalid cancellations throw and change nothing.
    CHECK_THROWS(acq.cancel(1), std::invalid_argument);    // already cancelled
    CHECK_THROWS(acq.cancel(3), std::invalid_argument);    // is a cancellation
    CHECK_THROWS(acq.cancel(99), std::invalid_argument);   // no such order
    CHECK(acq.history().size() == 3 && b.spent() == Money::of(110));

    // A rejected order cannot be cancelled.
    Budget tiny(Money::of(10));
    AcquisitionManager acq2(c, tiny);
    auto res = acq2.processBatch({{"B1", 1}});
    CHECK(!res[0].approved);
    CHECK_THROWS(acq2.cancel(res[0].orderNo), std::invalid_argument);

    // Cancelling part of a title's purchases keeps the title counted.
    acq.purchase("B2", 1);                                  // order #4
    acq.cancel(4);                                          // order #5
    CHECK(c.holdings("B2") == 2 && b.usageFor(ResourceCategory::Book).titles == 1);
    CHECK(b.spent() == Money::of(110));

    // Cancelling frees quota room: spend quota 150 allows one order only until cancelled.
    Budget b3(Money::of(1000));
    b3.setQuota(ResourceCategory::Book, {5, Money::of(150)});
    AcquisitionManager acq3(c, b3);
    acq3.purchase("B1", 1);                                 // 100 of 150
    CHECK(!acq3.canPurchase("B1", 1));
    acq3.cancel(1);
    CHECK(acq3.canPurchase("B1", 1) && b3.spent() == Money{});
    acq3.purchase("B1", 1);                                 // can be bought again
    CHECK(b3.spent() == Money::of(100));

    // Budget::refund directly: exact reverse of commit, never more than recorded.
    Budget r(Money::of(100));
    r.commit(ResourceCategory::Journal, 2, Money::of(40), "J1");
    CHECK_THROWS(r.refund(ResourceCategory::Journal, 3, Money::of(10), "J1"),
                 std::invalid_argument);                    // too many units
    CHECK_THROWS(r.refund(ResourceCategory::Journal, 1, Money::of(50), "J1"),
                 std::invalid_argument);                    // too much money
    CHECK_THROWS(r.refund(ResourceCategory::Journal, 1, Money::of(10), "J2"),
                 std::invalid_argument);                    // wrong title
    CHECK(r.spent() == Money::of(40));                      // nothing changed
    r.refund(ResourceCategory::Journal, 2, Money::of(40), "J1");
    CHECK(r.spent() == Money{} && r.usageFor(ResourceCategory::Journal).units == 0 &&
          r.usageFor(ResourceCategory::Journal).titles == 0);

    // The report shows both the original and the cancellation record.
    std::ostringstream os;
    acq.printReport(os);
    CHECK(os.str().find("CANCELLATION") != std::string::npos);
    CHECK(os.str().find("[cancelled by #3]") != std::string::npos);
    CHECK(os.str().find("[cancels #1]") != std::string::npos);
}


static void testDepartmentBudgets() {
    Catalog catalog;
    catalog.emplace<Book>("B1", "Algorithms",
                          std::vector<std::string>{"Author"},
                          "ISBN-1", "Publisher", 2024, Money::of(100));

    Budget defaultBudget(Money::of(10000));
    Budget csBudget(Money::of(150));
    Budget physicsBudget(Money::of(300));

    csBudget.setQuota(ResourceCategory::Book, {5, Money::of(150)});
    physicsBudget.setQuota(ResourceCategory::Book, {5, Money::of(300)});

    AcquisitionManager acq(catalog, defaultBudget);
    acq.addDepartment("Computer Science", csBudget);
    acq.addDepartment("Physics", physicsBudget);

    // Each department can make purchases from its own budget.
    const auto& csOrder =
        acq.purchase("Computer Science", "B1", 1);
    CHECK(csOrder.approved);
    CHECK(csOrder.department == "Computer Science");
    CHECK(csBudget.spent() == Money::of(100));
    CHECK(physicsBudget.spent() == Money{});

    const auto& physicsOrder =
        acq.purchase("Physics", "B1", 2);
    CHECK(physicsOrder.approved);
    CHECK(physicsOrder.department == "Physics");
    CHECK(physicsBudget.spent() == Money::of(200));
    CHECK(csBudget.spent() == Money::of(100));

    // Computer Science cannot exceed its own spend quota.
    std::string reason;
    CHECK(!acq.canPurchase("Computer Science", "B1", 1, &reason));
    CHECK(!reason.empty());

    // The failed Computer Science request does not block Physics.
    CHECK(acq.canPurchase("Physics", "B1", 1));

    // Batch requests name the department to be charged.
    const auto batch = acq.processBatch({
        {"B1", 1, "Computer Science"},
        {"B1", 1, "Physics"}
    });
    CHECK(batch.size() == 2);
    CHECK(!batch[0].approved);
    CHECK(batch[0].department == "Computer Science");
    CHECK(batch[1].approved);
    CHECK(batch[1].department == "Physics");
    CHECK(physicsBudget.spent() == Money::of(300));

    // Cancelling a Physics order refunds Physics, not Computer Science.
    acq.cancel(2);
    CHECK(physicsBudget.spent() == Money::of(100));
    CHECK(csBudget.spent() == Money::of(100));
    CHECK(acq.history().back().isCancellation);
    CHECK(acq.history().back().department=="Physics");
    // Unknown departments must be rejected clearly.
    CHECK(!acq.canPurchase("Chemistry", "B1", 1, &reason));
    CHECK(reason.find("unknown department") != std::string::npos);
    CHECK_THROWS(acq.purchase("Chemistry", "B1", 1),
                 std::invalid_argument);
}

static void testVendors() {
    Catalog catalog;
    catalog.emplace<Book>(
        "V1", "Vendor Test Book", std::vector<std::string>{"Author"},
        "ISBN-V1", "Publisher", 2026, Money::of(500));

    Budget budget(Money::of(2000));
    AcquisitionManager acq(catalog, budget);

    // The cheapest vendor should be selected.
    acq.addVendorOffer("V1", "Vendor A", Money::of(500));
    acq.addVendorOffer("V1", "Vendor C", Money::of(480));
    acq.addVendorOffer("V1", "Vendor B", Money::of(450));

    CHECK(acq.quotePreTax("V1", 1) == Money::of(450));
    CHECK(acq.quote("V1", 1) == Money::of(450));
    CHECK(acq.canPurchase("V1", 1));

    const auto& rec = acq.purchase("V1", 1);
    CHECK(rec.approved);
    CHECK(rec.preTaxCost == Money::of(450));
    CHECK(rec.vendor == "Vendor B");

    // Equal prices are resolved alphabetically.
    Catalog tieCatalog;
    tieCatalog.emplace<Book>(
        "V2", "Tie Test Book", std::vector<std::string>{"Author"},
        "ISBN-V2", "Publisher", 2026, Money::of(500));

    Budget tieBudget(Money::of(2000));
    AcquisitionManager tieAcq(tieCatalog, tieBudget);
    tieAcq.addVendorOffer("V2", "Zeta", Money::of(400));
    tieAcq.addVendorOffer("V2", "Alpha", Money::of(400));

    const auto& tieRec = tieAcq.purchase("V2", 1);
    CHECK(tieRec.vendor == "Alpha");
    CHECK(tieRec.preTaxCost == Money::of(400));

    // The order report should identify the chosen vendor.
    std::ostringstream report;
    acq.printReport(report);
    CHECK(report.str().find("vendor: Vendor B") != std::string::npos);

    // Invalid offers should be rejected.
    CHECK_THROWS(
        acq.addVendorOffer("V1", "", Money::of(100)),
        std::invalid_argument);
    CHECK_THROWS(
        acq.addVendorOffer("V1", "Vendor D", Money::of(-1)),
        std::invalid_argument);
    CHECK_THROWS(
        acq.addVendorOffer("V1", "Vendor A", Money::of(300)),
        std::invalid_argument);
    CHECK_THROWS(
        acq.addVendorOffer("UNKNOWN", "Vendor X", Money::of(100)),
        NotFoundError);
}


static void testMoneyCurrencies() {
    Money inr1 = Money::of(100, 0, "INR");
    Money inr2 = Money::of(50, 0, "INR");
    Money usd = Money::of(100, 0, "USD");

    // Default currency remains INR.
    CHECK(Money::of(100).currency() == "INR");
    CHECK(Money::fromMinor(500).currency() == "INR");

    // Same-currency arithmetic.
    CHECK((inr1 + inr2) == Money::of(150, 0, "INR"));
    CHECK((inr1 - inr2) == Money::of(50, 0, "INR"));

    Money total = inr1;
    total += inr2;
    CHECK(total == Money::of(150, 0, "INR"));

    total -= inr2;
    CHECK(total == inr1);

    // Multiplication preserves currency.
    CHECK((inr1 * 2).currency() == "INR");
    CHECK((2 * usd).currency() == "USD");

    // Same-currency comparisons.
    CHECK(inr1 == Money::of(100, 0, "INR"));
    CHECK(inr1 != inr2);
    CHECK(inr2 < inr1);
    CHECK(inr2 <= inr1);
    CHECK(inr1 > inr2);
    CHECK(inr1 >= inr2);

    // Different currencies must reject arithmetic.
    CHECK_THROWS(inr1 + usd, std::invalid_argument);
    CHECK_THROWS(inr1 - usd, std::invalid_argument);

    Money mutableInr = inr1;
    CHECK_THROWS(mutableInr += usd, std::invalid_argument);
    CHECK(mutableInr == inr1);  // Failed addition changes nothing.

    CHECK_THROWS(mutableInr -= usd, std::invalid_argument);
    CHECK(mutableInr == inr1);  // Failed subtraction changes nothing.

    // Different currencies must reject every comparison.
    CHECK_THROWS(inr1 == usd, std::invalid_argument);
    CHECK_THROWS(inr1 != usd, std::invalid_argument);
    CHECK_THROWS(inr1 < usd, std::invalid_argument);
    CHECK_THROWS(inr1 <= usd, std::invalid_argument);
    CHECK_THROWS(inr1 > usd, std::invalid_argument);
    CHECK_THROWS(inr1 >= usd, std::invalid_argument);

    // Currency codes must not be empty.
    CHECK_THROWS(Money::of(10, 0, ""), std::invalid_argument);
    CHECK_THROWS(Money::fromMinor(100, ""), std::invalid_argument);
}


int main() {
    testMoney();
    testResourcesAndCost();
    testMoneyCurrencies();
    testCatalog();
   testCatalogSearches();
   testCatalogLending();
   testBudget();
    testBudgetRollover();
    testAcquisition();
    testAtomicBatch();
    testJournal();
    testEBook();
    testAudioBookAndThesis();
    testHardcoverSurcharge();
    testBulkDiscounts();
    testTaxes();
    testTitleQuota();
    testCancellation();
    testDepartmentBudgets();
    testVendors();
    std::cout << (g_checks - g_failures) << "/" << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
