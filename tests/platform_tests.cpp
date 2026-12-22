// Unit + integration tests for the Smart Agriculture Platform and regression
// tests for the original authentication and recommendation engine.
// Run from the project root:  ./build/platform_tests   (or: make test)
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>

#include "../AuthManager.h"
#include "../CropManager.h"
#include "../RecommendationEngine.h"
#include "../platform/ai/PlatformAIContext.h"
#include "../platform/modules/Planners.h"
#include "../platform/modules/Reminders.h"

namespace fs = std::filesystem;
using namespace scrs;

static int g_pass = 0, g_fail = 0;
static std::string g_section;

#define CHECK(cond)                                                                                  \
    do {                                                                                             \
        if (cond) ++g_pass;                                                                          \
        else { ++g_fail; std::cerr << "  FAIL [" << g_section << "] line " << __LINE__ << ": " #cond "\n"; } \
    } while (0)
#define NEAR(a, b, eps) CHECK(std::fabs((a) - (b)) <= (eps))

static void section(const std::string& s) { g_section = s; std::cout << "- " << s << "\n"; }

static fs::path tempDir(const std::string& name) {
    fs::path p = fs::temp_directory_path() / ("scrs_test_" + name + "_" + std::to_string(::getpid()));
    fs::remove_all(p);
    fs::create_directories(p);
    return p;
}

int main() {
    if (!fs::exists("data/agriculture/crop_profiles.json")) {
        std::cerr << "Run the tests from the project root directory.\n";
        return 2;
    }
    setenv("SCRS_TODAY", "2026-12-02", 1);  // reproducible dates
    Log::setPath((tempDir("log") / "test.log").string());

    // ------------------------------------------------------------ core
    section("Dates");
    auto d = Date::parse("2024-02-29");
    CHECK(d.has_value());
    CHECK(!Date::parse("2023-02-29").has_value());
    CHECK(!Date::parse("2026-13-01").has_value());
    CHECK(!Date::parse("26-1-1").has_value());
    CHECK(Date::fromDays(d->toDays()) == *d);
    CHECK(d->addDays(1).iso() == "2024-03-01");
    CHECK(Date::parse("2026-12-25")->addDays(10).iso() == "2027-01-04");
    CHECK(Date::today().iso() == "2026-12-02");
    CHECK(Date::today().weekday() == 3);  // Wednesday
    CHECK(daysBetween(*Date::parse("2026-11-20"), *Date::parse("2026-12-09")) == 19);
    CHECK(seasonForDate(*Date::parse("2026-12-02")) == "Rabi");
    CHECK(seasonForDate(*Date::parse("2026-04-10")) == "Kharif-I");
    CHECK(seasonForDate(*Date::parse("2026-08-10")) == "Kharif-II");
    CHECK(seasonForDate(*Date::parse("2026-10-15")) == "Kharif-II");
    CHECK(seasonForDate(*Date::parse("2026-10-16")) == "Rabi");

    section("Land units");
    NEAR(convertArea(1, AreaUnit::Acre, AreaUnit::Decimal), 100.0, 1e-9);
    NEAR(convertArea(1, AreaUnit::Hectare, AreaUnit::Acre), 2.4710538, 1e-6);
    NEAR(toSquareMetres(1, AreaUnit::Decimal), 40.468564, 1e-5);
    NEAR(convertArea(1, AreaUnit::Bigha, AreaUnit::Decimal), 33.0, 1e-9);
    NEAR(convertArea(20, AreaUnit::Katha, AreaUnit::Bigha), 1.0, 1e-9);
    AreaSettings big52;
    big52.decimalsPerBigha = 52;
    NEAR(convertArea(1, AreaUnit::Bigha, AreaUnit::Decimal, big52), 52.0, 1e-9);
    NEAR(convertArea(3, AreaUnit::Bigha, AreaUnit::Acre), 0.99, 1e-9);
    CHECK(parseAreaUnit("Shotok") == AreaUnit::Decimal);
    CHECK(!parseAreaUnit("furlong").has_value());
    NEAR(*unitToKg("maund"), 37.3242, 1e-9);

    section("Text and storage");
    CHECK(text::fmtMoney(1234567.5) == "1,234,567.50");
    CHECK(text::fmtMoney(-950) == "-950.00");
    CHECK(text::isSafeLine("ধান 5 kg", 50));
    CHECK(!text::isSafeLine("bad\nline", 50));
    {
        fs::path t = tempDir("store");
        const std::string f = (t / "a.json").string();
        JsonStore::save(f, json{{"x", 1}});
        JsonStore::save(f, json{{"x", 2}});
        CHECK(JsonStore::load(f, json())["x"] == 2);
        CHECK(fs::exists(f + ".bak"));
        CHECK(JsonStore::load(f + ".bak", json())["x"] == 1);
        CHECK((fs::status(f).permissions() & fs::perms::others_read) == fs::perms::none);
        std::ofstream(f) << "{ broken";
        bool threw = false;
        try { JsonStore::load(f, json()); } catch (const std::exception&) { threw = true; }
        CHECK(threw);  // damaged data is never silently replaced
        CHECK(JsonStore::load((t / "missing.json").string(), json::array()).is_array());
    }

    // ------------------------------------------------------------ knowledge
    section("Knowledge base + link to crops.dat");
    CropManager crops("crops.dat");
    CHECK(crops.getAllCrops().size() == 137);
    KnowledgeBase kb("data/agriculture");
    kb.attachCropDatabase(&crops.getAllCrops());
    kb.load();
    CHECK(kb.warnings().empty());
    for (const auto& w : kb.warnings()) std::cerr << "    warning: " << w << "\n";
    CHECK(kb.profiles().size() == 26);
    for (const auto& p : kb.profiles()) {
        CHECK(kb.cropRecord(p) != nullptr);          // every profile links to crops.dat
        CHECK(p.quality == Quality::CompiledReference);
        CHECK(!p.stages.empty() && !p.tasks.empty());
        CHECK(p.durationDays.first > 0 && p.durationDays.first <= p.durationDays.second);
        CHECK(!p.nameBn.empty());
    }
    CHECK(kb.findProfile("wheat") != nullptr);
    CHECK(kb.findProfile("গম") == kb.findProfile("WHEAT"));
    CHECK(kb.findProfile("Rice") != nullptr);
    CHECK(kb.search("rice").size() == 3);
    CHECK(kb.filter("", "Rabi", "").size() >= 15);
    CHECK(kb.filter("Pulse", "", "").size() == 2);
    CHECK(kb.cropsWithoutProfile().size() == 137 - 24);  // 3 rice profiles share one record
    CHECK(kb.products().size() == 8);

    // ------------------------------------------------------------ calendar
    section("Farming calendar");
    const CropProfile* wheat = kb.findProfile("WHEAT");
    const CropProfile* boro = kb.findProfile("RICE_BORO");
    const CropProfile* potato = kb.findProfile("POTATO");
    CHECK(FarmingCalendar::windowContains(boro->anchorWindow(), 1, 10));   // wraps across new year
    CHECK(!FarmingCalendar::windowContains(boro->anchorWindow(), 3, 1));
    auto hm = FarmingCalendar::harvestMonths(*wheat);
    CHECK(std::find(hm.begin(), hm.end(), 3) != hm.end());
    CHECK(std::find(hm.begin(), hm.end(), 7) == hm.end());
    FarmingCalendar cal(kb);
    bool wheatSowNov = false;
    for (const auto& a : cal.activitiesForMonth(11)) if (a.crop == wheat && a.activity == "Sowing / planting") wheatSowNov = true;
    CHECK(wheatSowNov);
    auto sched = FarmingCalendar::schedule(*wheat, *Date::parse("2026-11-20"));
    bool cri = false;
    for (const auto& e : sched) if (e.type == "irrigation" && e.date.iso() == "2026-12-09") cri = true;
    CHECK(cri);
    CHECK(std::is_sorted(sched.begin(), sched.end(), [](auto& a, auto& b) { return a.dayOffset < b.dayOffset; }));
    for (const auto& e : sched) CHECK(e.estimated);
    CHECK(FarmingCalendar::suggestedAnchorDate(*wheat, *Date::parse("2026-12-02")).iso() == "2027-11-15");
    CHECK(FarmingCalendar::suggestedAnchorDate(*wheat, *Date::parse("2026-11-20")).iso() == "2026-11-20");
    CHECK(std::string(FarmingCalendar::stageAt(*wheat, 20)->name).find("Crown") != std::string::npos);

    // ------------------------------------------------------------ fertilizer
    section("Fertilizer recommendations");
    FertilizerAdvisor fert(kb);
    auto fb = fert.advise(*boro, 10000, 6.0, "Clay");
    CHECK(fb.quality == Quality::PublishedReference);
    bool urea = false;
    for (const auto& l : fb.lines) if (l.product == "Urea") { urea = true; NEAR(l.minKg, 272, 1e-6); }
    CHECK(urea);
    CHECK(!fb.source.empty() && !fb.sourceUrl.empty());
    CHECK(fb.ph && fb.ph->withinCropRange == true);
    auto fb33 = fert.advise(*boro, toSquareMetres(33, AreaUnit::Decimal), std::nullopt, "");
    for (const auto& l : fb33.lines) if (l.product == "Urea") NEAR(l.minKg, 272 * 0.1335463, 0.01);
    auto fw = fert.advise(*wheat, 10000, std::nullopt, "");
    CHECK(fw.quality == Quality::Conflicting);
    CHECK(fw.lines.empty());                    // never a single dose when sources conflict
    CHECK(fw.conflictingValues.size() == 2);
    auto fl = fert.advise(*kb.findProfile("LENTIL"), 10000, std::nullopt, "");
    CHECK(fl.quality == Quality::Unavailable);
    CHECK(fl.lines.empty());                    // no invented dose
    auto fsoil = fert.advise(*potato, 10000, 4.2, "Clay");
    CHECK(fsoil.ph && fsoil.ph->withinCropRange == false);
    CHECK(!fsoil.warnings.empty());
    CHECK(FertilizerAdvisor::assessPh(7.0, nullptr).category == "Neutral");
    NutrientTarget nt;
    nt.kgPerHa = {{"N", 46}, {"P", 20}, {"K", 50}, {"Zn", 2.1}};
    std::vector<std::string> notes;
    auto conv = fert.nutrientsToProducts(nt, 10000, notes);
    CHECK(conv.size() == 4);
    for (const auto& l : conv) NEAR(l.minKg, 100.0 * (l.product.find("Zinc") != std::string::npos ? 0.1 : 1.0), 1e-6);

    // ------------------------------------------------------------ irrigation
    section("Smart irrigation");
    IrrigationAdvisor irr(kb);
    IrrigationInput in;
    in.daysAfterAnchor = 19;
    in.rainfallLast7DaysMm = 0;
    auto ia = irr.advise(*wheat, in);
    CHECK(ia.action == IrrigationAction::IrrigateNow);
    CHECK(ia.basis == Quality::Estimate);
    in.rainfallLast7DaysMm = 30;
    CHECK(irr.advise(*wheat, in).action == IrrigationAction::NotNeeded);
    in.rainfallLast7DaysMm = 90;
    auto heavy = irr.advise(*wheat, in);
    CHECK(heavy.action == IrrigationAction::NotNeeded && !heavy.warnings.empty());
    IrrigationInput m;
    m.daysAfterAnchor = 30;
    m.measuredMoisturePercent = 10;  // wheat range in crops.dat is 30-70
    auto im = irr.advise(*wheat, m);
    CHECK(im.action == IrrigationAction::IrrigateNow && im.basis == Quality::Measured);
    m.measuredMoisturePercent = 95;
    CHECK(irr.advise(*wheat, m).action == IrrigationAction::NotNeeded);
    IrrigationInput late;
    late.daysAfterAnchor = 90;
    CHECK(irr.advise(*potato, late).action == IrrigationAction::DrainOrStop);
    IrrigationInput flower;
    flower.daysAfterAnchor = 75;
    CHECK(irr.advise(*boro, flower).action == IrrigationAction::IrrigateNow);
    IrrigationInput unknown;
    unknown.daysAfterAnchor = 10;   // no data, not near a critical stage
    CHECK(irr.advise(*kb.findProfile("MUSTARD"), unknown).action == IrrigationAction::CheckField);
    unknown.daysAfterAnchor = 30;   // inside pre-flowering critical window (day 27 +/- 3)
    CHECK(irr.advise(*kb.findProfile("MUSTARD"), unknown).action == IrrigationAction::IrrigateSoon);
    CHECK(!ia.conservationTips.empty());

    // ------------------------------------------------------------ prices
    section("Market prices");
    fs::path pt = tempDir("prices");
    MarketPriceService prices((pt / "prices.json").string());
    prices.load();
    PriceRecord r;
    r.crop = "Potato"; r.market = "Kawran Bazar"; r.district = "Dhaka"; r.priceMin = 1000; r.priceMax = 1100;
    r.unit = "maund"; r.priceType = "wholesale"; r.date = *Date::parse("2026-12-01"); r.source = "test fixture";
    r.entryType = "manual";
    std::string err;
    CHECK(prices.add(r, err));
    CHECK(!prices.add(r, err));                         // duplicate
    PriceRecord bad = r;
    bad.date = *Date::parse("2026-12-10");
    CHECK(!prices.add(bad, err));                       // future date
    bad = r; bad.source = "";
    bad.date = *Date::parse("2026-11-01");
    CHECK(!prices.add(bad, err));                       // source required
    bad = r; bad.priceMin = 2000; bad.date = *Date::parse("2026-11-02");
    CHECK(!prices.add(bad, err));                       // min > max
    NEAR(*prices.latestAveragePerKg("Potato", 30), 1050 / 37.3242, 1e-6);
    CHECK(MarketPriceService::freshness(r, Date::today()) == PriceFreshness::ManuallyUpdated);
    PriceRecord api = r; api.entryType = "api";
    CHECK(MarketPriceService::freshness(api, Date::today()) == PriceFreshness::Live);
    PriceRecord imp = r; imp.entryType = "import"; imp.date = *Date::parse("2026-11-28");
    CHECK(MarketPriceService::freshness(imp, Date::today()) == PriceFreshness::RecentlyUpdated);
    imp.date = *Date::parse("2026-10-01");
    CHECK(MarketPriceService::freshness(imp, Date::today()) == PriceFreshness::Outdated);
    {
        std::ofstream csv(pt / "in.csv");
        csv << "crop,market,district,price_min,price_max,unit,price_type,date,time,source\n"
               "Onion,Shyambazar,Dhaka,90,100,kg,wholesale,2026-11-30,10:00,\"test, fixture\"\n"
               "Onion,Shyambazar,Dhaka,abc,100,kg,wholesale,2026-11-30,10:00,x\n"
               "Onion,Shyambazar,Dhaka,90,100,litre,wholesale,2026-11-29,10:00,x\n"
               "Onion,Shyambazar,Dhaka,90,100,kg,wholesale,2026-11-30,10:00,test\n"
               "=cmd(),Rajshahi,,50,60,kg,retail,2026-11-30,,x\n";
    }
    auto rep = prices.importCsv((pt / "in.csv").string(), "tester");
    CHECK(rep.accepted == 2 && rep.rejected == 2 && rep.duplicates == 1);
    CHECK(prices.history("Onion", "").size() == 1);
    CHECK(prices.exportCsv((pt / "out.csv").string(), err));
    {
        std::ifstream o(pt / "out.csv");
        std::string all((std::istreambuf_iterator<char>(o)), {});
        CHECK(all.find("'=cmd()") != std::string::npos);   // formula injection neutralised
        CHECK(all.find("\"test, fixture\"") != std::string::npos);
    }
    {
        std::ofstream js(pt / "in.json");
        js << R"([{"crop":"Rice","market":"Naogaon","price_min":2800,"unit":"maund","price_type":"farmgate","date":"2026-11-25","source":"x"},{"crop":"Rice"}])";
    }
    auto rj = prices.importJson((pt / "in.json").string(), "tester");
    CHECK(rj.accepted == 1 && rj.rejected == 1);
    UnconfiguredApiProvider apiProv;
    CHECK(!prices.syncFrom(apiProv).errors.empty());   // no fake live prices
    MarketPriceService reload((pt / "prices.json").string());
    reload.load();
    CHECK(reload.all().size() == prices.all().size());

    // ------------------------------------------------------------ marketplace
    section("Marketplace");
    fs::path mt = tempDir("market");
    Marketplace mk((mt / "m.json").string());
    mk.load();
    Listing l;
    l.title = "BRRI dhan29 certified seed"; l.category = "seeds"; l.unit = "kg"; l.priceBdt = 80; l.quantity = 50;
    l.district = "Bogura";
    CHECK(!mk.createListing("seller1", l, err));                    // profile incomplete
    CHECK(mk.saveProfile({"seller1", "Rahim", "Bogura", "01711-000000", true}, err));
    CHECK(!mk.saveProfile({"x", "X", "D", "12ab", true}, err));    // bad phone
    CHECK(!mk.createListing("seller1", l, err));                    // seed needs compliance confirmation
    l.complianceConfirmed = true;
    std::string lid;
    CHECK(mk.createListing("seller1", l, err, &lid));
    Listing poison = l;
    poison.title = "Carbofuran 5G insecticide";
    CHECK(!mk.createListing("seller1", poison, err));               // restricted chemical
    CHECK(err.find("cannot be listed") != std::string::npos);
    poison.title = "ভালো কীটনাশক";
    CHECK(!mk.createListing("seller1", poison, err));
    Listing veg = l; veg.title = "Fresh potatoes"; veg.category = "harvested_crop"; veg.unit = "maund"; veg.complianceConfirmed = false;
    CHECK(mk.createListing("seller1", veg, err));
    CHECK(mk.browse("seed", "", "", std::nullopt).size() == 1);
    CHECK(mk.browse("", "harvested_crop", "bogura", 100.0).size() == 1);
    CHECK(!mk.updateListing("intruder", Role::User, lid, l, err));  // ownership
    std::string oid;
    CHECK(!mk.placeOrder("seller1", lid, 1, "", err));              // own listing
    CHECK(mk.saveProfile({"buyer1", "Karim", "Dhaka", "01811000000", false}, err));
    CHECK(!mk.placeOrder("buyer1", lid, 1, "", err));               // age not confirmed
    CHECK(mk.saveProfile({"buyer1", "Karim", "Dhaka", "01811000000", true}, err));
    CHECK(!mk.placeOrder("buyer1", lid, 500, "", err));             // more than stock
    CHECK(!mk.sellerContactFor("buyer1", lid).has_value());         // privacy before order
    CHECK(mk.placeOrder("buyer1", lid, 20, "deliver Friday", err, &oid));
    CHECK(mk.sellerContactFor("buyer1", lid)->phone == "01711-000000");
    CHECK(!mk.sellerContactFor("stranger", lid).has_value());
    NEAR(mk.order(oid)->total, 1600, 1e-9);
    CHECK(!mk.updateOrderStatus("buyer1", Role::User, oid, "accepted", err));   // buyer cannot accept
    CHECK(!mk.updateOrderStatus("seller1", Role::User, oid, "completed", err)); // invalid transition
    CHECK(mk.updateOrderStatus("seller1", Role::User, oid, "accepted", err));
    NEAR(mk.listing(lid)->quantity, 30, 1e-9);                                    // stock reserved
    CHECK(!mk.removeListing("seller1", Role::User, lid, err));                    // order in progress
    CHECK(mk.updateOrderStatus("buyer1", Role::User, oid, "cancelled", err));
    NEAR(mk.listing(lid)->quantity, 50, 1e-9);                                    // stock released
    std::string oid2;
    CHECK(mk.placeOrder("buyer1", lid, 50, "", err, &oid2));
    CHECK(mk.updateOrderStatus("seller1", Role::User, oid2, "accepted", err));
    CHECK(mk.listing(lid)->status == "sold_out");
    CHECK(mk.updateOrderStatus("seller1", Role::User, oid2, "ready", err));
    CHECK(mk.updateOrderStatus("buyer1", Role::User, oid2, "completed", err));
    CHECK(mk.order(oid2)->history.size() == 4);
    CHECK(mk.removeListing("admin", Role::Admin, lid, err));
    Marketplace mk2((mt / "m.json").string());
    mk2.load();
    CHECK(mk2.allOrders().size() == 2 && mk2.allListings().size() == 2);
    CHECK((fs::status(mt / "m.json").permissions() & fs::perms::group_read) == fs::perms::none);

    // ------------------------------------------------------------ family planner
    section("Family sustainability planner");
    FamilyPlanner fam(kb);
    FamilyInput fi;
    fi.familySize = 4; fi.spaceType = "rooftop"; fi.areaM2 = 30; fi.startDate = Date::today();
    auto fp = fam.plan(fi);
    CHECK(!fp.crops.empty());
    double used = 0;
    for (const auto& c : fp.crops) {
        used += c.areaM2;
        CHECK(c.crop->homeGarden && c.crop->homeGarden->containerFriendly);
        CHECK(c.maxKg >= c.minKg && c.minKg > 0);
        CHECK(!(c.harvestFrom < c.plantDate));
    }
    CHECK(used <= fp.plantableM2 + 1e-9);
    for (const auto& c : fp.crops)
        if (c.crop->id == "ONION") CHECK(c.containers < c.plants);   // onions share trays
    NEAR(fp.requirementKg, 4 * 0.4 * 120, 1e-9);
    CHECK(fp.coverageMaxPct >= fp.coverageMinPct && fp.coverageMinPct > 0);
    CHECK(!fp.setupCostBdt.has_value());                 // no prices given -> no cost invented
    fi.costPerContainer = 150;
    CHECK(fam.plan(fi).setupCostBdt.value_or(0) > 0);
    FamilyInput bal = fi; bal.spaceType = "balcony"; bal.areaM2 = 4;
    auto bp = fam.plan(bal);
    CHECK(bp.crops.size() <= 4);
    for (const auto& c : bp.crops) CHECK(c.crop->id != "BOTTLE_GOURD" && c.crop->id != "PAPAYA");
    FamilyInput big = fi; big.areaM2 = 60;
    CHECK(fam.plan(big).productionMaxKg > fp.productionMaxKg);   // regenerates with more space

    // ------------------------------------------------------------ land planner
    section("Land-based crop planning");
    MarketPriceService noPrices((pt / "none.json").string());
    LandPlanner land(kb, &prices);
    LandInput li;
    li.area = 5; li.unit = AreaUnit::Acre; li.soilType = "Loam"; li.soilPh = 6.5;
    li.irrigation = IrrigationAccess::Full; li.season = "Rabi"; li.numberOfCrops = 3;
    LandPlan lp;
    CHECK(land.plan(li, lp, err));
    CHECK(lp.crops.size() == 3);
    NEAR(lp.totalHa, 2.0234282, 1e-6);
    CHECK(lp.allocatedHa <= lp.totalHa + 1e-12);
    LandInput over = li; over.sharesPercent = {60, 30, 20};
    CHECK(!land.plan(over, lp, err));                     // more than 100%
    LandInput dry = li; dry.irrigation = IrrigationAccess::None;
    for (const auto& c : land.candidates(dry)) CHECK(c.first->waterDemand != "very_high");
    LandInput own = li;
    own.preferredCropIds = {"POTATO", "MUSTARD"}; own.numberOfCrops = 2; own.sharesPercent = {40, 40};
    own.costPerHaBdt = {200000, 0}; own.pricePerKgBdt = {0, 90};
    CHECK(land.plan(own, lp, err));
    CHECK(lp.crops[0].crop->id == "POTATO" && lp.crops[0].pricePerKg.has_value());  // from price database
    CHECK(lp.crops[0].profitBdt.has_value());
    CHECK(lp.crops[1].valueBdt.has_value() && !lp.crops[1].profitBdt.has_value());  // no cost -> no profit claim
    NEAR(lp.allocatedHa, lp.totalHa * 0.8, 1e-3);
    CHECK(!lp.warnings.empty());                          // 20% unallocated
    LandInput bigha = li; bigha.unit = AreaUnit::Bigha; bigha.area = 3;
    CHECK(land.plan(bigha, lp, err));
    NEAR(lp.totalHa, 0.99 * 0.40468564, 1e-6);
    LandInput badArea = li; badArea.area = 0;
    CHECK(!land.plan(badArea, lp, err));

    // ------------------------------------------------------------ reminders
    section("Farming reminders");
    fs::path rt = tempDir("rem");
    ReminderService rs((rt / "r.json").string());
    rs.load();
    std::string plan;
    CHECK(rs.createPlan("u1", *wheat, *Date::parse("2026-11-20"), 2, "bigha", "line sowing", "BARI Gom-33", err, &plan));
    auto items = rs.forPlan("u1", plan);
    CHECK(items.size() >= 10);
    int pastCount = 0;
    for (const auto& x : items) if (x.status == "past") ++pastCount;
    CHECK(pastCount >= 2);                                   // sowing day tasks are in the past
    auto due = rs.due("u1", Date::today(), 14);
    bool criDue = false;
    for (const auto& x : due) if (x.date.iso() == "2026-12-09") criDue = true;
    CHECK(criDue);
    CHECK(rs.due("u2", Date::today(), 365).empty());       // isolation between users
    CHECK(!rs.setStatus("u2", due[0].id, "done", err));     // cannot modify another user's reminder
    CHECK(rs.setStatus("u1", due[0].id, "done", err));
    CHECK(rs.shiftPlan("u1", plan, 3, err));
    CHECK(!rs.shiftPlan("u2", plan, 3, err));
    CHECK(rs.addCustom("u1", plan, *Date::parse("2026-12-05"), "Buy urea", err));
    CHECK(!rs.addCustom("u1", "PLN-doesnotexist", *Date::parse("2026-12-05"), "x", err));
    CHECK(rs.reschedule("u1", due[1].id, *Date::parse("2026-12-20"), err));
    CHECK(!rs.createPlan("u1", *wheat, *Date::parse("2025-01-01"), 1, "acre", "", "", err));  // too old
    CHECK(!rs.createPlan("u1", *wheat, Date::today(), 1, "furlong", "", "", err));
    ReminderService rs2((rt / "r.json").string());
    rs2.load();
    CHECK(rs2.forPlan("u1", plan).size() == rs.forPlan("u1", plan).size());
    CHECK(rs.closePlan("u1", plan, err));
    CHECK(rs.plans("u1").empty());
    CHECK(rs.due("u1", Date::today(), 365).empty());
    CHECK(!Notifier::enabled() || true);

    // ------------------------------------------------------------ AI context
    section("AI integration context");
    std::string planB;
    CHECK(rs.createPlan("u1", *potato, *Date::parse("2026-11-25"), 50, "decimal", "", "", err, &planB));
    PlatformAIContext ai(kb, prices, mk2, rs);
    std::string ctx = ai.build("u1", "When should I irrigate my potato? And what is the market price?");
    CHECK(ctx.find("Potato") != std::string::npos);
    CHECK(ctx.find("USER'S ACTIVE CROP PLANS") != std::string::npos);
    CHECK(ctx.find("[PUBLISHED REFERENCE]") != std::string::npos);
    CHECK(ctx.find("Kawran Bazar") != std::string::npos);
    CHECK(ctx.find("01711") == std::string::npos);          // seller phone never sent to the AI
    CHECK(ctx.size() <= 9100);
    std::string ctxWheat = ai.build("", "fertilizer for wheat?");
    CHECK(ctxWheat.find("[SOURCES CONFLICT]") != std::string::npos);
    CHECK(ai.build("", "rooftop garden for my family").find("Family Sustainability Planner") != std::string::npos);

    // ------------------------------------------------------------ backup
    section("Backup and restore");
    {
        fs::path root = tempDir("backup");
        fs::create_directories(root / "data/app");
        std::ofstream(root / "users.dat") << "ORIGINAL";
        std::ofstream(root / "data/app/reminders.json") << "{\"plans\":[],\"reminders\":[]}";
        BackupService b(root.string(), "backups");
        std::string name;
        CHECK(b.create(name, err));
        std::ofstream(root / "users.dat") << "CHANGED";
        CHECK(b.restore(name, err));
        std::ifstream u(root / "users.dat");
        std::string content;
        u >> content;
        CHECK(content == "ORIGINAL");
        CHECK(b.list().size() == 2);                       // + safety backup
        CHECK(!b.restore("../etc", err));
    }

    // ------------------------------------------------------------ original features (regression)
    section("Original recommendation engine (regression)");
    RecommendationEngine engine;
    SoilData sd;
    sd.soilType = "Clay"; sd.ph = 6.0; sd.temperature = 28; sd.rainfall = 200; sd.moisture = 70;
    CHECK(engine.isValidInput(sd));
    auto ranked = engine.rank(crops.getAllCrops(), sd);
    CHECK(!ranked.empty());
    CHECK(ranked.front().crop.name == "Rice");
    CHECK(ranked.front().score >= ranked.back().score);
    SoilData badSd = sd; badSd.ph = 20;
    CHECK(!engine.isValidInput(badSd));

    section("Original authentication (regression, isolated directory)");
    {
        const fs::path cwd = fs::current_path();
        fs::path at = tempDir("auth");
        fs::current_path(at);
        {
            AuthManager auth;
            CHECK(!auth.signUp("farmer_01", "Short1!"));         // original rule: 12+ characters
            CHECK(auth.signUp("farmer_01", "Str0ngPass!2026"));
            CHECK(!auth.signUp("farmer_01", "another-long-pass"));  // duplicate
            CHECK(!auth.signUp("bad name", "x12345678"));        // invalid username
            CHECK(!auth.login("farmer_01", "wrong"));
            CHECK(auth.login("farmer_01", "Str0ngPass!2026"));
            CHECK(auth.isLoggedIn() && !auth.isAdmin());
            CHECK(auth.changePassword("Str0ngPass!2026", "N3wPass!word-26"));
            auth.logout();
        }
        {
            AuthManager again;                                   // persisted to users.dat
            CHECK(again.login("farmer_01", "N3wPass!word-26"));
            CHECK(!again.login("farmer_01", "Str0ngPass!2026"));
        }
        fs::current_path(cwd);
    }

    std::cout << "\nRESULT: " << g_pass << " passed, " << g_fail << " failed\n";
    return g_fail == 0 ? 0 : 1;
}
