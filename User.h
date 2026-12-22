
#ifndef USER_H
#define USER_H

#include <string>

enum class UserRole {
    USER,
    ADMIN
};

enum class AccountStatus {
    ACTIVE,
    DISABLED
};

struct User {
    std::string id;
    std::string username;
    std::string passwordHash;

    UserRole role = UserRole::USER;
    AccountStatus status = AccountStatus::ACTIVE;
};

#endif
