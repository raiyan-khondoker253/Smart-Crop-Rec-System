#include "Market.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>
#include <sstream>

namespace scrs {

std::string nowStamp() {
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &local);
    return buf;
}

// ====================================================================== prices
double PriceRecord::avgPerKg() const {
    auto kg = unitToKg(unit);
    if (!kg || *kg <= 0) return -1;
    return ((priceMin + priceMax) / 2.0) / *kg;
}

bool UnconfiguredApiProvider::fetch(std::vector<PriceRecord>&, std::string& error) {
    error = "No live price API is configured. Import dated prices from the Department of Agricultural "
            "Marketing (DAM, dam.gov.bd) market reports as CSV/JSON, or implement a PriceProvider for a "
            "documented, legally accessible API.";
    return false;
}

MarketPriceService::MarketPriceService(std::string path) : path_(std::move(path)) {}

namespace {
json priceToJson(const PriceRecord& r) {
    return {{"id", r.id}, {"crop", r.crop}, {"market", r.market}, {"district", r.district},
            {"price_min", r.priceMin}, {"price_max", r.priceMax}, {"unit", r.unit}, {"price_type", r.priceType},
            {"date", r.date.iso()}, {"time", r.time}, {"source", r.source}, {"entry_type", r.entryType},
            {"entered_by", r.enteredBy}};
}

std::optional<PriceRecord> priceFromJson(const json& j, std::string& error) {
    try {
        PriceRecord r;
        r.id = j.value("id", "");
        r.crop = text::trim(j.at("crop").get<std::string>());
        r.market = text::trim(j.at("market").get<std::string>());
        r.district = text::trim(j.value("district", ""));
        r.priceMin = j.at("price_min").get<double>();
        r.priceMax = j.value("price_max", r.priceMin);
        r.unit = text::lower(text::trim(j.value("unit", "kg")));
        r.priceType = text::lower(text::trim(j.value("price_type", "retail")));
        auto d = Date::parse(j.at("date").get<std::string>());
        if (!d) { error = "invalid date"; return std::nullopt; }
        r.date = *d;
        r.time = j.value("time", "");
        r.source = text::trim(j.value("source", ""));
        r.entryType = text::lower(j.value("entry_type", "import"));
        r.enteredBy = j.value("entered_by", "");
        return r;
    } catch (const std::exception& e) {
        error = std::string("missing or invalid field (") + e.what() + ")";
        return std::nullopt;
    }
}

std::vector<std::string> splitCsvLine(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    bool quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (quoted) {
            if (c == '"' && i + 1 < line.size() && line[i + 1] == '"') { cur += '"'; ++i; }
            else if (c == '"') quoted = false;
            else cur += c;
        } else if (c == '"') quoted = true;
        else if (c == ',') { out.push_back(text::trim(cur)); cur.clear(); }
        else if (c != '\r') cur += c;
    }
    out.push_back(text::trim(cur));
    return out;
}

std::string csvEscape(const std::string& s) {
    std::string v = s;
    // Neutralise spreadsheet formula injection.
    if (!v.empty() && (v[0] == '=' || v[0] == '+' || v[0] == '-' || v[0] == '@')) v = "'" + v;
    if (v.find_first_of(",\"\n") == std::string::npos) return v;
    std::string r = "\"";
    for (char c : v) { if (c == '"') r += '"'; r += c; }
    return r + "\"";
}
} // namespace

void MarketPriceService::load() {
    records_.clear();
    json doc = JsonStore::load(path_, json::array());
    if (!doc.is_array()) throw std::runtime_error("market_prices.json must be an array");
    for (const auto& j : doc) {
        std::string err;
        auto r = priceFromJson(j, err);
        if (r && validate(*r, err)) records_.push_back(*r);
        else Log::error("MarketPriceService", "Skipped invalid stored price: " + err);
    }
}

