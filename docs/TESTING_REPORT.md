# Testing Report

Date: 2026-12-02 · Environment: Ubuntu 24.04 (x86-64), GCC 13.3, Clang + libc++ (macOS standard library),
libsodium 1.0.18, libcurl 8.5, nlohmann/json 3.11.3. **Not run on a physical Mac**; see the macOS note at the end.

## Summary

| Check | Result |
|-------|--------|
| Original project compiles (baseline, before changes) | ✅ no errors or warnings |
| Extended build, CMake Release, GCC `-Wall -Wextra` | ✅ no errors or warnings |
| Extended build, Clang + libc++ `-Wall -Wextra -Wshadow` | ✅ no errors or warnings |
| Automated tests (`platform_tests`), GCC | ✅ **384 passed, 0 failed** |
| Automated tests, Clang + libc++ | ✅ 384 passed, 0 failed |
| Automated tests under AddressSanitizer + UndefinedBehaviorSanitizer | ✅ 384 passed, no sanitizer reports |
| Scripted end-to-end console sessions (3 sessions, one under ASan/UBSan) | ✅ see below |
| Original project integrity (SHA-256, 43 files, and a fresh extraction of the uploaded ZIP) | ✅ 43/43 identical |

## Automated tests by module (`tests/platform_tests.cpp`)

| Section | What is verified |
|---------|------------------|
| Dates | Leap years, invalid dates, round trips, year rollover, weekday, Bangladesh season boundaries (15/16 Oct) |
| Land units | acre↔decimal↔hectare, standard bigha = 33 decimal, regional bigha (52), katha = 1/20 bigha, maund = 37.3242 kg |
| Storage | Atomic save + `.bak`, owner-only permissions, **damaged JSON is not overwritten**, missing file fallback |
| Knowledge base | 26 profiles load with zero warnings; every profile links to a `crops.dat` record; Bengali lookup; filters |
| Calendar | Windows crossing New Year (Boro), harvest months, wheat CRI irrigation date from a real sowing date, stage lookup |
| Fertilizer | Boro dose scaled to 1 ha and 33 decimals; **wheat (conflicting) and lentil (no data) produce no dose**; pH outside range warns; nutrient→product conversion |
| Irrigation | CRI stage + no rain → irrigate; rain → not needed; heavy rain → waterlogging warning; measured low/high moisture; potato stop-irrigation; rice flowering |
| Market prices | Duplicate, future date, missing source and min>max rejected; maund→kg average; LIVE/RECENT/MANUAL/OUTDATED; CSV import with bad rows; JSON import; **CSV formula-injection neutralised**; unconfigured API returns an error, never data |
| Marketplace | Profile required; phone validation; seed/fertilizer compliance; **pesticide names blocked (English and Bengali)**; ownership; own-listing order blocked; age confirmation; stock limit; **seller phone hidden until an order exists**; state machine; stock reserve/release; sold-out; persistence; file permissions |
| Family planner | Area never exceeds plantable space; container-only crops on rooftop/balcony; onions share trays; requirement = 4 × 0.4 kg × 120 d; **no cost without user prices**; regeneration with more space |
| Land planner | 5 acre = 2.0234 ha; allocation ≤ land; >100% rejected; rain-fed excludes Boro; user crops and shares; price from database; **profit only when cost is given**; 3 bigha = 0.99 acre |
| Reminders | Schedule from planting date; past tasks marked; due/overdue; **user isolation** (other users can neither see nor modify); shift; custom; reschedule; invalid unit/date; persistence; archive |
| AI context | Contains user plans, quality labels and dated prices; **never contains seller phone numbers**; bounded size; wheat shows `[SOURCES CONFLICT]` |
| Backup | Create, restore with safety backup, path traversal (`../etc`) rejected |
| Original features (regression) | Recommendation engine ranks Rice first for clay/pH 6/28 °C/200 mm/70%; invalid input rejected; sign-up rules (12+ chars, duplicates, username), login, password change persisted |

## End-to-end console sessions
Real `SmartCrop` binary, keyboard input piped in, run in scratch folders (never on your data), with `SCRS_TODAY=2026-12-02`.

1. **Farmer session:** sign up → login → calendar (December activities, wheat schedule from 2026-11-20) →
   Boro fertilizer for 33 decimals (published-reference table with source URL) → lentil (correctly "not available") →
   Bengali search `গম` → garden plan for a family of 4 on a 30 m² rooftop (coverage 18–36%, labelled estimate) →
   land plan for 5 acres in Rabi → crop registration for reminders → marketplace profile → **pesticide listing refused** →
   price search with no data ("never invents prices") → AI assistant with no server running (graceful error) → exit.
2. **Two users + admin:** seller lists potatoes in maunds → buyer sees "phone shared after order", places an order →
   seller sees the buyer's contact and accepts (stock reserved) → admin (created via `AdminSetup` on a pseudo-terminal)
   imports a CSV, views the moderation list, creates a backup, checks status → buyer sees prices labelled
   RECENTLY UPDATED / OUTDATED and the per-kg comparison (1,050 BDT/maund → 28.13 BDT/kg).
3. Session 1 replayed against an ASan/UBSan build: no memory errors.

### Issues found during testing and fixed
| Issue | Fix |
|-------|-----|
| Garden plan suggested 262 separate onion containers | Closely spaced crops now share 50×50 cm trays (21 trays); regression test added |
| Single-value doses displayed as "76.0-76.0" | Ranges collapse to one value when min = max |
| Cow-dung dose in the land plan lacked its unit (tonnes) | Unit-aware display (t / kg) |
| "Maize (Rabi)" name was misleading in Kharif-I suggestions | Renamed "Maize"; the Rabi duration is in the note |
| Two test expectations were wrong (mustard day 30 is inside a critical window; the original requires 12-character passwords) | Tests corrected; the app behaviour was right |

## Not tested / limitations of testing
* No physical macOS run. The Clang + libc++ build is the closest available check of macOS compatibility.
  The `osascript` notification path is macOS-only and untested here.
* The AI assistant was tested only for building context and handling connection failure. No language model was running,
  so answer quality could not be evaluated.
* The agronomic content was not reviewed by an agronomist; this is why it carries the labels described in the README.

## How to re-run
```bash
cmake -S . -B build && cmake --build build -j && ./build/platform_tests
```
