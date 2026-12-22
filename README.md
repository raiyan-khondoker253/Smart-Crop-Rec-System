# Smart Crop Recommendation System — Extended
### Smart Agriculture Platform for Bangladesh (স্মার্ট কৃষি প্ল্যাটফর্ম)

This is the **Extended** development copy of the Smart Crop Recommendation System.
The original project is untouched; see [Original project protection](#original-project-protection).

It keeps every original feature (sign-up/login with Argon2id, crop recommendation from 137 crops,
history, favorites, admin crop management, local Qwen AI assistant). It adds nine modules, reachable
from **User Dashboard → 10. Smart Agriculture Platform**:

| # | Module | What it does |
|---|--------|--------------|
| 1 | Farming Calendar | Month-wise activities, Rabi / Kharif-I / Kharif-II, crop schedules from your planting date |
| 2 | Fertilizer Recommendations | Cited doses scaled to your land, soil-pH check, conversion of soil-test nutrients into fertilizer amounts |
| 3 | Smart Irrigation | Stage-aware advice; uses a moisture reading if you have one, otherwise labelled as an estimate; warnings and water-saving tips |
| 4 | Market Prices | BDT prices with market, date, source and freshness label; CSV/JSON import, history chart, comparison |
| 5 | Agricultural Marketplace | Buy and sell seeds, fertilizer, supplies and harvested crops; orders; contact privacy |
| 6 | Crop Encyclopedia | 26 detailed bilingual crop profiles (20 fields each), search, filters, comparison |
| 7 | Family Sustainability Planner | Rooftop, balcony or backyard garden plan with share of household vegetable needs covered |
| 8 | Land-Based Crop Planning | Acre/bigha/decimal/katha/hectare conversion, crop allocation, cost and profit when you supply costs |
| 9 | Farming Reminders | Register a crop, get a dated schedule, overdue/today/week views, optional desktop notifications |

Admins get **Admin Dashboard → 7. Platform Administration**: price import, marketplace moderation,
backup/restore and data status. The AI assistant now also receives relevant platform data
(your crops, reminders, listings, prices, crop profiles), with quality labels attached.

---

## Data honesty — read this first

Every agronomic value shown by the app carries a label:

| Label | Meaning |
|-------|---------|
| `[VERIFIED]` | Checked against the cited official source (currently: fertilizer product grades only) |
| `[PUBLISHED REFERENCE]` | Quoted from a named publication with URL; not the official BARC FRG table |
| `[SOURCES CONFLICT]` | Published sources disagree, so the app shows the conflicting values and **no single dose** (wheat) |
| `[GENERAL GUIDANCE - NOT VERIFIED]` | Compiled Bangladesh guidance (crop profiles, schedules, yields); needs expert review |
| `[ESTIMATE]` | Calculated by the app (dates, production, coverage, value) |
| `[MEASURED]` | Based on a measurement you entered |
| `[NOT AVAILABLE]` | Not in the offline database. The app does not guess |

* Fertilizer doses exist only for **Boro rice, T. Aman rice, potato and mustard**, each with a
  citation. Every other crop says "no verified dose" and points to the DAE online fertilizer
  recommendation or a soil test.
* **No market prices are shipped.** Prices appear only after an admin imports dated records that name
  their source. The "live API" option reports that it is not configured; it never fabricates data.
* **No cultivation costs are shipped.** The land planner calculates cost and profit only from figures you enter.
* Pesticides and hazardous chemicals **cannot be listed** in the marketplace, and the app gives no pesticide doses.

---

## Build and run on MacBook Air M2 (macOS)

### 1. Install tools (once)
```bash
xcode-select --install                 # Apple compiler (clang) - skip if already installed
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"   # if you don't have Homebrew
brew install cmake pkg-config libsodium nlohmann-json
```
libcurl is part of macOS, so you don't need to install it.

### 2. Build
```bash
cd ~/path/to/Smart-Crop-Recommended-System-Extended
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```
Without CMake: `make` (builds `./SmartCrop`, `./AdminSetup`, `./ImportCrops` in the project folder).

### 3. Run the tests
```bash
./build/platform_tests          # must be run from the project folder; expect "384 passed, 0 failed"
```

### 4. Run the application
Always start it **from the project folder**, because it reads `crops.dat`, `users.dat` and `data/` from there:
```bash
./build/SmartCrop
```

### 5. Optional settings (environment variables)
```bash
export SCRS_AI_URL="http://127.0.0.1:8080/v1/chat/completions"   # AI server (this is the default)
export SCRS_DESKTOP_NOTIFY=1                                      # macOS reminder notifications
export SCRS_ADMIN_SETUP_SECRET="a-long-secret-of-16+-chars"        # only for ./build/AdminSetup
```
The AI assistant needs your local Qwen/llama.cpp server running on that address, as before. Every
other module works offline.

### Create the first administrator (only if `users.dat` has no admin yet)
```bash
SCRS_ADMIN_SETUP_SECRET="a-long-secret-of-16+-chars" ./build/AdminSetup
```

---

## Project structure

```
Smart-Crop-Recommended-System-Extended/
├── main.cpp, AIService.*            original files with small, additive integration changes
├── *.cpp / *.h                      other original sources (unchanged)
├── crops.dat, users.dat, ...        original data (preserved)
├── data/agriculture/                knowledge base (JSON)
│   ├── crop_profiles.json           26 bilingual crop profiles  (generated by tools/build_knowledge.py)
│   ├── fertilizer_guides.json       cited fertilizer guides
│   ├── fertilizer_products.json     product grades and purposes
│   └── crop_diseases.json, dae_sources.json ...   original files
├── data/app/                        runtime user data (created on first use, owner-only permissions)
├── data/templates/                  CSV template for price import
├── platform/
│   ├── core/        Core.*          dates, Bangladesh seasons, land units, atomic JSON storage, logging, quality labels
│   ├── knowledge/   KnowledgeBase.* loads and validates the knowledge base, links profiles to crops.dat
│   ├── modules/     Advisors.*      calendar, fertilizer, irrigation
│   │                Market.*        market prices, marketplace
│   │                Planners.*      family planner, land planner
│   │                Reminders.*     reminders, desktop notifier, backup/restore
│   ├── ai/          PlatformAIContext.*   AI context builder
│   └── ui/          PlatformMenus.*  console menus for all modules
├── tests/platform_tests.cpp         384 automated checks
├── tools/build_knowledge.py         source of the knowledge-base JSON (edit here, then `make knowledge`)
├── docs/                            audit, features, migration/backup, testing report
├── CMakeLists.txt, Makefile
```

## Documentation
* [docs/AUDIT_AND_PLAN.md](docs/AUDIT_AND_PLAN.md): initial audit, architecture, phase-by-phase log
* [docs/FEATURES.md](docs/FEATURES.md): how to use each module
* [docs/DATABASE_MIGRATION_BACKUP.md](docs/DATABASE_MIGRATION_BACKUP.md): data files, migration, backup and restore
* [docs/TESTING_REPORT.md](docs/TESTING_REPORT.md): what was tested and the results

## Known limitations
1. **Terminal application.** The original project has a console UI, not a graphical framework.
   The new modules use the same console style, so there is no windowed GUI. Charts are ASCII bars.
2. **Agronomic data needs expert review.** Crop profiles, schedules, seed rates and yields are compiled
   general guidance, labelled as such. An agronomist should verify them before the app is promoted
   as authoritative. Only 26 of the 137 crops have detailed profiles. The rest show their basic database ranges.
3. **Fertilizer doses** cover 4 crops with citations, and wheat is marked conflicting. The rest need the DAE online
   service or a soil test. The mustard figure comes from a lower-confidence secondary source, and the app says so.
4. **No live market-price feed.** There is an extension point (`PriceProvider`), but no legally accessible,
   documented API was configured. Prices come from CSV/JSON imports.
5. **No online payments.** Orders are cash on delivery or arranged with the seller. The marketplace is single-machine:
   buyers and sellers must use the same installation and data folder. It is not a networked web service.
6. **Irrigation advice** without a moisture reading uses rule-of-thumb rainfall thresholds and is labelled ESTIMATE.
   There is no weather API.
7. **Notifications** fire while the app is running (at login and from the reminders menu). There is no background daemon.
8. Bengali appears in crop names and section titles. Menus and long text are in English.
9. The age safeguard is a self-declaration (18+ or guardian consent), not identity verification.
10. The app tracks the **standard 33-decimal bigha**. You enter other regional sizes each time; they are not stored per user.
11. The app was built and tested on Linux with GCC 13 and with Clang + libc++ (the macOS standard library),
    but not on a physical Mac. The macOS-only notification path (`osascript`) is untested.

## Original project protection
* The original ZIP and extracted folder were never modified. Development happened only in this copy.
* `docs/original_inventory.sha256` lists SHA-256 hashes of all 43 original files, taken before development.
  The hashes were re-verified after development: 43/43 identical.
* In this copy, 4 original files were changed for integration: `main.cpp`, `AIService.cpp`, `AIService.h`, `.gitignore`.
  The stale macOS binaries (`SmartCrop`, `AdminSetup`, `ImportCrops`) were removed because the build regenerates them.
  Every other original file is byte-identical.
