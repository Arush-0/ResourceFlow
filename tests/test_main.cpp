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

int main() {
    testMoney();
    testResourcesAndCost();
    testCatalog();
    testBudget();
    testAcquisition();
    testJournal();
    testEBook();
    testAudioBookAndThesis();
    testHardcoverSurcharge();
    std::cout << (g_checks - g_failures) << "/" << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