void MarketPriceService::save() const {
    json doc = json::array();
    for (const auto& r : records_) doc.push_back(priceToJson(r));
    JsonStore::save(path_, doc, false);
}

bool MarketPriceService::validate(const PriceRecord& r, std::string& error) {
    static const std::set<std::string> units = {"kg", "maund", "quintal", "tonne", "piece", "hali", "dozen"};
    static const std::set<std::string> types = {"retail", "wholesale", "farmgate"};
    static const std::set<std::string> entries = {"api", "import", "manual"};
    if (r.crop.empty() || !text::isSafeLine(r.crop, 60)) { error = "crop name missing or invalid"; return false; }
    if (r.market.empty() || !text::isSafeLine(r.market, 80)) { error = "market name missing or invalid"; return false; }
    if (!text::isSafeLine(r.district, 60) || !text::isSafeLine(r.source, 200)) { error = "text too long"; return false; }
    if (!(r.priceMin > 0) || !(r.priceMax > 0) || r.priceMin > r.priceMax || r.priceMax > 1000000) {
        error = "prices must be positive BDT values with min <= max"; return false;
    }
    if (!units.count(r.unit)) { error = "unit must be one of kg, maund, quintal, tonne, piece, hali, dozen"; return false; }
    if (!types.count(r.priceType)) { error = "price_type must be retail, wholesale or farmgate"; return false; }
    if (!entries.count(r.entryType)) { error = "entry_type must be api, import or manual"; return false; }
    if (Date::today() < r.date) { error = "date is in the future"; return false; }
    if (r.source.empty()) { error = "source is required (never record a price without its source)"; return false; }
    return true;
}

bool MarketPriceService::isDuplicate(const PriceRecord& r) const {
    for (const auto& x : records_)
        if (text::equalsCI(x.crop, r.crop) && text::equalsCI(x.market, r.market) && x.date == r.date &&
            x.priceType == r.priceType && x.unit == r.unit)
            return true;
    return false;
}

bool MarketPriceService::add(PriceRecord r, std::string& error) {
    if (r.id.empty()) r.id = text::generateId("PRC");
    if (!validate(r, error)) return false;
    if (isDuplicate(r)) { error = "a price for this crop, market, date, unit and type already exists"; return false; }
    records_.push_back(r);
    save();
    return true;
}

ImportReport MarketPriceService::ingest(std::vector<std::pair<int, PriceRecord>> rows) {
    ImportReport rep;
    for (auto& [line, r] : rows) {
        std::string err;
        if (r.id.empty()) r.id = text::generateId("PRC");
        if (!validate(r, err)) { rep.rejected++; rep.errors.push_back("row " + std::to_string(line) + ": " + err); continue; }
        if (isDuplicate(r)) { rep.duplicates++; continue; }
        records_.push_back(r);
        rep.accepted++;
    }
    if (rep.accepted > 0) save();
    return rep;
}

