
#ifndef PASSWORDHASHER_H
#define PASSWORDHASHER_H

#include <string>

class PasswordHasher {
public:
    // Initialize the password security library.
    static void initialize();

    // Convert a password into a secure Argon2id hash.
    static std::string hashPassword(
        const std::string& password
    );

    // Verify a password against its stored hash.
    static bool verifyPassword(
        const std::string& password,
        const std::string& storedHash
    );
};

#endif
