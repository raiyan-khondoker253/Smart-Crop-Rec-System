
#ifndef USERREPOSITORY_H
#define USERREPOSITORY_H

#include "User.h"
#include <string>
#include <vector>

class UserRepository {
private:
    std::string filePath;

public:
    explicit UserRepository(
        const std::string& path = "users.dat"
    );

    std::vector<User> loadUsers() const;

    void saveUsers(
        const std::vector<User>& users
    ) const;
};

#endif