ImportReport MarketPriceService::importCsv(const std::string& path, const std::string& enteredBy) {
    ImportReport rep;
    std::ifstream in(path);
    if (!in) { rep.errors.push_back("Cannot open " + path); return rep; }
    std::string line;
    if (!std::getline(in, line)) { rep.errors.push_back("Empty file"); return rep; }
    auto header = splitCsvLine(line);
    std::map<std::string, std::size_t> col;
    for (std::size_t i = 0; i < header.size(); ++i) col[text::lower(header[i])] = i;
    for (const char* req : {"crop", "market", "price_min", "unit", "date", "source"})
        if (!col.count(req)) { rep.errors.push_back(std::string("Missing column: ") + req); return rep; }

    std::vector<std::pair<int, PriceRecord>> rows;
    int n = 1;
    while (std::getline(in, line)) {
        ++n;
        if (text::trim(line).empty()) continue;
        auto f = splitCsvLine(line);
        auto get = [&](const std::string& k) { return col.count(k) && col[k] < f.size() ? f[col[k]] : std::string(); };
        json j;
        try {
            j["crop"] = get("crop");
            j["market"] = get("market");
            j["district"] = get("district");
            j["price_min"] = std::stod(get("price_min"));
            j["price_max"] = get("price_max").empty() ? j["price_min"].get<double>() : std::stod(get("price_max"));
            j["unit"] = get("unit");
            j["price_type"] = get("price_type").empty() ? "retail" : get("price_type");
            j["date"] = get("date");
            j["time"] = get("time");
            j["source"] = get("source");
            j["entry_type"] = "import";
            j["entered_by"] = enteredBy;
        } catch (const std::exception&) {
            rep.rejected++;
            rep.errors.push_back("row " + std::to_string(n) + ": price is not a number");
            continue;
        }
        std::string err;
        auto r = priceFromJson(j, err);
        if (!r) { rep.rejected++; rep.errors.push_back("row " + std::to_string(n) + ": " + err); continue; }
        rows.push_back({n, *r});
    }
    ImportReport r2 = ingest(rows);
    r2.rejected += rep.rejected;
    r2.errors.insert(r2.errors.begin(), rep.errors.begin(), rep.errors.end());
    return r2;
}

ImportReport MarketPriceService::importJson(const std::string& path, const std::string& enteredBy) {
    ImportReport rep;
    json doc;
    try {
        std::ifstream in(path);
        if (!in) { rep.errors.push_back("Cannot open " + path); return rep; }
        in >> doc;
    } catch (const std::exception& e) {
        rep.errors.push_back(std::string("Invalid JSON: ") + e.what());
        return rep;
    }
    if (!doc.is_array()) { rep.errors.push_back("JSON must be an array of price objects"); return rep; }
    std::vector<std::pair<int, PriceRecord>> rows;
    int n = 0;
    for (auto j : doc) {
        ++n;
        std::string err;
        if (!j.is_object()) { rep.rejected++; rep.errors.push_back("item " + std::to_string(n) + ": not an object"); continue; }
        j["entry_type"] = "import";
        j["entered_by"] = enteredBy;
        j.erase("id");
        auto r = priceFromJson(j, err);
        if (!r) { rep.rejected++; rep.errors.push_back("item " + std::to_string(n) + ": " + err); continue; }
        rows.push_back({n, *r});
    }
    ImportReport r2 = ingest(rows);
    r2.rejected += rep.rejected;
    r2.errors.insert(r2.errors.begin(), rep.errors.begin(), rep.errors.end());
    return r2;
}

bool MarketPriceService::exportCsv(const std::string& path, std::string& error) const {
    std::ofstream out(path, std::ios::trunc);
    if (!out) { error = "Cannot write " + path; return false; }
    out << "crop,market,district,price_min,price_max,unit,price_type,date,time,source,entry_type\n";
    for (const auto& r : records_)
        out << csvEscape(r.crop) << ',' << csvEscape(r.market) << ',' << csvEscape(r.district) << ','
            << r.priceMin << ',' << r.priceMax << ',' << r.unit << ',' << r.priceType << ',' << r.date.iso() << ','
            << csvEscape(r.time) << ',' << csvEscape(r.source) << ',' << r.entryType << "\n";
    return static_cast<bool>(out);
}

ImportReport MarketPriceService::syncFrom(PriceProvider& provider) {
    ImportReport rep;
    std::vector<PriceRecord> fetched;
    std::string err;
    if (!provider.fetch(fetched, err)) { rep.errors.push_back(err); return rep; }
    std::vector<std::pair<int, PriceRecord>> rows;
    int n = 0;
    for (auto& r : fetched) { r.entryType = "api"; rows.push_back({++n, r}); }
    return ingest(rows);
}

std::vector<PriceRecord> MarketPriceService::search(const std::string& crop) const {
    std::vector<PriceRecord> out;
    for (const auto& r : records_) if (text::containsCI(r.crop, crop)) out.push_back(r);
    std::sort(out.begin(), out.end(), [](const PriceRecord& a, const PriceRecord& b) { return b.date < a.date; });
    return out;
}

