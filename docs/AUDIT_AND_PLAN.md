# Phase 1–2: Project Audit, Architecture and Phase Log

## 1. Original project inventory
43 files (inventory with SHA-256 hashes: `docs/original_inventory.sha256`).

| Area | Files | Notes |
|------|-------|-------|
| Entry point / UI | `main.cpp` (1,252 lines) | Console menus: sign-up/login, user dashboard (9 items), admin dashboard (6 items) |
| Authentication | `AuthManager`, `UserRepository`, `PasswordHasher`, `User.h`, `AdminSetup.cpp` | Argon2id via libsodium; binary `users.dat` (SCRS_USERS_V1); 12–128 character passwords; roles USER/ADMIN |
| Crops | `CropManager`, `Crop.h`, `crops.dat` (SCRS_CROPS_V2, 137 crops), `bangladesh_137_crops.csv`, `ImportCrops.cpp` | Validated text records; season/fertilizer/growthDays fields empty for all crops |
| Recommendation | `RecommendationEngine` | Weighted 0–100 score: soil type 20%, pH, temperature, rainfall, moisture; top-N ranking |
| History/Favorites | `HistoryManager`, `FavoritesManager` | Per-user files, newest 20 kept |
| AI | `AIService`, `knowledge/KnowledgeRetriever` | libcurl → local Qwen at `127.0.0.1:8080`; retrieves only `verification_status == verified` JSON records |
| Knowledge data | `data/agriculture/*.json` | `crop_diseases.json` 9 rice records; `dae_sources.json` 6; `crops.json`, `fertilizers.json`, `crop_medicines.json`, `dae_offices.json` empty |

Baseline build: compiled cleanly with `g++ -std=c++17 -Wall -Wextra` (no warnings).

## 2. Audit findings

**Strengths to reuse:** strong password hashing, careful file validation, temp-file saves, a
"verified only" retrieval policy for the AI, clean separation of engine and UI.

**Limitations and issues found**
1. The project has a terminal UI, not a GUI framework. Extending it means adding console menus.
2. No build file (Makefile/CMake), README or tests existed.
3. The AI endpoint was hard-coded (`127.0.0.1:8080`).
4. In `crops.dat`, `season`, `fertilizer` and `growthDays` are empty for all 137 crops, and most soil types are
   "Loam". That data cannot drive a calendar or fertilizer module, so new structured data was needed.
5. Four of the six knowledge JSON files are empty arrays. Disease data covers rice only.
6. Compiled macOS binaries (`SmartCrop`, `AdminSetup`, `ImportCrops`), `users.dat` with password hashes, and
   `*.backup` files are inside the repository even though `.gitignore` lists them.
7. Every AI request sends the whole 137-crop database, which makes prompts large. Kept as-is to preserve behaviour.
8. All paths are relative to the working directory, so the app must be started from the project folder (documented).
9. `AIService.cpp` defines a global `pauseScreen()` overload. It's harmless, but worth noting for future refactoring.

No functional bugs were found in the original authentication or recommendation logic. Regression tests now cover both.

## 3. Architecture

```
main.cpp ──(dashboard item 10 / admin item 7)──► platform/ui/PlatformMenus
                                                     │
            ┌────────────────────────────────────────┼─────────────────────────────┐
            ▼                    ▼                   ▼                    ▼        ▼
   modules/Advisors     modules/Market      modules/Planners    modules/Reminders  ai/PlatformAIContext
  (calendar, fert.,    (prices,             (family, land)      (reminders,        (context for AIService)
   irrigation)          marketplace)                             notifier, backup)
            └───────────────┬────────────────────────┴────────────┬────────────────┘
                            ▼                                     ▼
                 knowledge/KnowledgeBase ◄── crops.dat (CropManager, reused for pH/temp/moisture ranges)
                            ▼
                     core/Core (dates, seasons, units, JsonStore, Log, Quality labels)
```

Design principles:
* **Pure logic modules without console I/O**, so all of them are unit-tested. The UI is a thin layer.
* **Reuse, don't duplicate.** Profiles link to `crops.dat` records by name (`crop_db_name`), so pH,
  temperature and moisture ranges come from the original database.
