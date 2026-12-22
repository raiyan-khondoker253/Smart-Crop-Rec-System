// Phase 6-7: Crop Market Price Information and Agricultural Marketplace.
#ifndef SCRS_MARKET_H
#define SCRS_MARKET_H

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "../core/Core.h"

namespace scrs {

// ====================================================================== prices
enum class PriceFreshness { Live, RecentlyUpdated, ManuallyUpdated, Outdated };

struct PriceRecord {
    std::string id, crop, market, district, unit, priceType, source, entryType, enteredBy, time;
    double priceMin = 0, priceMax = 0;  // BDT per unit
    Date date;
    double avgPerKg() const;            // NaN-safe: returns -1 if unit has no kg equivalent
};

struct ImportReport {
    int accepted = 0, rejected = 0, duplicates = 0;
    std::vector<std::string> errors;  // "line N: reason"
};

// Future API integration point. No provider is enabled by default because no
// legally accessible, documented live price API is configured.
class PriceProvider {
public:
    virtual ~PriceProvider() = default;
    virtual std::string name() const = 0;
    virtual bool fetch(std::vector<PriceRecord>& out, std::string& error) = 0;
};

class UnconfiguredApiProvider : public PriceProvider {
public:
    std::string name() const override { return "Live market price API (not configured)"; }
    bool fetch(std::vector<PriceRecord>&, std::string& error) override;
};

class MarketPriceService {
public:
    static constexpr int RECENT_DAYS = 7;
    static constexpr int OUTDATED_DAYS = 14;

    explicit MarketPriceService(std::string path = "data/app/market_prices.json");
    void load();

    bool add(PriceRecord r, std::string& error);             // validates and saves
    ImportReport importCsv(const std::string& path, const std::string& enteredBy);
    ImportReport importJson(const std::string& path, const std::string& enteredBy);
    bool exportCsv(const std::string& path, std::string& error) const;
    ImportReport syncFrom(PriceProvider& provider);

    std::vector<PriceRecord> search(const std::string& crop) const;          // newest first
    std::vector<PriceRecord> latestPerMarket(const std::string& crop) const;  // one per market
    std::vector<PriceRecord> history(const std::string& crop, const std::string& market) const;  // oldest first
    std::vector<std::string> crops() const;
    std::optional<double> latestAveragePerKg(const std::string& crop, int maxAgeDays) const;

    static PriceFreshness freshness(const PriceRecord& r, const Date& today);
    static std::string freshnessLabel(PriceFreshness f);
    static bool validate(const PriceRecord& r, std::string& error);
    const std::vector<PriceRecord>& all() const { return records_; }

private:
    std::string path_;
    std::vector<PriceRecord> records_;
    void save() const;
    bool isDuplicate(const PriceRecord& r) const;
    ImportReport ingest(std::vector<std::pair<int, PriceRecord>> rows);
};

// ====================================================================== marketplace
enum class Role { User, Admin };

struct SellerProfile {
    std::string userId, displayName, district, phone;
    bool ageConfirmed = false;   // buyer confirmed 18+ (or guardian consent)
};

struct Listing {
    std::string id, sellerId, title, category, description, unit, district, harvestInfo, status;
    std::vector<std::string> images;  // file paths or URLs supplied by the seller
    double priceBdt = 0, quantity = 0;
    std::string createdAt, updatedAt;
    // Seller confirms fertilizer/seed is a registered product in original packaging.
    bool complianceConfirmed = false;
};

struct OrderEvent { std::string at, by, status, note; };

struct Order {
    std::string id, listingId, buyerId, sellerId, status, paymentMethod, note, createdAt;
    double quantity = 0, unitPrice = 0, total = 0;
    bool stockReserved = false;
    std::vector<OrderEvent> history;
};

class Marketplace {
public:
    static const std::vector<std::string>& categories();
    static const std::vector<std::string>& units();
    // Returns a reason if the text names a restricted/hazardous product.
    static std::optional<std::string> restrictedReason(const std::string& text);

    explicit Marketplace(std::string path = "data/app/marketplace.json");
    void load();

    // Profiles
    SellerProfile profile(const std::string& userId) const;
    bool saveProfile(const SellerProfile& p, std::string& error);

    // Listings (owner-checked)
    bool createListing(const std::string& userId, Listing l, std::string& error, std::string* newId = nullptr);
    bool updateListing(const std::string& userId, Role role, const std::string& listingId, const Listing& changes,
                       std::string& error);
    bool removeListing(const std::string& userId, Role role, const std::string& listingId, std::string& error);
    std::vector<Listing> browse(const std::string& keyword, const std::string& category, const std::string& district,
                                std::optional<double> maxPrice) const;  // active only, excludes nothing else
    std::vector<Listing> listingsOf(const std::string& sellerId) const;
    const Listing* listing(const std::string& id) const;

    // Orders
    bool placeOrder(const std::string& buyerId, const std::string& listingId, double quantity,
                    const std::string& note, std::string& error, std::string* newId = nullptr);
    bool updateOrderStatus(const std::string& userId, Role role, const std::string& orderId,
                           const std::string& newStatus, std::string& error);
    std::vector<Order> ordersAsBuyer(const std::string& userId) const;
    std::vector<Order> ordersAsSeller(const std::string& userId) const;
    const Order* order(const std::string& id) const;
    // Seller contact is shared only with a buyer who has an order on that listing.
    std::optional<SellerProfile> sellerContactFor(const std::string& viewerId, const std::string& listingId) const;
    std::vector<Order> allOrders() const { return orders_; }
    std::vector<Listing> allListings() const { return listings_; }

private:
    std::string path_;
    std::vector<Listing> listings_;
    std::vector<Order> orders_;
    std::map<std::string, SellerProfile> profiles_;
    void save() const;
    Listing* findListing(const std::string& id);
    bool validateListing(const Listing& l, std::string& error) const;
};

std::string nowStamp();  // "YYYY-MM-DD HH:MM"

} // namespace scrs

#endif