std::vector<PriceRecord> MarketPriceService::latestPerMarket(const std::string& crop) const {
    std::map<std::string, PriceRecord> best;
    for (const auto& r : records_) {
        if (!text::equalsCI(r.crop, crop)) continue;
        const std::string key = text::lower(r.market) + "|" + r.priceType;
        if (!best.count(key) || best[key].date < r.date) best[key] = r;
    }
    std::vector<PriceRecord> out;
    for (auto& [k, v] : best) out.push_back(v);
    return out;
}

std::vector<PriceRecord> MarketPriceService::history(const std::string& crop, const std::string& market) const {
    std::vector<PriceRecord> out;
    for (const auto& r : records_)
        if (text::equalsCI(r.crop, crop) && (market.empty() || text::equalsCI(r.market, market))) out.push_back(r);
    std::sort(out.begin(), out.end(), [](const PriceRecord& a, const PriceRecord& b) { return a.date < b.date; });
    return out;
}

std::vector<std::string> MarketPriceService::crops() const {
    std::set<std::string> s;
    for (const auto& r : records_) s.insert(r.crop);
    return {s.begin(), s.end()};
}

std::optional<double> MarketPriceService::latestAveragePerKg(const std::string& crop, int maxAgeDays) const {
    const Date today = Date::today();
    double sum = 0;
    int n = 0;
    for (const auto& r : latestPerMarket(crop)) {
        if (daysBetween(r.date, today) > maxAgeDays) continue;
        if (r.priceType == "retail") continue;  // farm planning uses wholesale/farm-gate prices
        double v = r.avgPerKg();
        if (v > 0) { sum += v; ++n; }
    }
    if (n == 0) return std::nullopt;
    return sum / n;
}

PriceFreshness MarketPriceService::freshness(const PriceRecord& r, const Date& today) {
    const long long age = daysBetween(r.date, today);
    if (age > OUTDATED_DAYS) return PriceFreshness::Outdated;
    if (r.entryType == "api" && age <= 1) return PriceFreshness::Live;
    if (r.entryType == "manual") return PriceFreshness::ManuallyUpdated;
    return age <= RECENT_DAYS ? PriceFreshness::RecentlyUpdated : PriceFreshness::Outdated;
}

std::string MarketPriceService::freshnessLabel(PriceFreshness f) {
    switch (f) {
        case PriceFreshness::Live: return "LIVE";
        case PriceFreshness::RecentlyUpdated: return "RECENTLY UPDATED";
        case PriceFreshness::ManuallyUpdated: return "MANUALLY UPDATED";
        case PriceFreshness::Outdated: return "OUTDATED";
    }
    return "?";
}

// ====================================================================== marketplace
const std::vector<std::string>& Marketplace::categories() {
    static const std::vector<std::string> c = {"seeds", "seedlings", "fertilizer", "organic_fertilizer",
                                               "gardening_supplies", "tools", "harvested_crop"};
    return c;
}

const std::vector<std::string>& Marketplace::units() {
    static const std::vector<std::string> u = {"kg", "maund", "g", "packet", "piece", "bag", "litre", "dozen", "hali"};
    return u;
}

std::optional<std::string> Marketplace::restrictedReason(const std::string& textIn) {
    static const std::vector<std::string> blocked = {
        "pesticide", "insecticide", "herbicide", "weedicide", "fungicide", "rodenticide", "nematicide",
        "miticide", "acaricide", "poison", "phosphide", "phostoxin", "gastoxin", "carbofuran",
        "furadan", "phorate", "endosulfan", "ddt", "paraquat", "methyl bromide", "chlorpyrifos",
        "cypermethrin", "imidacloprid", "glyphosate", "kitnashok",
        "কীটনাশক", "বালাইনাশক", "আগাছানাশক", "ছত্রাকনাশক", "ইঁদুরনাশক", "ইঁদুরের বিষ"};
    const std::string t = text::lower(textIn);
    for (const auto& w : blocked)
        if (t.find(w) != std::string::npos)
            return "Pesticides and hazardous agricultural chemicals cannot be listed. They must be bought from "
                   "DAE-licensed pesticide dealers with label guidance. (matched: '" + w + "')";
    return std::nullopt;
}

