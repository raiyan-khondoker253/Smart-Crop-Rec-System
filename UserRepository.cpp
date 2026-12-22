
#include "UserRepository.h"

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

const std::string MAGIC = "SCRS_USERS_V1";
const std::uint32_t MAX_USERS = 10000;

void writeNumber(
    std::ostream& out,
    std::uint32_t value
) {
    for (int i = 0; i < 4; ++i) {
        out.put(static_cast<char>(
            (value >> (i * 8)) & 0xFF
        ));
    }

    if (!out) {
        throw std::runtime_error("Write failed.");
    }
}

std::uint32_t readNumber(std::istream& in) {
    std::uint32_t value = 0;

    for (int i = 0; i < 4; ++i) {
        int byte = in.get();

        if (byte == EOF) {
            throw std::runtime_error(
                "Unexpected end of account file."
            );
        }

        value |= static_cast<std::uint32_t>(
            static_cast<unsigned char>(byte)
        ) << (i * 8);
    }

    return value;
}

void writeString(
    std::ostream& out,
    const std::string& value
) {
    if (value.size() > 1024) {
        throw std::runtime_error(
            "Account field too large."
        );
    }

    writeNumber(
        out,
        static_cast<std::uint32_t>(value.size())
    );

    out.write(
        value.data(),
        static_cast<std::streamsize>(value.size())
    );

    if (!out) {
        throw std::runtime_error("Write failed.");
    }
}

std::string readString(std::istream& in) {
    std::uint32_t size = readNumber(in);

    if (size > 1024) {
        throw std::runtime_error(
            "Invalid account field size."
        );
    }

    std::string result(size, '\0');

    if (size > 0) {
        in.read(&result[0], size);
    }

    if (!in) {
        throw std::runtime_error(
            "Invalid account record."
        );
    }

    return result;
}

bool validUsername(const std::string& username) {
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

void validateUsers(const std::vector<User>& users) {
    if (users.size() > MAX_USERS) {
        throw std::runtime_error(
            "Too many account records."
        );
    }

    std::set<std::string> usernames;
    std::set<std::string> ids;

    for (const User& user : users) {
        if (user.id.size() != 32 ||
            !validUsername(user.username) ||
            user.passwordHash.compare(
                0, 10, "$argon2id$"
            ) != 0) {
            throw std::runtime_error(
                "Invalid account data."
            );
        }

        for (char ch : user.id) {
            if (!((ch >= '0' && ch <= '9') ||
                  (ch >= 'a' && ch <= 'f'))) {
                throw std::runtime_error(
                    "Invalid account ID."
                );
            }
        }

        if (!usernames.insert(user.username).second ||
            !ids.insert(user.id).second) {
            throw std::runtime_error(
                "Duplicate account record."
            );
        }

        if (user.role != UserRole::USER &&
            user.role != UserRole::ADMIN) {
            throw std::runtime_error(
                "Invalid account role."
            );
        }

        if (user.status != AccountStatus::ACTIVE &&
            user.status != AccountStatus::DISABLED) {
            throw std::runtime_error(
                "Invalid account status."
            );
        }
    }
}

void writeAll(int fd, const std::string& data) {
    std::size_t offset = 0;

    while (offset < data.size()) {
        ssize_t count = ::write(
            fd,
            data.data() + offset,
            data.size() - offset
        );

        if (count < 0 && errno == EINTR) {
            continue;
        }

        if (count <= 0) {
            throw std::runtime_error(
                "Failed to write account file."
            );
        }

        offset += static_cast<std::size_t>(count);
    }
}

} // namespace

UserRepository::UserRepository(
    const std::string& path
) : filePath(path) {}

