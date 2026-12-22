#ifndef FAVORITESMANAGER_H
#define FAVORITESMANAGER_H

#include <string>
#include <utility>
#include <vector>

class FavoritesManager {
private:
    // (userId, cropId)
    std::vector<std::pair<std::string, int>> items;
    std::string filePath;

    void load();
    void save() const;

public:
    explicit FavoritesManager(
        const std::string& path = "favorites.dat"
    );

    // False if it was already saved or the limit is reached.
    bool add(const std::string& userId, int cropId);

    // False if it was not in the list.
    bool remove(const std::string& userId, int cropId);

    bool isFavorite(
        const std::string& userId,
        int cropId
    ) const;

    std::vector<int> getForUser(
        const std::string& userId
    ) const;

    // Used when an admin deletes a crop.
    void removeCrop(int cropId);
};

#endif