Marketplace::Marketplace(std::string path) : path_(std::move(path)) {}

void Marketplace::load() {
    listings_.clear();
    orders_.clear();
    profiles_.clear();
    json doc = JsonStore::load(path_, json{{"listings", json::array()}, {"orders", json::array()}, {"profiles", json::array()}});
    for (const auto& j : doc.value("profiles", json::array())) {
        SellerProfile p{j.value("user_id", ""), j.value("display_name", ""), j.value("district", ""),
                        j.value("phone", ""), j.value("age_confirmed", false)};
        if (!p.userId.empty()) profiles_[p.userId] = p;
    }
    for (const auto& j : doc.value("listings", json::array())) {
        Listing l;
        l.id = j.value("id", "");
        l.sellerId = j.value("seller_id", "");
        l.title = j.value("title", "");
        l.category = j.value("category", "");
        l.description = j.value("description", "");
        l.unit = j.value("unit", "");
        l.district = j.value("district", "");
        l.harvestInfo = j.value("harvest_info", "");
        l.status = j.value("status", "active");
        l.images = j.value("images", std::vector<std::string>{});
        l.priceBdt = j.value("price_bdt", 0.0);
        l.quantity = j.value("quantity", 0.0);
        l.createdAt = j.value("created_at", "");
        l.updatedAt = j.value("updated_at", "");
        l.complianceConfirmed = j.value("compliance_confirmed", false);
        if (!l.id.empty()) listings_.push_back(l);
    }
    for (const auto& j : doc.value("orders", json::array())) {
        Order o;
        o.id = j.value("id", "");
        o.listingId = j.value("listing_id", "");
        o.buyerId = j.value("buyer_id", "");
        o.sellerId = j.value("seller_id", "");
        o.status = j.value("status", "pending");
        o.paymentMethod = j.value("payment_method", "");
        o.note = j.value("note", "");
        o.createdAt = j.value("created_at", "");
        o.quantity = j.value("quantity", 0.0);
        o.unitPrice = j.value("unit_price", 0.0);
        o.total = j.value("total", 0.0);
        o.stockReserved = j.value("stock_reserved", false);
        for (const auto& e : j.value("history", json::array()))
            o.history.push_back({e.value("at", ""), e.value("by", ""), e.value("status", ""), e.value("note", "")});
        if (!o.id.empty()) orders_.push_back(o);
    }
}

void Marketplace::save() const {
    json doc{{"listings", json::array()}, {"orders", json::array()}, {"profiles", json::array()}};
    for (const auto& [id, p] : profiles_)
        doc["profiles"].push_back({{"user_id", p.userId}, {"display_name", p.displayName}, {"district", p.district},
                                   {"phone", p.phone}, {"age_confirmed", p.ageConfirmed}});
    for (const auto& l : listings_)
        doc["listings"].push_back({{"id", l.id}, {"seller_id", l.sellerId}, {"title", l.title}, {"category", l.category},
                                   {"description", l.description}, {"unit", l.unit}, {"district", l.district},
                                   {"harvest_info", l.harvestInfo}, {"status", l.status}, {"images", l.images},
                                   {"price_bdt", l.priceBdt}, {"quantity", l.quantity}, {"created_at", l.createdAt},
                                   {"updated_at", l.updatedAt}, {"compliance_confirmed", l.complianceConfirmed}});
    for (const auto& o : orders_) {
        json h = json::array();
        for (const auto& e : o.history) h.push_back({{"at", e.at}, {"by", e.by}, {"status", e.status}, {"note", e.note}});
        doc["orders"].push_back({{"id", o.id}, {"listing_id", o.listingId}, {"buyer_id", o.buyerId},
                                 {"seller_id", o.sellerId}, {"status", o.status}, {"payment_method", o.paymentMethod},
                                 {"note", o.note}, {"created_at", o.createdAt}, {"quantity", o.quantity},
                                 {"unit_price", o.unitPrice}, {"total", o.total}, {"stock_reserved", o.stockReserved},
                                 {"history", h}});
    }
    JsonStore::save(path_, doc, true);  // contains phone numbers -> owner-only file
}

