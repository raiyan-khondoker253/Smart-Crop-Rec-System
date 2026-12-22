# Feature Guide

Log in as a normal user and choose **10. Smart Agriculture Platform**. You can select a crop by its number,
English name or Bengali name (e.g. `গম`). Dates use `YYYY-MM-DD`, or type `today`.

## 1. Farming Calendar (কৃষি ক্যালেন্ডার)
* **This month / another month**: seedbed sowing, transplanting, sowing and expected harvest activities.
* **Complete schedule for a crop**: windows, growth stages (English + Bengali) and every task dated from
  *your* planting/transplanting date. If you leave the date blank, the next suggested date is used.
* **My upcoming activities**: your registered crops for the next 30 days.
* **Season overview**: which crops belong to Rabi, Kharif-I and Kharif-II.
Seasons follow Bangladesh convention: Rabi mid-Oct to mid-Mar, Kharif-I mid-Mar to mid-Jul, Kharif-II mid-Jul to mid-Oct.

## 2. Fertilizer Recommendations (সার সুপারিশ)
* **Crop recommendation**: the per-hectare dose and the amount for your area, the application schedule, the source and its URL.
  Wheat shows the conflicting published values and no single dose. Crops without a cited dose show `[NOT AVAILABLE]`.
* **Soil-test conversion**: enter N, P, K, S, Zn, B (kg/ha) from your soil-test report and get urea, TSP, MoP,
  gypsum, zinc sulphate and boric acid amounts for your land.
* **Soil pH check**: classifies the pH and compares it with the crop's range in `crops.dat`. Lime is recommended only via a soil test.
* **Fertilizer guide**: purpose and nutrient grade of each product.

## 3. Smart Irrigation (সেচ সহায়ক)
Choose a registered crop or enter a crop and planting date. Moisture, rainfall and temperature are optional inputs.
The result is one of: IRRIGATE NOW / WITHIN 2–3 DAYS / NOT NEEDED / CHECK FIELD / STOP-DRAIN,
labelled `[MEASURED]` if you entered a moisture-meter reading, otherwise `[ESTIMATE]`. It also shows reasons,
under- or over-watering warnings, the next critical stage and water-saving tips. Rice uses standing-water/AWD logic.

## 4. Market Prices (বাজার দর)
Search, latest per market, compare per kg (maund converted at 37.3242 kg), and a history chart.
Freshness: **LIVE** (API, ≤ 1 day), **RECENTLY UPDATED** (≤ 7 days), **MANUALLY UPDATED** (entered by admin, ≤ 14 days),
**OUTDATED** (> 14 days).
Admin: add manually, import CSV/JSON (template: `data/templates/market_prices_template.csv`), export CSV,
"sync from API" (reports *not configured*). Every record must name its source; future dates are rejected.

## 5. Agricultural Marketplace (কেনা-বেচা)
1. Complete **My marketplace profile** (name, district, phone, 18+/guardian confirmation).
2. **Sell**: create a listing (category, name, description, unit: kg/maund/packet..., price, quantity, district,
   harvest info, image path/URL). Seeds and fertilizer need a "registered product in sealed packaging" confirmation.
   Listings that mention pesticides or hazardous chemicals (English or Bengali) are refused.
3. **Buy**: browse with keyword, category, district or maximum price, then order. The seller's phone is shown only after you order.
4. **Order flow**: pending → accepted (stock reserved) → ready → completed. A buyer can cancel pending or accepted orders,
   and a seller can reject. Cancelling releases reserved stock.
5. **Transaction history** totals completed orders. Payment happens outside the app (cash on delivery); online
   payment is not integrated.
Admin moderation can remove any listing.

## 6. Crop Encyclopedia (ফসল বিশ্বকোষ)
26 profiles with all 20 requested fields. Fields that aren't available are labelled (e.g. cultivation cost).
Search in English or Bengali, browse by category, filter by season or soil, compare two crops,
and list the 113 database crops that have only basic ranges.

## 7. Family Sustainability Planner (পারিবারিক বাগান)
Choose a family size (1–2, 3–5, 6–10, custom) and a space (rooftop, backyard, small garden, balcony, custom area).
The plan lists crops that can be planted now or within 45 days, with the area per crop, number of plants or containers,
seed notes, growing medium, organic fertilizer, water, planting and harvest dates, and estimated production.
The sustainability analysis compares production with the household need, using the WHO guideline of at least
400 g of fruit and vegetables per person per day over 120 days. You can change the area or family size and regenerate,
save the plan, or register a crop for reminders. Setup cost is calculated only if you enter local prices.

## 8. Land-Based Crop Planning (জমি পরিকল্পনা)
Enter the area in decimal, katha, bigha (regional size adjustable, default 33 decimal), acre, hectare or m², plus
soil type, pH, irrigation, district, season and number of crops. Crops are ranked by suitability; crops that need
irrigation you don't have are excluded. You can pick crops yourself and set percentages (the total can never
exceed 100%). Each crop shows its area, seed, fertilizer, irrigation, production, duration, cost (your figure),
value (your price or the price database) and profit/loss. Rotation ideas are given for the other seasons.
The unit converter is a separate option.

## 9. Farming Reminders (রিমাইন্ডার)
Register a crop with its planting date, area, method and variety, and a schedule is generated from the crop profile.
Tasks dated before registration are kept as "past". Views: dashboard (overdue / today / next 7 days),
daily, weekly, and per crop. Actions: done, cancel, reschedule, custom reminder, shift a crop's whole schedule
(±60 days), archive. The login dashboard shows today's tasks. With `SCRS_DESKTOP_NOTIFY=1` a macOS notification
is sent once per login (`osascript`; on Linux `notify-send`).

## AI assistant
User dashboard → **2. AI Agriculture Assistant**. Questions such as "When should I irrigate my potato?",
"What can I plant on my rooftop?", "Which crops are in the marketplace?" or "Fertilizer for wheat?" now get
platform data: this month's activities, profiles of the crops you mention, your crop plans and reminders,
marketplace listings and dated prices. All of it is labelled, and seller phone numbers are never sent to the AI.
The model is instructed not to invent prices or doses.