* **Ownership checks inside the services** (not only in the UI). Every reminder, plan, listing and order
  operation takes the acting user's id and role.
* **Atomic saves.** Write `.tmp`, keep the previous file as `.bak`, then rename. Private files get permission 0600.
  A damaged JSON file is never silently overwritten; loading reports an error instead.
* **Quality labels everywhere.** See `scrs::Quality` in `platform/core/Core.h`.

### Data model / relationships
* `users.dat` user `id` is the key used by `marketplace.json` (profiles, listings.seller_id, orders.buyer_id/seller_id),
  `reminders.json` (plans.user_id, reminders.user_id/plan_id) and `saved_plans.json` (user_id).
* `crop_profiles.json.id` is referenced by `reminders.json` plans (`profile_id`), fertilizer guides (`profile_id`)
  and land plans. `crop_db_name` links to `crops.dat`.
* Orders reference listings. Accepting an order reserves stock, and cancelling releases it.

## 4. Phase log

| Phase | Work | Files created / modified | Tests |
|-------|------|--------------------------|-------|
| 1 | Inventory + hashes, protected copy, baseline compile, audit | `docs/original_inventory.sha256` | original compiles |
| 2 | Architecture, core utilities, storage, data-quality model | `platform/core/Core.{h,cpp}` | dates, seasons, units, storage (29 checks) |
| 3 | Farming calendar | `platform/modules/Advisors.*`, `tools/build_knowledge.py`, `data/agriculture/crop_profiles.json`, `platform/knowledge/KnowledgeBase.*` | windows across New Year, harvest months, dated schedule |
| 4 | Fertilizer recommendations | `Advisors.*`, `fertilizer_guides.json`, `fertilizer_products.json` | scaling, conflicting → no dose, unavailable → no dose, pH, nutrient conversion |
| 5 | Smart irrigation | `Advisors.*` | measured vs estimate, critical stages, heavy rain, stop/drain |
| 6 | Market prices | `platform/modules/Market.*`, `data/templates/market_prices_template.csv` | validation, duplicates, freshness, CSV/JSON import, formula-injection-safe export |
| 7 | Marketplace | `Market.*` | profiles, restricted products, compliance, ownership, order state machine, stock, contact privacy |
| 8 | Crop encyclopedia | `KnowledgeBase.*`, `PlatformMenus.cpp` | search (EN/BN), filters, linking to crops.dat |
| 9 | Family planner | `platform/modules/Planners.*` | area limits, containers, coverage, cost only with user prices |
| 10 | Land planner | `Planners.*` | unit conversion incl. regional bigha, ≤100% allocation, irrigation exclusions, profit only with cost |
| 11 | Reminders | `platform/modules/Reminders.*` | generation from planting date, isolation, shift, reschedule, archive, backup/restore |
| 12 | UI + AI | `platform/ui/PlatformMenus.*`, `platform/ai/PlatformAIContext.*`; **modified** `main.cpp`, `AIService.{h,cpp}` | AI context content and privacy; e2e console sessions |
| 13 | Testing & optimisation | `tests/platform_tests.cpp`, sanitizer and clang/libc++ builds; fixes found in e2e review | 384/384 |
| 14 | Docs & build | `README.md`, `docs/*`, `CMakeLists.txt`, `Makefile`, `.gitignore` | clean build, original integrity verified |

### Changes to original files (in the Extended copy only)
* `main.cpp`: include the platform header; create `scrs::Platform` once in `main()`; user dashboard gets item
  **10. Smart Agriculture Platform** plus a reminder banner; admin dashboard gets item **7. Platform Administration**;
  the AI assistant passes a platform-context provider. All original menu numbers are unchanged.
* `AIService.h/.cpp`: new `startChat` overload with a per-question context provider. The original overload
  still exists and behaves as before. The endpoint can be overridden with `SCRS_AI_URL`.
* `.gitignore`: ignores build output, logs, backups and per-user platform data.