SellerProfile Marketplace::profile(const std::string& userId) const {
    auto it = profiles_.find(userId);
    if (it != profiles_.end()) return it->second;
    SellerProfile p;
    p.userId = userId;
    return p;
}

bool Marketplace::saveProfile(const SellerProfile& p, std::string& error) {
    if (p.userId.empty()) { error = "not logged in"; return false; }
    if (!text::isSafeLine(p.displayName, 60) || !text::isSafeLine(p.district, 60)) { error = "name/district invalid"; return false; }
    if (!p.phone.empty()) {
        std::string digits;
        for (char c : p.phone) if (std::isdigit(static_cast<unsigned char>(c))) digits += c;
        bool okChars = std::all_of(p.phone.begin(), p.phone.end(), [](char c) {
            return std::isdigit(static_cast<unsigned char>(c)) || c == '+' || c == ' ' || c == '-'; });
        if (!okChars || digits.size() < 10 || digits.size() > 14) { error = "phone must contain 10-14 digits"; return false; }
    }
    profiles_[p.userId] = p;
    save();
    return true;
}

bool Marketplace::validateListing(const Listing& l, std::string& error) const {
    if (l.title.empty() || !text::isSafeLine(l.title, 80)) { error = "title is required (max 80 characters)"; return false; }
    if (!text::isSafeLine(l.description, 500) || !text::isSafeLine(l.harvestInfo, 200) || !text::isSafeLine(l.district, 60)) {
        error = "description/harvest info/district too long or contains control characters"; return false;
    }
    if (std::find(categories().begin(), categories().end(), l.category) == categories().end()) { error = "invalid category"; return false; }
    if (std::find(units().begin(), units().end(), l.unit) == units().end()) { error = "invalid unit"; return false; }
    if (!(l.priceBdt > 0) || l.priceBdt > 10000000) { error = "price must be a positive BDT amount"; return false; }
    if (!(l.quantity >= 0) || l.quantity > 1000000) { error = "quantity must be 0 or more"; return false; }
    if (l.images.size() > 5) { error = "at most 5 images"; return false; }
    for (const auto& img : l.images) if (!text::isSafeLine(img, 300)) { error = "invalid image path"; return false; }
    if (auto why = restrictedReason(l.title + " " + l.description)) { error = *why; return false; }
    if ((l.category == "fertilizer" || l.category == "seeds") && !l.complianceConfirmed) {
        error = "seller must confirm the product is a registered/certified product in original sealed packaging";
        return false;
    }
    return true;
}

Listing* Marketplace::findListing(const std::string& id) {
    for (auto& l : listings_) if (l.id == id) return &l;
    return nullptr;
}

const Listing* Marketplace::listing(const std::string& id) const {
    for (const auto& l : listings_) if (l.id == id) return &l;
    return nullptr;
}

bool Marketplace::createListing(const std::string& userId, Listing l, std::string& error, std::string* newId) {
    if (userId.empty()) { error = "login required"; return false; }
    const SellerProfile sp = profile(userId);
    if (sp.displayName.empty() || sp.phone.empty()) { error = "complete your seller profile (name and phone) first"; return false; }
    l.sellerId = userId;
    l.id = text::generateId("LST");
    l.status = l.quantity > 0 ? "active" : "sold_out";
    l.createdAt = l.updatedAt = nowStamp();
    if (l.district.empty()) l.district = sp.district;
    if (!validateListing(l, error)) return false;
    listings_.push_back(l);
    save();
    if (newId) *newId = l.id;
    return true;
}

