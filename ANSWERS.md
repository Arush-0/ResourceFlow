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

