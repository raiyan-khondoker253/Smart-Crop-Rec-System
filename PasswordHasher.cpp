
#include "PasswordHasher.h"

#include <sodium.h>
#include <stdexcept>
#include <vector>

void PasswordHasher::initialize() {
    if (sodium_init() < 0) {
        throw std::runtime_error(
            "Failed to initialize libsodium."
        );
    }
}

std::string PasswordHasher::hashPassword(
    const std::string& password
) {
    std::vector<char> hashedPassword(
        crypto_pwhash_STRBYTES
    );

    if (crypto_pwhash_str_alg(
            hashedPassword.data(),
            password.data(),
            password.size(),
            crypto_pwhash_OPSLIMIT_INTERACTIVE,
            crypto_pwhash_MEMLIMIT_INTERACTIVE,
            crypto_pwhash_ALG_ARGON2ID13
        ) != 0) {
        throw std::runtime_error(
            "Password hashing failed."
        );
    }

    return std::string(hashedPassword.data());
}

bool PasswordHasher::verifyPassword(
    const std::string& password,
    const std::string& storedHash
) {
    return crypto_pwhash_str_verify(
        storedHash.c_str(),
        password.data(),
        password.size()
    ) == 0;
}