std::vector<User> UserRepository::loadUsers() const {
    struct stat fileInfo;

    if (::lstat(filePath.c_str(), &fileInfo) != 0) {
        if (errno == ENOENT) {
            return {};
        }

        throw std::runtime_error(
            "Cannot access account file."
        );
    }

    if (!S_ISREG(fileInfo.st_mode)) {
        throw std::runtime_error(
            "Account path is not a regular file."
        );
    }

    if ((fileInfo.st_mode & 0077) != 0) {
        throw std::runtime_error(
            "Account file permissions are too open."
        );
    }

    std::ifstream in(filePath, std::ios::binary);

    if (!in) {
        throw std::runtime_error(
            "Cannot open account file."
        );
    }

    if (readString(in) != MAGIC) {
        throw std::runtime_error(
            "Unsupported account file format."
        );
    }

    std::uint32_t count = readNumber(in);

    if (count > MAX_USERS) {
        throw std::runtime_error(
            "Too many account records."
        );
    }

    std::vector<User> users;
    users.reserve(count);

    for (std::uint32_t i = 0; i < count; ++i) {
        User user;

        user.id = readString(in);
        user.username = readString(in);
        user.passwordHash = readString(in);

        std::uint32_t role = readNumber(in);
        std::uint32_t status = readNumber(in);

        if (role > 1 || status > 1) {
            throw std::runtime_error(
                "Invalid account role or status."
            );
        }

        user.role = role == 1
            ? UserRole::ADMIN
            : UserRole::USER;

        user.status = status == 1
            ? AccountStatus::DISABLED
            : AccountStatus::ACTIVE;

        users.push_back(user);
    }

    if (in.peek() != EOF) {
        throw std::runtime_error(
            "Unexpected trailing account data."
        );
    }

    validateUsers(users);

    return users;
}

void UserRepository::saveUsers(
    const std::vector<User>& users
) const {
    validateUsers(users);

    std::ostringstream out(std::ios::out |
                           std::ios::binary);

    writeString(out, MAGIC);

    writeNumber(
        out,
        static_cast<std::uint32_t>(users.size())
    );

    for (const User& user : users) {
        writeString(out, user.id);
        writeString(out, user.username);
        writeString(out, user.passwordHash);

        writeNumber(
            out,
            user.role == UserRole::ADMIN ? 1 : 0
        );

        writeNumber(
            out,
            user.status == AccountStatus::DISABLED
                ? 1 : 0
        );
    }

    const std::string data = out.str();

    std::string tempTemplate =
        filePath + ".tmp.XXXXXX";

    std::vector<char> tempName(
        tempTemplate.begin(),
        tempTemplate.end()
    );

    tempName.push_back('\0');

    int fd = ::mkstemp(tempName.data());

    if (fd < 0) {
        throw std::runtime_error(
            "Cannot create temporary account file."
        );
    }

    const std::string tempPath(tempName.data());

    try {
        // Owner-only file permissions.
        if (::fchmod(fd, 0600) != 0) {
            throw std::runtime_error(
                "Cannot secure account file."
            );
        }

        writeAll(fd, data);

        if (::fsync(fd) != 0) {
            throw std::runtime_error(
                "Cannot synchronize account file."
            );
        }

        if (::close(fd) != 0) {
            fd = -1;
            throw std::runtime_error(
                "Cannot close account file."
            );
        }

        fd = -1;

        if (::rename(
                tempPath.c_str(),
                filePath.c_str()
            ) != 0) {
            throw std::runtime_error(
                "Cannot replace account file."
            );
        }

        // Synchronize the containing directory.
        std::string directory = ".";
        std::size_t slash = filePath.find_last_of('/');

        if (slash != std::string::npos) {
            directory = slash == 0
                ? "/"
                : filePath.substr(0, slash);
        }

        int dirFd = ::open(
            directory.c_str(),
            O_RDONLY
        );

        if (dirFd >= 0) {
            ::fsync(dirFd);
            ::close(dirFd);
        }

    } catch (...) {
        if (fd >= 0) {
            ::close(fd);
        }

        ::unlink(tempPath.c_str());
        throw;
    }
}
