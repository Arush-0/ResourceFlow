\# Assignment 2 Answers



\## Questions attempted

\- Q1: Journal



\## Q1 - Journal



Journal publicly inherits from Resource and represents a print

journal subscription.



It stores ISSN, issues per year, and subscription years.

Subscription years default to 1. Values below 1 throw

std::invalid\_argument.



The unit price is the annual subscription price for one copy.

Cost is calculated as unitPrice \* copies \* subscriptionYears.

Issues per year do not multiply the annual subscription price.



Journal has its own ResourceCategory and is registered in

categoryName() and kAllCategories.



Tests cover default and multi-year pricing, invalid inputs,

polymorphism, printed fields, quotas, and unchanged state after

rejected purchases. The demo shows a purchase and quota rejection.


## Q2 – EBook (attempted)
- `EBook` derives from `ElectronicResource`; fields: authors, ISBN, `FileFormat`
  (PDF/EPUB/HTML) and `drmProtected`. It does not override `costFor`, so pricing is
  inherited unchanged (platformFee + unitPrice × seats).
- New `ResourceCategory::EBook` (added to `categoryName()` and `kAllCategories`) lets
  e-books have a quota separate from other electronic resources.
- `printDetails()` calls `ElectronicResource::printDetails()` first, then prints the
  new fields.
- **Written answer:** Book and EBook now duplicate the authors/ISBN data members,
  their accessors and the code that prints them (both call `joinAuthors()`). This can
  be avoided by moving the shared bibliographic data and printing into a small class
  (e.g. `BookInfo`) that both hold as a member (composition). Inheriting EBook from
  both Book and ElectronicResource would create a diamond (two `Resource`
  sub-objects) and need virtual inheritance, so composition is the simpler fix.
