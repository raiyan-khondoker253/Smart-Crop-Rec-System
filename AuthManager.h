
#ifndef AUTHMANAGER_H
#define AUTHMANAGER_H

#include <string>
#include <vector>
#include "User.h"
#include "UserRepository.h"

class AuthManager {
private:
    std::vector<User> users;
    UserRepository repository;
    int currentUserIndex = -1;

    bool usernameExists(
        const std::string& username
    ) const;

public:
    AuthManager();

    bool isValidUsername(
        const std::string& username
    ) const;

    bool signUp(
        const std::string& username,
        const std::string& password
    );

    bool login(
        const std::string& username,
        const std::string& password
    );

    // Verifies the current password first, then saves the
    // new one. Returns false if anything is invalid.
    bool changePassword(
        const std::string& oldPassword,
        const std::string& newPassword
    );

    void logout();

    bool isLoggedIn() const;

    bool isAdmin() const;

    const User* getCurrentUser() const;
};

#endif
