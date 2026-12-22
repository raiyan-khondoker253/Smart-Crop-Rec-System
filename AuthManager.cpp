
#include "AuthManager.h"
#include "PasswordHasher.h"

#include <sodium.h>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::string generateUserId() {
    unsigned char bytes[16];
    randombytes_buf(bytes, sizeof(bytes));

    const char* hex = "0123456789abcdef";
    std::string id;
    id.reserve(32);

    for (unsigned char byte : bytes) {
        id += hex[byte >> 4];
        id += hex[byte & 0x0F];
    }

    return id;
}

} // namespace

AuthManager::AuthManager() {
    PasswordHasher::initialize();
    users = repository.loadUsers();
}

bool AuthManager::isValidUsername(
    const std::string& username
) const {
    if (username.length() < 3 ||
        username.length() > 20) {
        return false;
    }

    for (char ch : username) {
        bool valid =
            (ch >= 'a' && ch <= 'z') ||
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '_';

        if (!valid) {
            return false;
        }
    }

    return true;
}

bool AuthManager::usernameExists(
    const std::string& username
) const {
    for (const User& user : users) {
        if (user.username == username) {
            return true;
        }
    }

    return false;
}

bool AuthManager::signUp(
    const std::string& username,
    const std::string& password
) {
    if (!isValidUsername(username)) {
        return false;
    }

    if (usernameExists(username)) {
        return false;
    }

    if (password.length() < 12 ||
        password.length() > 128) {
        return false;
    }

    User newUser;
    newUser.id = generateUserId();

    // Extremely unlikely, but avoid duplicate IDs.
    bool duplicateId;
    do {
        duplicateId = false;

        for (const User& user : users) {
            if (user.id == newUser.id) {
                duplicateId = true;
                newUser.id = generateUserId();
                break;
            }
        }
    } while (duplicateId);

    newUser.username = username;
    newUser.passwordHash =
        PasswordHasher::hashPassword(password);

    newUser.role = UserRole::USER;
    newUser.status = AccountStatus::ACTIVE;

    // Save first. Do not update memory if saving fails.
    std::vector<User> updatedUsers = users;
    updatedUsers.push_back(newUser);

    repository.saveUsers(updatedUsers);

    users.swap(updatedUsers);

    return true;
}

bool AuthManager::login(
    const std::string& username,
    const std::string& password
) {
    currentUserIndex = -1;

    for (std::size_t i = 0; i < users.size(); ++i) {
        const User& user = users[i];

        if (user.username != username) {
            continue;
        }

        if (user.status != AccountStatus::ACTIVE) {
            return false;
        }

        if (!PasswordHasher::verifyPassword(
                password,
                user.passwordHash
            )) {
            return false;
        }

        currentUserIndex = static_cast<int>(i);
        return true;
    }

    return false;
}

bool AuthManager::changePassword(
    const std::string& oldPassword,
    const std::string& newPassword
) {
    if (!isLoggedIn()) {
        return false;
    }

    if (newPassword.length() < 12 ||
        newPassword.length() > 128 ||
        newPassword == oldPassword) {
        return false;
    }

    if (!PasswordHasher::verifyPassword(
            oldPassword,
            users[currentUserIndex].passwordHash
        )) {
        return false;
    }

    // Save first. Do not update memory if saving fails.
    std::vector<User> updatedUsers = users;
    updatedUsers[currentUserIndex].passwordHash =
        PasswordHasher::hashPassword(newPassword);

    repository.saveUsers(updatedUsers);

    users.swap(updatedUsers);

    return true;
}

void AuthManager::logout() {
    currentUserIndex = -1;
}

bool AuthManager::isLoggedIn() const {
    return currentUserIndex >= 0 &&
           static_cast<std::size_t>(
               currentUserIndex
           ) < users.size();
}

bool AuthManager::isAdmin() const {
    return isLoggedIn() &&
           users[currentUserIndex].role ==
               UserRole::ADMIN;
}

const User* AuthManager::getCurrentUser() const {
    if (!isLoggedIn()) {
        return nullptr;
    }

    return &users[currentUserIndex];
}
