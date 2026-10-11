#include "bookmgmt/LendingManager.h"
#include "bookmgmt/Catalog.h"

namespace bookmgmt {

LendingManager::LendingManager(Catalog& catalog)
    : catalog_(catalog) {}

void LendingManager::borrow(const std::string& id) {
    catalog_.borrow(id);
}

void LendingManager::returnCopy(const std::string& id) {
    catalog_.returnCopy(id);
}

void LendingManager::openSession(const std::string& id) {
    catalog_.openSession(id);
}

void LendingManager::closeSession(const std::string& id) {
    catalog_.closeSession(id);
}

int LendingManager::borrowedCopies(const std::string& id) const {
    return catalog_.borrowedCopies(id);
}

int LendingManager::activeSessions(const std::string& id) const {
    return catalog_.activeSessions(id);
}

}  // namespace bookmgmt