bool Marketplace::updateListing(const std::string& userId, Role role, const std::string& id, const Listing& c,
                                std::string& error) {
    Listing* l = findListing(id);
    if (!l) { error = "listing not found"; return false; }
    if (l->sellerId != userId && role != Role::Admin) { error = "you can only edit your own listings"; return false; }
    if (l->status == "removed") { error = "listing was removed"; return false; }
    Listing updated = *l;
    updated.title = c.title; updated.description = c.description; updated.priceBdt = c.priceBdt;
    updated.quantity = c.quantity; updated.unit = c.unit; updated.district = c.district;
    updated.harvestInfo = c.harvestInfo; updated.images = c.images; updated.category = c.category;
    updated.complianceConfirmed = c.complianceConfirmed;
    if (c.status == "paused" || c.status == "active") updated.status = c.status;
    if (updated.quantity <= 0) updated.status = "sold_out";
    else if (updated.status == "sold_out") updated.status = "active";
    if (!validateListing(updated, error)) return false;
    updated.updatedAt = nowStamp();
    *l = updated;
    save();
    return true;
}

bool Marketplace::removeListing(const std::string& userId, Role role, const std::string& id, std::string& error) {
    Listing* l = findListing(id);
    if (!l) { error = "listing not found"; return false; }
    if (l->sellerId != userId && role != Role::Admin) { error = "you can only remove your own listings"; return false; }
    for (const auto& o : orders_)
        if (o.listingId == id && (o.status == "accepted" || o.status == "ready")) {
            error = "listing has accepted orders in progress; complete or cancel them first"; return false;
        }
    l->status = "removed";
    l->updatedAt = nowStamp();
    for (auto& o : orders_)
        if (o.listingId == id && o.status == "pending") {
            o.status = "cancelled";
            o.history.push_back({nowStamp(), userId, "cancelled", "listing removed"});
        }
    save();
    return true;
}

std::vector<Listing> Marketplace::browse(const std::string& keyword, const std::string& category,
                                         const std::string& district, std::optional<double> maxPrice) const {
    std::vector<Listing> out;
    for (const auto& l : listings_) {
        if (l.status != "active") continue;
        if (!keyword.empty() && !text::containsCI(l.title, keyword) && !text::containsCI(l.description, keyword)) continue;
        if (!category.empty() && l.category != category) continue;
        if (!district.empty() && !text::containsCI(l.district, district)) continue;
        if (maxPrice && l.priceBdt > *maxPrice) continue;
        out.push_back(l);
    }
    return out;
}

std::vector<Listing> Marketplace::listingsOf(const std::string& sellerId) const {
    std::vector<Listing> out;
    for (const auto& l : listings_) if (l.sellerId == sellerId && l.status != "removed") out.push_back(l);
    return out;
}

