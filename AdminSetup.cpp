
#include <iostream>
#include <string>
#include <vector>
#include <stdexcept>
#include <cstdlib>
#include <termios.h>
#include <unistd.h>

#include <sodium.h>

#include "User.h"
#include "UserRepository.h"
#include "PasswordHasher.h"

using namespace std;

string readHidden(const string& prompt) {
    cout << prompt << flush;

    termios oldSettings;

    if (tcgetattr(STDIN_FILENO, &oldSettings) != 0) {
        throw runtime_error(
            "A terminal is required for hidden input."
        );
    }

    termios newSettings = oldSettings;
    newSettings.c_lflag &= ~ECHO;

    if (tcsetattr(
            STDIN_FILENO,
            TCSANOW,
            &newSettings
        ) != 0) {
        throw runtime_error(
            "Cannot disable terminal echo."
        );
    }

    string value;
    bool success = static_cast<bool>(
        getline(cin, value)
    );

    tcsetattr(
        STDIN_FILENO,
        TCSANOW,
        &oldSettings
    );

    cout << "\n";

    if (!success) {
        throw runtime_error(
            "Could not read input."
        );
    }

    return value;
}

bool validUsername(const string& username) {
    if (username.size() < 3 ||
        username.size() > 20) {
        return false;
    }

    for (char ch : username) {
        if (!((ch >= 'a' && ch <= 'z') ||
              (ch >= 'A' && ch <= 'Z') ||
              (ch >= '0' && ch <= '9') ||
              ch == '_')) {
            return false;
        }
    }

    return true;
}

string generateId() {
    unsigned char bytes[16];
    randombytes_buf(bytes, sizeof(bytes));

    const char* hex = "0123456789abcdef";
    string id;

    for (unsigned char byte : bytes) {
        id += hex[byte >> 4];
        id += hex[byte & 15];
    }

    return id;
}

int main() {
    try {
        PasswordHasher::initialize();

        UserRepository repository;
        vector<User> users = repository.loadUsers();

        for (const User& user : users) {
            if (user.role == UserRole::ADMIN) {
                cout << "An administrator already exists.\n";
                cout << "Setup is not available.\n";
                return 1;
            }
        }

        const char* expectedSecret =
            getenv("SCRS_ADMIN_SETUP_SECRET");

        if (expectedSecret == nullptr ||
            string(expectedSecret).size() < 16) {
            cerr << "Admin setup secret is not configured.\n";
            return 1;
        }

        cout << "\n===== ADMIN ACCOUNT SETUP =====\n";

        string providedSecret = readHidden(
            "Enter setup secret: "
        );

        string expected(expectedSecret);

        if (providedSecret.size() != expected.size() ||
            sodium_memcmp(
                providedSecret.data(),
                expected.data(),
                expected.size()
            ) != 0) {
            cout << "Invalid setup secret.\n";
            return 1;
        }

        string username;

        cout << "Admin username: ";
        if (!getline(cin, username)) {
            throw runtime_error("Input failed.");
        }

        if (!validUsername(username)) {
            cout << "Invalid username.\n";
            return 1;
        }

        for (const User& user : users) {
            if (user.username == username) {
                cout << "Username already exists.\n";
                return 1;
            }
        }

        string password = readHidden(
            "Admin password (12-128 characters): "
        );

        string confirmation = readHidden(
            "Confirm admin password: "
        );

        if (password != confirmation ||
            password.size() < 12 ||
            password.size() > 128) {
            cout << "Invalid password or mismatch.\n";
            return 1;
        }

        User admin;
        admin.id = generateId();

        bool duplicateId;
        do {
            duplicateId = false;

            for (const User& user : users) {
                if (user.id == admin.id) {
                    duplicateId = true;
                    admin.id = generateId();
                    break;
                }
            }
        } while (duplicateId);

        admin.username = username;
        admin.passwordHash =
            PasswordHasher::hashPassword(password);

        admin.role = UserRole::ADMIN;
        admin.status = AccountStatus::ACTIVE;

        users.push_back(admin);
        repository.saveUsers(users);

        cout << "\nAdministrator created successfully!\n";
        cout << "You can now log in using the main app.\n";

        return 0;

    } catch (const exception& error) {
        cerr << "Setup error: "
             << error.what() << "\n";
        return 1;
    }
}
