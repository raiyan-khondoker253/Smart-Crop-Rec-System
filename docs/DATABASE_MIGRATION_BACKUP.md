# Database, Migration and Backup

## Data files

| File | Owner | Format | Permissions | Created |
|------|-------|--------|-------------|---------|
| `users.dat` | original | binary SCRS_USERS_V1 | as original | existing |
| `crops.dat` | original | text SCRS_CROPS_V2 | as original | existing |
| `history.dat`, `favorites.dat` | original | text | as original | existing |
| `data/agriculture/crop_profiles.json` | platform knowledge | JSON array | 644 | shipped (generated) |
| `data/agriculture/fertilizer_guides.json`, `fertilizer_products.json` | platform knowledge | JSON array | 644 | shipped |
| `data/app/market_prices.json` | price database | JSON array | 644 | first price saved |
| `data/app/marketplace.json` | profiles, listings, orders | JSON object | **600** | first marketplace save |
| `data/app/reminders.json` | crop plans + reminders | JSON object | **600** | first crop registered |
| `data/app/saved_plans.json` | saved garden/land plans | JSON array | **600** | first plan saved |
| `logs/platform.log` | error/info log | text | **600** | first log entry |

Each JSON save writes `file.tmp`, copies the previous version to `file.bak`, then renames, so a crash
never leaves a half-written file. If a JSON file is damaged, that module reports a warning at start-up
(visible under *Platform Administration → 4. Platform data status*). The damaged file is left untouched for you to restore.

## Migration from the original project
No conversion is needed. The original data files are read as they are.
1. Copy your current `users.dat`, `crops.dat`, `history.dat` and `favorites.dat` into the Extended folder
   (the Extended copy already contains the versions from your ZIP).
2. Start `./build/SmartCrop` from the Extended folder. `data/app/` is created automatically when you first use a module.
3. Admin crops added later in the original app work too: profiles link to `crops.dat` by crop name.

## Editing the knowledge base
Edit `tools/build_knowledge.py`, then run `make knowledge` (or `python3 tools/build_knowledge.py`) and restart.
The loader validates every record and skips invalid ones with a warning. To mark a record as verified after
an expert check, change its `"quality"` to `"verified"` and add the source.

## Importing market prices
CSV header (template in `data/templates/`):
```
crop,market,district,price_min,price_max,unit,price_type,date,time,source
```
`unit`: kg | maund | quintal | tonne | piece | hali | dozen. `price_type`: retail | wholesale | farmgate.
`date`: YYYY-MM-DD (not in the future). `source` is required. Duplicates (same crop, market, date, unit and type)
are skipped, and invalid rows are reported with their line numbers. JSON import takes an array of objects with the same keys.

## Backup and restore
*Admin Dashboard → 7. Platform Administration → 3. Backup and restore*
* **Create**: copies `users.dat`, `crops.dat`, `history.dat`, `favorites.dat`, all `data/app/*.json` and the
  knowledge files to `backups/YYYYMMDD-HHMMSS/` with a `manifest.json`. The folder is owner-only, and the last 30 backups are kept.
* **Restore**: a safety backup of the current data is created first, then only allow-listed files from the
  manifest are copied back. Restart the application afterwards.

Manual backup from Terminal (app closed):
```bash
cd ~/path/to/Smart-Crop-Recommended-System-Extended
tar czf ~/scrs-backup-$(date +%Y%m%d).tgz users.dat crops.dat history.dat favorites.dat data
```
