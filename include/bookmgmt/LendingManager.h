#pragma once

#include <string>

namespace bookmgmt {

class Catalog;

class LendingManager {
public:
    explicit LendingManager(Catalog& catalog);

    void borrow(const std::string& id);
    void returnCopy(const std::string& id);
    void openSession(const std::string& id);
    void closeSession(const std::string& id);

    int borrowedCopies(const std::string& id) const;
    int activeSessions(const std::string& id) const;

private:
    Catalog& catalog_;
};

}  // namespace bookmgmt
