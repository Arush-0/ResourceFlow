// Demo: builds a small catalog, sets a budget with per-category quotas,
// and runs a batch of purchase requests through the acquisition manager.

#include <iostream>

#include "bookmgmt/bookmgmt.h"

using namespace bookmgmt;

int main() {
    Catalog catalog;

    catalog.emplace<Book>("B001", "Clean Code", std::vector<std::string>{"Robert C. Martin"},
                          "978-0132350884", "Prentice Hall", 2008, Money::of(450));
    catalog.emplace<Book>("B002", "The C++ Programming Language",
                          std::vector<std::string>{"Bjarne Stroustrup"}, "978-0321563842",
                          "Addison-Wesley", 2013, Money::of(1200), 4, Binding::Hardcover);
    catalog.emplace<ElectronicResource>("R001", "IEEE Xplore Digital Library", "IEEE", 2026,
                                        Money::of(150), "https://ieeexplore.example",
                                        LicenseModel::AnnualSubscription, Money::of(2000));
    catalog.emplace<ElectronicResource>("R002", "MATLAB Campus Licence", "MathWorks", 2026,
                                        Money::of(400), "https://licensing.example/matlab",
                                        LicenseModel::Perpetual);

    std::cout << "=== Catalog ===\n";
    for (const Resource* r : catalog.all()) std::cout << r->summary() << "\n";

    std::cout << "\n=== Details of R001 ===\n" << catalog.get("R001");

    Budget budget(Money::of(20000));
    budget.setQuota(ResourceCategory::Book, {10, Money::of(8000)});
    budget.setQuota(ResourceCategory::ElectronicResource, {40, Money::of(12000)});

    AcquisitionManager acq(catalog, budget);

    std::cout << "\n=== Quotes ===\n";
    std::cout << "5 copies of B002  = " << acq.quote("B002", 5) << "\n";
    std::cout << "20 seats of R001  = " << acq.quote("R001", 20) << "  (incl. platform fee)\n";

    acq.processBatch({
        {"B001", 4},   // 1800  ok
        {"B002", 5},   // 6000  ok  -> book spend 7800
        {"B001", 1},   // 450   rejected: book spend quota (200 left)
        {"R001", 20},  // 5000  ok
        {"R002", 25},  // 10000 rejected: e-resource unit quota (20 seats left)
        {"R002", 15},  // 6000  ok  -> e-resource spend 11000
        {"R002", 5},   // 2000  rejected: e-resource spend quota (1000 left)
        {"X999", 1},   // rejected: unknown id
    });

    std::cout << "\n=== Acquisition report ===\n";
    acq.printReport(std::cout);

    std::cout << "\n=== Budget ===\n";
    budget.print(std::cout);

    std::cout << "\n=== Holdings ===\n";
    for (const Resource* r : catalog.all())
        std::cout << "  " << r->id() << ": " << catalog.holdings(r->id())
                  << (r->isDigital() ? " seats" : " copies") << "\n";

    // Direct purchase: errors are reported with exceptions
    std::cout << "\n=== Direct purchase that breaks a quota ===\n";
    try {
        acq.purchase("B002", 1);
    } catch (const QuotaExceededError& e) {
        std::cout << "QuotaExceededError: " << e.what() << "\n";
    }
    std::cout << "\n=== Q1: Journal subscription ===\n";

    Catalog journalCatalog;
    journalCatalog.emplace<Journal>(
        "J001", "Computing Research", "1234-5678",
        "University Press", 2026, Money::of(500), 12, 2);

    Budget journalBudget(Money::of(5000));
    journalBudget.setQuota(
        ResourceCategory::Journal, {3, Money::of(3000)});

    AcquisitionManager journalAcq(journalCatalog, journalBudget);

    std::cout << journalCatalog.get("J001");

    std::cout << "Quote for 3 copies over 2 years: "
              << journalAcq.quote("J001", 3) << "\n";

    journalAcq.purchase("J001", 3);

    journalAcq.printReport(std::cout);
    journalBudget.print(std::cout);

    std::cout << "Journal copies held: "
              << journalCatalog.holdings("J001") << "\n";

    try {
        journalAcq.purchase("J001", 1);
    } catch (const QuotaExceededError& e) {
        std::cout << "Expected journal quota rejection: "
                  << e.what() << "\n";
    }
    std::cout << "\n=== Q2: EBook ===\n";
    Catalog ebookCatalog;
    ebookCatalog.emplace<EBook>("E001", "Clean Code (e-book)",
                                std::vector<std::string>{"Robert C. Martin"},
                                "978-0132350884", "Prentice Hall", 2008, Money::of(300),
                                "https://example.org/e001", FileFormat::EPUB, true,
                                LicenseModel::AnnualSubscription, Money::of(200));
    std::cout << ebookCatalog.get("E001");
    Budget ebookBudget(Money::of(5000));
    ebookBudget.setQuota(ResourceCategory::EBook, {10, Money::of(2000)});
    AcquisitionManager ebookAcq(ebookCatalog, ebookBudget);
    std::cout << "5 seats of E001 = " << ebookAcq.quote("E001", 5)
              << "  (platform fee + 5 x unit price)\n";
    ebookAcq.purchase("E001", 5);
    std::cout << "Seats held: " << ebookCatalog.holdings("E001") << "\n";
    std::cout << "Can buy 6 more? " << (ebookAcq.canPurchase("E001", 6) ? "yes" : "no")
              << " (EBook quota is 10 seats)\n";
    ebookBudget.print(std::cout);

    std::cout << "\n=== Q3: AudioBook and Thesis ===\n";
    Catalog q3Catalog;
    q3Catalog.emplace<AudioBook>("A001", "Clean Code (audio)", "Prentice Hall", 2020,
                                 Money::of(200), "https://example.org/a001",
                                 "Narrator N", 600, LicenseModel::AnnualSubscription,
                                 Money::of(100));
    q3Catalog.emplace<Thesis>("T001", "Graph Algorithms", "A. Student", "IIIT Delhi",
                              "PhD", "Prof. S", 2024);
    std::cout << q3Catalog.get("A001") << q3Catalog.get("T001");
    Budget q3Budget(Money::of(2000));
    q3Budget.setQuota(ResourceCategory::ElectronicResource, {10, Money::of(1500)});
    q3Budget.setQuota(ResourceCategory::Thesis, {5, Money::of(0)});
    AcquisitionManager q3Acq(q3Catalog, q3Budget);
    std::cout << "3 seats of A001 = " << q3Acq.quote("A001", 3) << "\n";
    std::cout << "2 copies of T001 = " << q3Acq.quote("T001", 2) << "  (free)\n";
    q3Acq.purchase("A001", 3);
    q3Acq.purchase("T001", 2);
    q3Budget.print(std::cout);

    std::cout << "\n=== Q4: Hardcover surcharge ===\n";
    Book paperback("P1", "Clean Code", {"Robert C. Martin"}, "978-0132350884",
                   "Prentice Hall", 2008, Money::of(450), 1, Binding::Paperback);
    Book hardcover("H1", "Clean Code", {"Robert C. Martin"}, "978-0132350884",
                   "Prentice Hall", 2008, Money::of(450), 1, Binding::Hardcover);
    std::cout << "3 paperback copies = " << paperback.costFor(3) << "\n";
    std::cout << "3 hardcover copies = " << hardcover.costFor(3)
              << "  (20% more than 1350.00)\n";

    std::cout << "\n=== Q5: Bulk discounts ===\n";
    std::cout << "Paperback x8  = " << paperback.costFor(8) << "  (no discount)\n";
    std::cout << "Paperback x10 = " << paperback.costFor(10) << "  (10% off 4500.00)\n";
    std::cout << "Hardcover x10 = " << hardcover.costFor(10)
              << "  (+20% surcharge, then 10% off)\n";
    ElectronicResource bulkDb("R900", "Research Database", "Elsevier", 2026,
                              Money::of(100), "https://example.org/db",
                              LicenseModel::AnnualSubscription, Money::of(500));
    std::cout << "Database x50 seats = " << bulkDb.costFor(50) << "\n";
    std::cout << "Database x60 seats = " << bulkDb.costFor(60)
              << "  (seats 51-60 at half price)\n";

    std::cout << "\n=== Q6: Taxes ===\n";
    Catalog taxCatalog;
    taxCatalog.emplace<Book>("TB1", "Clean Code", std::vector<std::string>{"Robert C. Martin"},
                             "978-0132350884", "Prentice Hall", 2008, Money::of(450));
    taxCatalog.emplace<ElectronicResource>("TR1", "Research Database", "Elsevier", 2026,
                                           Money::of(100), "https://example.org/db",
                                           LicenseModel::AnnualSubscription, Money::of(500));
    Budget taxBudget(Money::of(5000));
    taxBudget.setQuota(ResourceCategory::Book, {10, Money::of(1500)});
    AcquisitionManager taxAcq(taxCatalog, taxBudget);
    taxAcq.setTaxPolicy(TaxPolicy(12.0, 18.0));  // print 12%, electronic 18%
    std::cout << "3 copies of TB1: pre-tax " << taxAcq.quotePreTax("TB1", 3)
              << ", post-tax " << taxAcq.quote("TB1", 3) << "\n";
    taxAcq.processBatch({{"TB1", 3}, {"TB1", 1}, {"TR1", 5}});
    taxAcq.printReport(std::cout);
    taxBudget.print(std::cout);

    std::cout << "\n=== Q7: Title quota ===\n";
    Catalog titleCatalog;
    for (const char* id : {"L1", "L2", "L3"})
        titleCatalog.emplace<Book>(id, std::string("Library Book ") + id,
                                   std::vector<std::string>{"Some Author"}, "000-0000000000",
                                   "Press", 2020, Money::of(100));
    Budget titleBudget(Money::of(5000));
    titleBudget.setQuota(ResourceCategory::Book, {20, Money::of(3000), 2});  // max 2 titles
    AcquisitionManager titleAcq(titleCatalog, titleBudget);
    titleAcq.processBatch({{"L1", 2}, {"L2", 1}, {"L1", 3}, {"L3", 1}});
    titleAcq.printReport(std::cout);
    titleBudget.print(std::cout);

    std::cout << "\n=== Q8: Cancellation ===\n";
    Catalog cancelCatalog;
    cancelCatalog.emplace<Book>("K1", "Clean Code", std::vector<std::string>{"Robert C. Martin"},
                                "978-0132350884", "Prentice Hall", 2008, Money::of(450));
    Budget cancelBudget(Money::of(5000));
    cancelBudget.setQuota(ResourceCategory::Book, {5, Money::of(2000)});
    AcquisitionManager cancelAcq(cancelCatalog, cancelBudget);
    cancelAcq.setTaxPolicy(TaxPolicy(10.0, 0.0));
    cancelAcq.purchase("K1", 3);
    std::cout << "After buying 3: holdings " << cancelCatalog.holdings("K1") << ", spent "
              << cancelBudget.spent() << "\n";
    cancelAcq.cancel(1);
    std::cout << "After cancelling order #1: holdings " << cancelCatalog.holdings("K1")
              << ", spent " << cancelBudget.spent() << "\n";
    cancelAcq.printReport(std::cout);
    cancelBudget.print(std::cout);


    std::cout << "\n=== Q9: Department budgets ===\n";

    Catalog departmentCatalog;
    departmentCatalog.emplace<Book>(
        "D001", "Introduction to Algorithms",
        std::vector<std::string>{"Thomas H. Cormen"},
        "978-0262046305", "MIT Press", 2022, Money::of(100));

    Budget csBudget(Money::of(500));
    csBudget.setQuota(ResourceCategory::Book, {4, Money::of(300)});

    Budget physicsBudget(Money::of(800));
    physicsBudget.setQuota(ResourceCategory::Book, {6, Money::of(600)});

    // The original budget remains the backward-compatible default department.
    Budget defaultBudget(Money::of(1000));
    AcquisitionManager departmentAcq(departmentCatalog, defaultBudget);

    departmentAcq.addDepartment("Computer Science", csBudget);
    departmentAcq.addDepartment("Physics", physicsBudget);

    // Each request explicitly names the department that pays.
    departmentAcq.processBatch({
        {"D001", 2, "Computer Science"},
        {"D001", 3, "Physics"},
        {"D001", 2, "Computer Science"}  // rejected: CS spend quota exceeded
    });

    departmentAcq.printReport(std::cout);

    std::cout << "\nComputer Science budget:\n";
    csBudget.print(std::cout);

    std::cout << "\nPhysics budget:\n";

    physicsBudget.print(std::cout);

    std::cout << "\n=== Q10: Year-end budget rollover ===\n";

    Budget thisYear(Money::of(10000));
    thisYear.setQuota(ResourceCategory::Book, {5, Money::of(10000)});
    thisYear.commit(ResourceCategory::Book, 2, Money::of(6000));

    std::cout << "This year's budget:\n";
    thisYear.print(std::cout);

    Budget nextYear = thisYear.rollover(50.0);

    std::cout << "\nNext year's budget (50% of unspent amount carried forward):\n";
    nextYear.print(std::cout);


    std::cout << "\n=== Q11: All-or-nothing batch processing ===\n";

    Catalog atomicCatalog;
    atomicCatalog.emplace<Book>(
        "A1", "Atomic Batch Book", std::vector<std::string>{"Author"},
        "111-1111111111", "Press", 2026, Money::of(100));

    Budget atomicBudget(Money::of(1000));
    atomicBudget.setQuota(ResourceCategory::Book, {5, Money::of(250)});

    AcquisitionManager atomicAcq(atomicCatalog, atomicBudget);

    std::cout << "Before batch: spent " << atomicBudget.spent()
              << ", holdings " << atomicCatalog.holdings("A1") << "\n";

    const auto atomicResults = atomicAcq.processBatch({
        {"A1", 1},
        {"A1", 2}
    }, true);

    for (const auto& result : atomicResults) {
        std::cout << (result.approved ? "APPROVED" : "REJECTED")
                  << ": " << result.reason << "\n";
    }

    std::cout << "After rejected batch: spent " << atomicBudget.spent()
              << ", holdings " << atomicCatalog.holdings("A1") << "\n";


    std::cout << "\n=== Q12: Cheapest vendor selection ===\n";

    Catalog vendorCatalog;
    vendorCatalog.emplace<Book>(
        "V1", "Vendor Test Book", std::vector<std::string>{"Author"},
        "ISBN-V1", "Publisher", 2026, Money::of(500));

    Budget vendorBudget(Money::of(2000));
    AcquisitionManager vendorAcq(vendorCatalog, vendorBudget);

    vendorAcq.addVendorOffer("V1", "Vendor A", Money::of(500));
    vendorAcq.addVendorOffer("V1", "Vendor C", Money::of(480));
    vendorAcq.addVendorOffer("V1", "Vendor B", Money::of(450));

    std::cout << "Original resource price: " << Money::of(500) << "\n";
    std::cout << "Cheapest vendor quote: "
              << vendorAcq.quotePreTax("V1", 1) << "\n";

    const auto& vendorRecord = vendorAcq.purchase("V1", 1);
    std::cout << "Selected vendor: " << vendorRecord.vendor << "\n";
    std::cout << "Purchase approved: "
              << (vendorRecord.approved ? "yes" : "no") << "\n";

    vendorAcq.printReport(std::cout);


    std::cout << "\n=== Q13: Catalogue searches ===\n";

    Catalog searchCatalog;
    searchCatalog.emplace<Book>(
        "SB1", "Clean Code", std::vector<std::string>{"Robert C. Martin"},
        "978-0132350884", "Prentice Hall", 2008, Money::of(450));
    searchCatalog.emplace<Journal>(
        "SJ1", "Computing Research", "1234-5678",
        "University Press", 2020, Money::of(500), 12);
    searchCatalog.emplace<Thesis>(
        "ST1", "Graph Algorithms", "A. Student", "IIIT Delhi",
        "PhD", "Prof. S", 2024);

    std::cout << "Search by author (Robert):\n";
    for (const Resource* r : searchCatalog.searchAuthor("Robert"))
        std::cout << "  " << r->summary() << "\n";

    std::cout << "Search by ISBN/ISSN (1234-5678):\n";
    for (const Resource* r : searchCatalog.searchIsbnIssn("1234-5678"))
        std::cout << "  " << r->summary() << "\n";

    std::cout << "Search publication years 2020-2024:\n";
    for (const Resource* r : searchCatalog.searchYearRange(2020, 2024))
        std::cout << "  " << r->summary() << "\n";

    std::cout << "\n=== Q14: Lending ===\n";

    Catalog lendingCatalog;

    lendingCatalog.emplace<Book>(
        "LB1", "Clean Code", std::vector<std::string>{"Robert C. Martin"},
        "978-0132350884", "Prentice Hall", 2008, Money::of(450));

    lendingCatalog.emplace<ElectronicResource>(
        "LR1", "Digital Library", "Publisher", 2026,
        Money::of(500), "https://example.com");

    lendingCatalog.addHoldings("LB1", 2);
    lendingCatalog.addHoldings("LR1", 2);

    lendingCatalog.borrow("LB1");
    std::cout << "Borrowed print copies: "
              << lendingCatalog.borrowedCopies("LB1") << "/"
              << lendingCatalog.holdings("LB1") << "\n";

    lendingCatalog.returnCopy("LB1");
    std::cout << "Borrowed copies after return: "
              << lendingCatalog.borrowedCopies("LB1") << "\n";

    lendingCatalog.openSession("LR1");
    std::cout << "Active electronic sessions: "
              << lendingCatalog.activeSessions("LR1") << "/"
              << lendingCatalog.holdings("LR1") << "\n";

    lendingCatalog.closeSession("LR1");
    std::cout << "Active sessions after closing: "
              << lendingCatalog.activeSessions("LR1") << "\n";

    std::cout << "\n=== Q15: Money currencies ===\n";

    Money rupees = Money::of(100, 0, "INR");
    Money dollars = Money::of(50, 0, "USD");

    std::cout << "Rupees: " << rupees << " " << rupees.currency() << "\n";
    std::cout << "Dollars: " << dollars << " " << dollars.currency() << "\n";

    Money total = Money::of(100, 0, "INR") + Money::of(50, 0, "INR");
    std::cout << "INR total: " << total << " " << total.currency() << "\n";

    try {
        Money invalid = rupees + dollars;
        std::cout << invalid << "\n";
    } catch (const std::invalid_argument& e) {
        std::cout << "Mixed-currency addition rejected: " << e.what() << "\n";
    }

    return 0;
}