bool Marketplace::placeOrder(const std::string& buyerId, const std::string& listingId, double quantity,
                             const std::string& note, std::string& error, std::string* newId) {
    const Listing* l = listing(listingId);
    if (!l || l->status != "active") { error = "listing is not available"; return false; }
    if (l->sellerId == buyerId) { error = "you cannot order your own listing"; return false; }
    if (!profile(buyerId).ageConfirmed) {
        error = "confirm you are 18 or older (or have a parent/guardian's consent) in your marketplace profile first";
        return false;
    }
    if (profile(buyerId).phone.empty()) { error = "add a phone number to your profile so the seller can reach you"; return false; }
    if (!(quantity > 0) || quantity > l->quantity) { error = "quantity must be more than 0 and not exceed available stock"; return false; }
    if (!text::isSafeLine(note, 200)) { error = "note too long"; return false; }
    for (const auto& o : orders_)
        if (o.buyerId == buyerId && o.listingId == listingId && o.status == "pending") {
            error = "you already have a pending order for this listing"; return false;
        }
    Order o;
    o.id = text::generateId("ORD");
    o.listingId = listingId;
    o.buyerId = buyerId;
    o.sellerId = l->sellerId;
    o.quantity = quantity;
    o.unitPrice = l->priceBdt;
    o.total = std::round(quantity * l->priceBdt * 100.0) / 100.0;
    o.status = "pending";
    o.paymentMethod = "Cash on delivery / arrange directly with seller (online payment not integrated)";
    o.note = note;
    o.createdAt = nowStamp();
    o.history.push_back({o.createdAt, buyerId, "pending", "order placed"});
    orders_.push_back(o);
    save();
    if (newId) *newId = o.id;
    return true;
}

bool Marketplace::updateOrderStatus(const std::string& userId, Role role, const std::string& orderId,
                                    const std::string& to, std::string& error) {
    Order* o = nullptr;
    for (auto& x : orders_) if (x.id == orderId) o = &x;
    if (!o) { error = "order not found"; return false; }
    const bool isSeller = o->sellerId == userId, isBuyer = o->buyerId == userId, isAdmin = role == Role::Admin;
    if (!isSeller && !isBuyer && !isAdmin) { error = "not your order"; return false; }

    const std::string from = o->status;
    bool allowed = false;
    if (from == "pending" && (to == "accepted" || to == "rejected")) allowed = isSeller;
    else if (from == "pending" && to == "cancelled") allowed = isBuyer || isAdmin;
    else if (from == "accepted" && to == "ready") allowed = isSeller;
    else if (from == "accepted" && to == "cancelled") allowed = isBuyer || isSeller || isAdmin;
    else if (from == "ready" && to == "completed") allowed = isBuyer || isSeller;
    else if (from == "ready" && to == "cancelled") allowed = isAdmin;
    if (!allowed) { error = "cannot change order from '" + from + "' to '" + to + "' with your role"; return false; }

    Listing* l = findListing(o->listingId);
    if (to == "accepted") {
        if (!l || l->quantity < o->quantity) { error = "not enough stock to accept this order"; return false; }
        l->quantity -= o->quantity;
        if (l->quantity <= 0) l->status = "sold_out";
        o->stockReserved = true;
    }
    if (to == "cancelled" && o->stockReserved && l) {
        l->quantity += o->quantity;  // release reserved stock
        if (l->status == "sold_out" && l->quantity > 0) l->status = "active";
        o->stockReserved = false;
    }
    o->status = to;
    o->history.push_back({nowStamp(), userId, to, ""});
    save();
    return true;
}

std::vector<Order> Marketplace::ordersAsBuyer(const std::string& userId) const {
    std::vector<Order> out;
    for (const auto& o : orders_) if (o.buyerId == userId) out.push_back(o);
    return out;
}

std::vector<Order> Marketplace::ordersAsSeller(const std::string& userId) const {
    std::vector<Order> out;
    for (const auto& o : orders_) if (o.sellerId == userId) out.push_back(o);
    return out;
}

const Order* Marketplace::order(const std::string& id) const {
    for (const auto& o : orders_) if (o.id == id) return &o;
    return nullptr;
}

std::optional<SellerProfile> Marketplace::sellerContactFor(const std::string& viewerId, const std::string& listingId) const {
    const Listing* l = listing(listingId);
    if (!l) return std::nullopt;
    if (l->sellerId == viewerId) return profile(viewerId);
    for (const auto& o : orders_)
        if (o.listingId == listingId && o.buyerId == viewerId && o.status != "rejected" && o.status != "cancelled")
            return profile(l->sellerId);
    return std::nullopt;
}

} // namespace scrs
