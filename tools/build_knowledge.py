#!/usr/bin/env python3
"""Builds data/agriculture/crop_profiles.json, fertilizer_guides.json and
fertilizer_products.json for the Smart Agriculture Platform.

DATA-QUALITY POLICY
-------------------
* Crop profiles are "compiled_reference": general Bangladesh guidance
  compiled for this app. They are NOT individually verified and the app
  labels them that way. An agronomist should review them; change a record's
  "quality" to "verified" only after checking it against the cited source.
* Fertilizer doses are included ONLY where a published figure was found, with
  the citation. Crops without a cited dose deliberately have none.
* No prices or cultivation costs are included (they change and must come from
  real, dated market data).

Run:  python3 tools/build_knowledge.py
"""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "data", "agriculture")

GENERAL_SOURCES = [
    "BARI Krishi Projukti Hatboi (Handbook of Agro-technology) - bari.gov.bd",
    "BRRI Adhunik Dhaner Chash - brri.gov.bd",
    "DAE crop production technology pages - dae.gov.bd",
]
REVIEWED = "2026-12-02"
IPM_NOTE = ("Use IPM first: resistant/tolerant varieties, healthy seed, field sanitation, "
            "balanced fertilizer, crop rotation, light/pheromone traps where suitable. "
            "If a pesticide is needed, use only a DAE-registered product, follow its label "
            "dose and pre-harvest interval, and consult the Sub-Assistant Agriculture Officer (SAAO). "
            "This app gives no pesticide doses.")

def stage(name, bn, start, end):
    return {"name": name, "name_bn": bn, "start_day": start, "end_day": end}

def task(day, kind, title):
    return {"day": day, "type": kind, "title": title}

def garden(container, spacing_m2, litres, per_plant=None, per_m2=None, spaces=None, note=""):
    g = {"container_friendly": container, "spacing_m2_per_plant": spacing_m2,
         "container_litres": litres, "space_types": spaces or [], "note": note,
         "quality": "estimate"}
    if per_plant: g["yield_kg_per_plant"] = per_plant
    if per_m2: g["yield_kg_per_m2_per_cycle"] = per_m2
    return g

P = []

def profile(**kw):
    base = {
        "quality": "compiled_reference",
        "sources": GENERAL_SOURCES,
        "last_reviewed": REVIEWED,
        "cultivation_cost": None,  # deliberately unavailable - no verified data
        "disease_management": IPM_NOTE,
        "home_garden": None,
        "seed_rate_kg_per_ha": None,
        "critical_irrigation": [],
    }
    base.update(kw)
    P.append(base)

# ------------------------------------------------------------------ cereals
profile(id="RICE_BORO", crop_db_name="Rice", name_en="Rice (Boro)", name_bn="বোরো ধান",
    category="Cereal", seasons=["Rabi"], soil_types=["Clay", "Clay Loam", "Silty Clay Loam"],
    temperature="Seedbed cold injury below ~15 C; grows well about 20-35 C",
    rainfall="Dry-season crop; almost fully irrigated",
    water_demand="very_high",
    water_requirement="Highest irrigation demand of all Bangladesh field crops. Keep 2-5 cm standing water after recovery; Alternate Wetting and Drying (AWD) saves water.",
    seed_selection="Certified BRRI/BINA seed of a recommended Boro variety; float test in salt/water to remove light seed; soak 24 h and incubate 48 h before seedbed sowing.",
    land_preparation="Puddle by 2-3 ploughings and laddering; level well so water stands evenly.",
    sowing_method="Raise seedlings in a wet seedbed; transplant 35-45 day old seedlings, 2-3 per hill, about 20 x 15 cm.",
    seed_rate_kg_per_ha=[25, 30],
    anchor="transplanting", sowing_window={"start": [11, 15], "end": [12, 15]},
    transplant_window={"start": [12, 15], "end": [2, 5]},
    duration_days=[100, 120], duration_note="Days from transplanting to maturity; whole crop incl. seedbed about 140-160 days depending on variety.",
    irrigation="Keep 2-5 cm water from recovery to dough stage; AWD: re-flood when water drops about 15 cm below soil surface (use a perforated pipe). Never let field dry at flowering. Drain 10-15 days before harvest.",
    critical_irrigation=[{"day": 50, "label": "Panicle initiation - do not let field dry"},
                         {"day": 75, "label": "Flowering - keep standing water"}],
    growth_stages=[stage("Seedling recovery", "চারা প্রতিষ্ঠা", 0, 10), stage("Tillering", "কুশি গজানো", 10, 45),
                   stage("Panicle initiation / booting", "কাইচথোড়", 45, 70), stage("Flowering", "ফুল আসা", 70, 85),
                   stage("Grain filling", "দানা পুষ্ট হওয়া", 85, 105), stage("Maturity", "পরিপক্বতা", 105, 120)],
    tasks=[task(-40, "seed_prep", "Seed soaking, incubation and seedbed sowing (approx. 35-45 days before transplanting)"),
           task(0, "sowing", "Transplant seedlings"), task(0, "fertilizer", "Basal fertilizer at final land preparation (TSP, MoP, Gypsum, ZnSO4)"),
           task(15, "fertilizer", "Urea top-dress 1 of 3 (early tillering) - timing estimated"),
           task(15, "monitoring", "Weed and pest check (stem borer, leaf folder)"),
           task(30, "fertilizer", "Urea top-dress 2 of 3 (active tillering) - timing estimated"),
           task(45, "fertilizer", "Urea top-dress 3 of 3 (5-7 days before panicle initiation) - timing estimated"),
           task(45, "monitoring", "Check for blast, sheath blight and brown planthopper"),
           task(75, "monitoring", "Flowering: keep water standing; check neck blast"),
           task(100, "irrigation", "Stop irrigation / drain field about 10-15 days before harvest"),
           task(110, "harvest", "Harvest when ~80-85% of grains are straw-coloured")],
    pests_diseases=["Blast", "Bacterial leaf blight", "Sheath blight", "Brown planthopper", "Stem borer", "Rice hispa"],
    harvest="Harvest when 80-85% of the panicle grains turn straw coloured (Baishakh-Jaishtha, Apr-May).",
    yield_t_ha=[5.0, 7.5], yield_note="Paddy yield of modern varieties under good management; farm average is lower.",
    storage="Dry paddy to ~12% moisture (grain cracks between teeth) before storage in clean, airtight containers.",
    fertilizer_guide="FERT_RICE_BORO")

profile(id="RICE_AMAN", crop_db_name="Rice", name_en="Rice (T. Aman)", name_bn="আমন ধান",
    category="Cereal", seasons=["Kharif-II"], soil_types=["Clay", "Clay Loam", "Silty Clay Loam"],
    temperature="Monsoon crop; about 20-35 C", rainfall="Mainly rain-fed; supplementary irrigation in dry spells",
    water_demand="high",
    water_requirement="Largely met by monsoon rain; give supplementary irrigation in dry spells, especially at flowering in Sept-Oct.",
    seed_selection="Certified seed of a recommended T. Aman variety for your land type (flood-tolerant 'Sub1' varieties for flash-flood areas, short-duration ones before Rabi crops).",
    land_preparation="Puddle and level; repair bunds to hold rain water.",
    sowing_method="Seedbed in Asar (late Jun-Jul); transplant 25-30 day old seedlings, 2-3 per hill.",
    seed_rate_kg_per_ha=[25, 30],
    anchor="transplanting", sowing_window={"start": [6, 15], "end": [7, 31]},
    transplant_window={"start": [7, 15], "end": [8, 31]},
    duration_days=[90, 110], duration_note="Days from transplanting to maturity; total about 115-145 days by variety.",
    irrigation="Keep 2-5 cm water where possible; supplementary irrigation during drought, especially from panicle initiation to flowering.",
    critical_irrigation=[{"day": 45, "label": "Panicle initiation"}, {"day": 65, "label": "Flowering"}],
    growth_stages=[stage("Seedling recovery", "চারা প্রতিষ্ঠা", 0, 10), stage("Tillering", "কুশি গজানো", 10, 40),
                   stage("Panicle initiation / booting", "কাইচথোড়", 40, 60), stage("Flowering", "ফুল আসা", 60, 75),
                   stage("Grain filling", "দানা পুষ্ট হওয়া", 75, 95), stage("Maturity", "পরিপক্বতা", 95, 110)],
    tasks=[task(-28, "seed_prep", "Seedbed sowing (about 25-30 days before transplanting)"),
           task(0, "sowing", "Transplant seedlings"), task(0, "fertilizer", "Basal fertilizer (TSP, MoP, Gypsum, ZnSO4)"),
           task(15, "fertilizer", "Urea top-dress split 1 - timing estimated"),
           task(30, "fertilizer", "Urea top-dress split 2 - timing estimated"),
           task(40, "fertilizer", "Urea top-dress split 3 - timing estimated"),
           task(30, "monitoring", "Check BLB, sheath blight, stem borer"),
           task(60, "monitoring", "Flowering: protect from drought"),
           task(100, "harvest", "Harvest when ~80% grains are mature")],
    pests_diseases=["Bacterial leaf blight", "Sheath blight", "Blast", "Stem borer", "Brown planthopper"],
    harvest="Kartik-Agrahayan (Nov-Dec), when ~80% of grains are mature.",
    yield_t_ha=[4.0, 5.5], yield_note="Modern T. Aman varieties under good management.",
    storage="Dry to ~12% moisture before storage.", fertilizer_guide="FERT_RICE_AMAN")

profile(id="RICE_AUS", crop_db_name="Rice", name_en="Rice (Aus)", name_bn="আউশ ধান",
    category="Cereal", seasons=["Kharif-I"], soil_types=["Clay Loam", "Loam", "Silty Clay Loam"],
    temperature="Hot pre-monsoon; about 25-35 C", rainfall="Pre-monsoon showers; supplementary irrigation at start",
    water_demand="high",
    water_requirement="Early growth often needs supplementary irrigation; monsoon rain covers later stages.",
    seed_selection="Certified seed of a recommended Aus variety (direct-seeded or transplanted types).",
    land_preparation="Dry ploughing for direct seeding; puddling for transplanted Aus.",
    sowing_method="Direct seeding in lines or broadcast (Mar-Apr), or transplant 20-25 day seedlings.",
    anchor="sowing", sowing_window={"start": [3, 15], "end": [4, 30]},
    duration_days=[95, 115],
    irrigation="Supplementary irrigation in dry spells, especially at panicle initiation and flowering.",
    critical_irrigation=[{"day": 50, "label": "Panicle initiation"}, {"day": 70, "label": "Flowering"}],
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 20), stage("Tillering", "কুশি গজানো", 20, 50),
                   stage("Reproductive", "প্রজনন পর্যায়", 50, 80), stage("Ripening", "পাকা", 80, 110)],
    tasks=[task(0, "sowing", "Sow seed / transplant"), task(0, "fertilizer", "Basal fertilizer at final land preparation"),
           task(20, "monitoring", "Weeding (critical for direct-seeded Aus)"),
           task(25, "fertilizer", "First urea top-dress - timing estimated"),
           task(45, "fertilizer", "Second urea top-dress - timing estimated"),
           task(105, "harvest", "Harvest (Jul-Aug)")],
    pests_diseases=["Stem borer", "Bacterial leaf blight", "Weeds (direct-seeded)"],
    harvest="Srabon (Jul-Aug).", yield_t_ha=[3.0, 4.5], storage="Dry quickly - harvest coincides with rainy season.")

profile(id="WHEAT", crop_db_name="Wheat", name_en="Wheat", name_bn="গম", category="Cereal",
    seasons=["Rabi"], soil_types=["Loam", "Sandy Loam", "Clay Loam"],
    temperature="Needs cool weather; heat during grain filling (above ~30 C) reduces yield - hence timely sowing",
    rainfall="Low rainfall season; irrigated or residual-moisture crop", water_demand="medium",
    water_requirement="Water requirement is only about 25-33% of Boro rice (BARI 1990, as cited in Bangladesh J. Agril. Res.).",
    seed_selection="Certified BWMRI/BARI wheat seed; treat seed with a registered seed-treating fungicide per label; blast-tolerant varieties in blast-prone districts.",
    land_preparation="3-4 ploughings to fine tilth; good drainage.",
    sowing_method="Line sowing (about 20 cm rows) or broadcasting; optimum sowing mid to end November.",
    seed_rate_kg_per_ha=[120, 120],
    anchor="sowing", sowing_window={"start": [11, 15], "end": [11, 30]},
    duration_days=[100, 110],
    irrigation="Commonly advised 3 irrigations: crown root initiation (17-21 days after sowing), booting/heading (~50-55 DAS) and grain filling (~75-80 DAS). The CRI irrigation is the most important.",
    critical_irrigation=[{"day": 19, "label": "Crown Root Initiation (CRI) - most critical"},
                         {"day": 52, "label": "Booting / heading"}, {"day": 77, "label": "Grain filling"}],
    growth_stages=[stage("Germination", "অঙ্কুরোদগম", 0, 10), stage("Crown root initiation & tillering", "মুকুট শিকড় ও কুশি", 10, 45),
                   stage("Booting / heading", "থোড় ও শীষ", 45, 65), stage("Flowering & grain filling", "ফুল ও দানা পুষ্টি", 65, 95),
                   stage("Maturity", "পরিপক্বতা", 95, 110)],
    tasks=[task(-3, "seed_prep", "Seed treatment and final land preparation"), task(0, "sowing", "Sow wheat (line sowing)"),
           task(0, "fertilizer", "Basal fertilizer (see fertilizer module - sources conflict)"),
           task(19, "irrigation", "Irrigation 1 at CRI stage (17-21 DAS)"),
           task(20, "fertilizer", "Urea top-dress with/after CRI irrigation - timing estimated"),
           task(30, "monitoring", "Weeding; check for leaf blight"),
           task(52, "irrigation", "Irrigation 2 at booting/heading"),
           task(55, "monitoring", "Watch for wheat blast at heading (warm humid weather)"),
           task(77, "irrigation", "Irrigation 3 at grain filling"),
           task(105, "harvest", "Harvest when spikes and straw turn golden")],
    pests_diseases=["Wheat blast", "Leaf rust", "Bipolaris leaf blight (spot blotch)", "Aphid"],
    harvest="Falgun-Chaitra (Mar) when straw and spikes turn golden.",
    yield_t_ha=[3.0, 4.5], storage="Dry grain to ~12% moisture; airtight storage to avoid weevils.",
    fertilizer_guide="FERT_WHEAT")

profile(id="MAIZE", crop_db_name="Maize", name_en="Maize", name_bn="ভুট্টা", category="Cereal",
    seasons=["Rabi", "Kharif-I"], soil_types=["Loam", "Sandy Loam", "Clay Loam"],
    temperature="About 18-34 C", rainfall="Rabi maize is irrigated; Kharif maize rain-fed", water_demand="medium",
    water_requirement="Sensitive to water stress at tasselling/silking and to waterlogging at all stages.",
    seed_selection="Fresh hybrid seed every season (saved hybrid seed loses yield).",
    land_preparation="Deep ploughing; fine tilth; drainage channels.",
    sowing_method="Line sowing about 60-75 x 20-25 cm, 1 seed per hill.",
    anchor="sowing", sowing_window={"start": [11, 1], "end": [12, 15]},
    duration_days=[140, 150], duration_note="Rabi maize; Kharif maize matures sooner (about 95-110 days).",
    irrigation="Irrigate at ~knee-high stage, tasselling/silking and grain filling; avoid waterlogging.",
    critical_irrigation=[{"day": 30, "label": "Knee-high / vegetative"}, {"day": 75, "label": "Tasselling-silking (most critical)"},
                         {"day": 100, "label": "Grain filling"}],
    growth_stages=[stage("Emergence", "অঙ্কুরোদগম", 0, 10), stage("Vegetative", "অঙ্গজ বৃদ্ধি", 10, 70),
                   stage("Tasselling & silking", "মোচা ও সিল্ক", 70, 90), stage("Grain filling", "দানা পুষ্টি", 90, 130),
                   stage("Maturity", "পরিপক্বতা", 130, 150)],
    tasks=[task(0, "sowing", "Sow maize"), task(0, "fertilizer", "Basal fertilizer"),
           task(30, "irrigation", "Irrigation (knee-high stage)"), task(30, "monitoring", "Check fall armyworm in whorls"),
           task(35, "fertilizer", "Urea side-dressing - timing estimated"),
           task(75, "irrigation", "Irrigation at tasselling/silking"),
           task(100, "irrigation", "Irrigation at grain filling"), task(145, "harvest", "Harvest when husks dry and black layer forms")],
    pests_diseases=["Fall armyworm", "Turcicum leaf blight", "Stem rot", "Cob borer"],
    harvest="Chaitra-Baishakh (Apr-May) for Rabi maize when husks dry.", yield_t_ha=[7.0, 10.0],
    yield_note="Hybrid maize under good management.", storage="Dry grain to ~12-13% moisture; protect from aflatoxin moulds.")

# ------------------------------------------------------------------ tubers
profile(id="POTATO", crop_db_name="Potato", name_en="Potato", name_bn="আলু", category="Tuber",
    seasons=["Rabi"], soil_types=["Sandy Loam", "Loam"],
    temperature="Cool nights favour tuber formation; about 15-25 C", rainfall="Dry season; irrigated", water_demand="medium",
    water_requirement="Frequent light irrigations; avoid waterlogging (tuber rot).",
    seed_selection="Certified disease-free seed tubers (BADC/BARI); medium tubers about 30-50 g; 1.5-2.0 t seed per hectare.",
    land_preparation="Deep, friable soil; 4-5 ploughings; ridges/furrows.",
    sowing_method="Plant whole tubers about 60 x 25 cm (cut tubers about 45 x 15 cm); earth up at top-dress time.",
    seed_rate_kg_per_ha=[1500, 2000],
    anchor="planting", sowing_window={"start": [11, 15], "end": [11, 30]},
    duration_days=[90, 100],
    irrigation="BARI guidance cited in Bangladesh J. Agril. Res.: irrigate within 20-25 days and 40-45 days of planting; further irrigation around 60-65 days is commonly advised. Stop about 10 days before harvest.",
    critical_irrigation=[{"day": 22, "label": "Stolon initiation (20-25 DAP)"}, {"day": 42, "label": "Tuber initiation (40-45 DAP)"},
                         {"day": 62, "label": "Tuber bulking (60-65 DAP)"}],
    growth_stages=[stage("Sprouting & emergence", "অঙ্কুরোদগম", 0, 20), stage("Vegetative / stolon", "অঙ্গজ বৃদ্ধি", 20, 40),
                   stage("Tuber initiation", "কন্দ গঠন শুরু", 40, 55), stage("Tuber bulking", "কন্দ বৃদ্ধি", 55, 85),
                   stage("Maturity / haulm killing", "পরিপক্বতা", 85, 100)],
    tasks=[task(-2, "seed_prep", "Prepare sprouted seed tubers; final land preparation"), task(0, "sowing", "Plant seed tubers"),
           task(0, "fertilizer", "Basal: cow dung, TSP, MoP, gypsum, ZnSO4, boron and half urea"),
           task(22, "irrigation", "Irrigation 1 (20-25 DAP)"),
           task(33, "fertilizer", "Remaining half urea + earthing up (32-35 DAP)"),
           task(35, "monitoring", "Late blight watch in foggy/cold weather"),
           task(42, "irrigation", "Irrigation 2 (40-45 DAP)"), task(62, "irrigation", "Irrigation 3 (60-65 DAP) - estimated"),
           task(85, "irrigation", "Stop irrigation; cut haulms about 7-10 days before harvest"),
           task(95, "harvest", "Harvest in dry weather; cure tubers in shade")],
    pests_diseases=["Late blight", "Common scab", "Aphid (virus vector)", "Cutworm", "Bacterial wilt"],
    harvest="Falgun (Feb-Mar), 90-100 days after planting.", yield_t_ha=[25.0, 35.0],
    storage="Cure in shade 7-10 days, sort damaged tubers; store in cold storage or well-ventilated dark place.",
    fertilizer_guide="FERT_POTATO",
    home_garden=garden(True, 0.15, 25, per_plant=[0.4, 0.8], spaces=["rooftop", "backyard", "small_garden"],
                       note="Grow bags of ~25 L; use certified seed tubers."))

# ------------------------------------------------------------------ oilseed / pulses / fibre
profile(id="MUSTARD", crop_db_name="Mustard", name_en="Mustard", name_bn="সরিষা", category="Oilseed",
    seasons=["Rabi"], soil_types=["Loam", "Sandy Loam", "Clay Loam"],
    temperature="Cool dry weather; about 15-25 C", rainfall="Low; residual moisture", water_demand="low",
    water_requirement="Often grown on residual moisture; 1-2 irrigations improve yield.",
    seed_selection="Short-duration varieties (e.g. BARI Sarisha-14) fit between T. Aman and Boro.",
    land_preparation="Fine tilth with 3-4 ploughings.", sowing_method="Broadcast or line sowing (about 30 cm rows).",
    seed_rate_kg_per_ha=[8, 10],
    anchor="sowing", sowing_window={"start": [10, 15], "end": [11, 15]}, duration_days=[80, 95],
    irrigation="If soil is dry: irrigate before flowering (about 25-30 DAS) and at siliqua (pod) formation (about 50-55 DAS).",
    critical_irrigation=[{"day": 27, "label": "Pre-flowering"}, {"day": 52, "label": "Siliqua formation"}],
    growth_stages=[stage("Emergence & rosette", "অঙ্কুরোদগম", 0, 25), stage("Flowering", "ফুল আসা", 25, 50),
                   stage("Siliqua formation & filling", "শুঁটি গঠন", 50, 75), stage("Maturity", "পরিপক্বতা", 75, 95)],
    tasks=[task(0, "sowing", "Sow mustard"), task(0, "fertilizer", "Basal: half urea + all other fertilizers"),
           task(15, "monitoring", "Thin plants and weed"), task(27, "irrigation", "Irrigation before flowering (if dry)"),
           task(30, "fertilizer", "Top-dress remaining half urea (~30 DAS)"),
           task(35, "monitoring", "Check aphids and Alternaria blight"),
           task(52, "irrigation", "Irrigation at pod formation (if dry)"),
           task(85, "harvest", "Harvest when ~80% of pods turn straw coloured")],
    pests_diseases=["Aphid", "Alternaria blight", "Sclerotinia stem rot"],
    harvest="Poush-Magh (Jan-Feb) when ~80% pods turn yellow.", yield_t_ha=[1.2, 2.0],
    storage="Dry seed well (~8% moisture); store airtight.", fertilizer_guide="FERT_MUSTARD")

profile(id="LENTIL", crop_db_name="Lentil", name_en="Lentil", name_bn="মসুর", category="Pulse",
    seasons=["Rabi"], soil_types=["Loam", "Clay Loam", "Sandy Loam"],
    temperature="Cool season; about 15-25 C", rainfall="Residual moisture crop", water_demand="low",
    water_requirement="Usually rain-fed on residual moisture; one light irrigation may help in very dry soil; avoid waterlogging.",
    seed_selection="BARI Masur varieties tolerant of Stemphylium blight; seed inoculation with Rhizobium where available.",
    land_preparation="2-3 ploughings; good drainage.", sowing_method="Broadcast or line sowing (about 30 cm rows).",
    anchor="sowing", sowing_window={"start": [10, 25], "end": [11, 15]}, duration_days=[100, 110],
    irrigation="Mostly rain-fed; light irrigation only when soil is very dry before flowering.",
    critical_irrigation=[{"day": 45, "label": "Pre-flowering (only if very dry)"}],
    growth_stages=[stage("Vegetative", "অঙ্গজ বৃদ্ধি", 0, 45), stage("Flowering", "ফুল আসা", 45, 70),
                   stage("Pod filling", "শুঁটি পুষ্টি", 70, 95), stage("Maturity", "পরিপক্বতা", 95, 110)],
    tasks=[task(0, "sowing", "Sow lentil"), task(0, "fertilizer", "Basal fertilizer (no verified dose in app)"),
           task(25, "monitoring", "Weeding"), task(50, "monitoring", "Check Stemphylium blight and rust in foggy weather"),
           task(105, "harvest", "Harvest when pods turn brown")],
    pests_diseases=["Stemphylium blight", "Rust", "Foot and root rot", "Pod borer"],
    harvest="Falgun (Feb-Mar).", yield_t_ha=[1.2, 2.0], storage="Dry well; store airtight against pulse beetle.")

profile(id="MUNGBEAN", crop_db_name="Mung Bean", name_en="Mung bean", name_bn="মুগ ডাল", category="Pulse",
    seasons=["Kharif-I"], soil_types=["Loam", "Sandy Loam"],
    temperature="Warm; about 25-35 C", rainfall="Pre-monsoon; sensitive to waterlogging", water_demand="low",
    water_requirement="Usually needs little irrigation; good drainage essential.",
    seed_selection="BARI/BINA Mug varieties with synchronous maturity.", land_preparation="2-3 ploughings.",
    sowing_method="Line sowing about 30 cm rows.", anchor="sowing", sowing_window={"start": [2, 15], "end": [3, 31]},
    duration_days=[60, 70], irrigation="One irrigation at flowering if dry.",
    critical_irrigation=[{"day": 30, "label": "Flowering (if dry)"}],
    growth_stages=[stage("Vegetative", "অঙ্গজ বৃদ্ধি", 0, 30), stage("Flowering & pod", "ফুল ও শুঁটি", 30, 55), stage("Maturity", "পরিপক্বতা", 55, 70)],
    tasks=[task(0, "sowing", "Sow mung bean"), task(20, "monitoring", "Weeding; check yellow mosaic (whitefly)"),
           task(55, "harvest", "First pod picking (pick 2-3 times)")],
    pests_diseases=["Yellow mosaic virus (whitefly)", "Cercospora leaf spot", "Pod borer"],
    harvest="Pick mature black pods 2-3 times.", yield_t_ha=[1.0, 1.6], storage="Dry and store airtight.")

profile(id="JUTE_TOSSA", crop_db_name="Tossa Jute", name_en="Jute (Tossa)", name_bn="তোষা পাট", category="Fibre",
    seasons=["Kharif-I"], soil_types=["Loam", "Clay Loam", "Sandy Loam"],
    temperature="Warm humid; about 24-35 C", rainfall="Pre-monsoon and monsoon rain", water_demand="medium",
    water_requirement="Mostly rain-fed; early irrigation if pre-monsoon is dry; needs water bodies for retting.",
    seed_selection="BJRI tossa varieties; certified seed.", land_preparation="Fine tilth, weed-free.",
    sowing_method="Broadcast or line sowing (about 30 cm rows), thin to ~7-10 cm plant spacing.",
    anchor="sowing", sowing_window={"start": [3, 15], "end": [4, 30]}, duration_days=[100, 120],
    irrigation="Irrigate early stage if dry; avoid waterlogging when young.",
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 30), stage("Rapid growth", "দ্রুত বৃদ্ধি", 30, 90), stage("Flowering / harvest", "ফুল ও কাটা", 90, 120)],
    tasks=[task(0, "sowing", "Sow jute"), task(20, "monitoring", "Thinning and weeding"), task(45, "monitoring", "Check hairy caterpillar and stem rot"),
           task(110, "harvest", "Harvest at early pod stage and steep for retting")],
    pests_diseases=["Stem rot", "Hairy caterpillar", "Jute mite"],
    harvest="Srabon-Bhadro (Jul-Aug); ret in clean slow-moving water.", yield_t_ha=[2.5, 3.5],
    yield_note="Dry fibre yield.", storage="Store dry fibre bundles off the ground.")

# ------------------------------------------------------------------ spices
profile(id="ONION", crop_db_name="Onion", name_en="Onion", name_bn="পেঁয়াজ", category="Spice",
    seasons=["Rabi"], soil_types=["Loam", "Sandy Loam"], temperature="Cool for growth, warmer for bulbing", rainfall="Dry season",
    water_demand="medium", water_requirement="Frequent light irrigations; stop before harvest for better storage.",
    seed_selection="Fresh seed (onion seed loses viability quickly).", land_preparation="Fine tilth, raised beds.",
    sowing_method="Transplant 40-45 day seedlings about 15 x 10 cm.", anchor="transplanting",
    sowing_window={"start": [11, 1], "end": [12, 15]}, duration_days=[90, 110],
    irrigation="Light irrigation every 10-15 days depending on soil; stop 2-3 weeks before harvest.",
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 20), stage("Vegetative", "অঙ্গজ বৃদ্ধি", 20, 60), stage("Bulbing", "কন্দ গঠন", 60, 95), stage("Maturity", "পরিপক্বতা", 95, 110)],
    tasks=[task(0, "sowing", "Transplant seedlings"), task(30, "monitoring", "Check thrips and purple blotch"), task(85, "irrigation", "Stop irrigation"), task(100, "harvest", "Harvest when tops fall over")],
    pests_diseases=["Purple blotch", "Thrips", "Stemphylium blight"], harvest="Chaitra (Mar-Apr) when ~70% tops fall.",
    yield_t_ha=[10.0, 16.0], storage="Cure 7-10 days in shade; store in ventilated racks.",
    home_garden=garden(True, 0.02, 8, per_plant=[0.04, 0.08], spaces=["rooftop", "balcony", "backyard", "small_garden"]))

profile(id="GARLIC", crop_db_name="Garlic", name_en="Garlic", name_bn="রসুন", category="Spice",
    seasons=["Rabi"], soil_types=["Loam", "Sandy Loam"], temperature="Cool season", rainfall="Dry season", water_demand="medium",
    water_requirement="Light irrigation at 10-15 day intervals.", seed_selection="Large healthy cloves.",
    land_preparation="Fine tilth.", sowing_method="Plant cloves about 15 x 10 cm.", anchor="planting",
    sowing_window={"start": [10, 25], "end": [11, 25]}, duration_days=[130, 150],
    irrigation="Light irrigation every 10-15 days; stop 2-3 weeks before harvest.",
    growth_stages=[stage("Sprouting", "অঙ্কুরোদগম", 0, 20), stage("Vegetative", "অঙ্গজ বৃদ্ধি", 20, 90), stage("Bulbing", "কন্দ গঠন", 90, 130), stage("Maturity", "পরিপক্বতা", 130, 150)],
    tasks=[task(0, "sowing", "Plant cloves"), task(30, "monitoring", "Weeding; check thrips"), task(140, "harvest", "Harvest when leaves yellow")],
    pests_diseases=["Purple blotch", "Thrips"], harvest="Falgun-Chaitra (Mar).", yield_t_ha=[6.0, 10.0],
    storage="Cure and store in dry ventilated place.",
    home_garden=garden(True, 0.015, 8, per_plant=[0.02, 0.04], spaces=["rooftop", "balcony", "backyard", "small_garden"]))

profile(id="CHILI", crop_db_name="Chili Pepper", name_en="Chili", name_bn="মরিচ", category="Spice",
    seasons=["Rabi", "Kharif-I"], soil_types=["Loam", "Sandy Loam"], temperature="About 20-30 C", rainfall="Avoid waterlogging",
    water_demand="medium", water_requirement="Regular irrigation; very sensitive to waterlogging.",
    seed_selection="Healthy seedlings from a net-covered seedbed (protect from whitefly/virus).",
    land_preparation="Raised beds with drainage.", sowing_method="Transplant 30-35 day seedlings about 50 x 40 cm.",
    anchor="transplanting", sowing_window={"start": [10, 1], "end": [11, 30]}, duration_days=[150, 180],
    duration_note="Green chili picking starts about 60-70 days after transplanting and continues for months.",
    irrigation="Irrigate when topsoil dries; never leave standing water.",
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 20), stage("Vegetative", "অঙ্গজ বৃদ্ধি", 20, 50), stage("Flowering & fruiting", "ফুল ও ফল", 50, 180)],
    tasks=[task(0, "sowing", "Transplant seedlings"), task(25, "monitoring", "Check leaf curl virus (whitefly, mites)"),
           task(65, "harvest", "First green chili picking (continues every 7-10 days)")],
    pests_diseases=["Leaf curl virus", "Anthracnose / die-back", "Thrips and mites"],
    harvest="Pick green or ripe fruits every 7-10 days.", yield_t_ha=[8.0, 12.0], yield_note="Green chili.",
    storage="Use fresh; dry ripe red chili in sun.",
    home_garden=garden(True, 0.2, 12, per_plant=[0.3, 0.8], spaces=["rooftop", "balcony", "backyard", "small_garden"]))

profile(id="CORIANDER", crop_db_name="Coriander", name_en="Coriander (leaf)", name_bn="ধনিয়া পাতা", category="Spice",
    seasons=["Rabi"], soil_types=["Loam", "Sandy Loam"], temperature="Cool season", rainfall="Dry season", water_demand="low",
    water_requirement="Light, frequent watering.", seed_selection="Split seeds before sowing for faster germination.",
    land_preparation="Fine tilth or container mix.", sowing_method="Broadcast or rows in beds/containers.",
    anchor="sowing", sowing_window={"start": [10, 1], "end": [12, 15]}, duration_days=[35, 45],
    irrigation="Keep soil moist, not wet.",
    growth_stages=[stage("Germination", "অঙ্কুরোদগম", 0, 10), stage("Leaf growth", "পাতা বৃদ্ধি", 10, 45)],
    tasks=[task(0, "sowing", "Sow coriander"), task(35, "harvest", "Start leaf harvest")],
    pests_diseases=["Aphid", "Stem gall"], harvest="Cut leaves from ~35 days.", yield_t_ha=[5.0, 8.0],
    storage="Use fresh.",
    home_garden=garden(True, 0.01, 6, per_m2=[0.5, 1.0], spaces=["rooftop", "balcony", "backyard", "small_garden"]))

# ------------------------------------------------------------------ vegetables
profile(id="TOMATO", crop_db_name="Tomato", name_en="Tomato (winter)", name_bn="টমেটো", category="Vegetable",
    seasons=["Rabi"], soil_types=["Loam", "Sandy Loam", "Clay Loam"], temperature="About 15-28 C (summer varieties tolerate more heat)",
    rainfall="Dry season", water_demand="medium", water_requirement="Regular irrigation; irregular watering causes fruit cracking.",
    seed_selection="BARI Tomato or reliable hybrid seed; seedlings from a healthy seedbed.", land_preparation="Raised beds with drains.",
    sowing_method="Transplant 25-30 day seedlings about 60 x 40 cm; stake plants.", anchor="transplanting",
    sowing_window={"start": [10, 1], "end": [11, 30]}, duration_days=[100, 120],
    duration_note="First harvest about 60-70 days after transplanting.",
    irrigation="Irrigate every 7-10 days depending on soil; avoid wetting leaves late in the day.",
    critical_irrigation=[{"day": 40, "label": "Flowering"}, {"day": 60, "label": "Fruit development"}],
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 15), stage("Vegetative", "অঙ্গজ বৃদ্ধি", 15, 35), stage("Flowering", "ফুল আসা", 35, 55), stage("Fruiting & harvest", "ফল ও সংগ্রহ", 55, 120)],
    tasks=[task(-28, "seed_prep", "Sow seedbed (25-30 days before transplanting)"), task(0, "sowing", "Transplant seedlings"),
           task(20, "monitoring", "Staking; check whitefly (leaf curl virus)"), task(40, "monitoring", "Check early/late blight and fruit borer"),
           task(65, "harvest", "First harvest (pick at breaker stage)")],
    pests_diseases=["Late blight", "Early blight", "Tomato yellow leaf curl virus", "Bacterial wilt", "Fruit borer"],
    harvest="Pick at colour-turning stage every 3-4 days.", yield_t_ha=[50.0, 80.0], storage="Cool shade; do not refrigerate unripe fruit.",
    home_garden=garden(True, 0.25, 20, per_plant=[2.0, 4.0], spaces=["rooftop", "balcony", "backyard", "small_garden"],
                       note="Needs 6+ hours sun and staking."))

profile(id="EGGPLANT", crop_db_name="Eggplant", name_en="Eggplant (Brinjal)", name_bn="বেগুন", category="Vegetable",
    seasons=["Rabi", "Kharif-I"], soil_types=["Loam", "Sandy Loam", "Clay Loam"], temperature="About 20-32 C", rainfall="Needs drainage",
    water_demand="medium", water_requirement="Regular irrigation; good drainage.", seed_selection="BARI Begun or Bt brinjal varieties approved in Bangladesh.",
    land_preparation="Raised beds.", sowing_method="Transplant 30-35 day seedlings about 75 x 60 cm.", anchor="transplanting",
    sowing_window={"start": [10, 1], "end": [11, 30]}, duration_days=[150, 180], duration_note="Harvest starts ~60-70 DAT and continues.",
    irrigation="Irrigate every 10-15 days in winter; more often in heat.",
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 20), stage("Vegetative", "অঙ্গজ বৃদ্ধি", 20, 50), stage("Flowering & fruiting", "ফুল ও ফল", 50, 180)],
    tasks=[task(0, "sowing", "Transplant seedlings"), task(20, "monitoring", "Install pheromone traps; remove infested shoots (fruit & shoot borer)"),
           task(65, "harvest", "First harvest (continue every 5-7 days)")],
    pests_diseases=["Brinjal shoot and fruit borer", "Bacterial wilt", "Phomopsis blight"],
    harvest="Pick tender fruits every 5-7 days.", yield_t_ha=[30.0, 45.0], storage="Use fresh.",
    home_garden=garden(True, 0.4, 20, per_plant=[1.5, 3.0], spaces=["rooftop", "balcony", "backyard", "small_garden"]))

profile(id="CABBAGE", crop_db_name="Cabbage", name_en="Cabbage", name_bn="বাঁধাকপি", category="Vegetable",
    seasons=["Rabi"], soil_types=["Loam", "Clay Loam"], temperature="Cool; about 15-22 C", rainfall="Dry season", water_demand="medium",
    water_requirement="Regular irrigation during head formation.", seed_selection="Suitable early/mid-season hybrid.", land_preparation="Fine tilth, beds.",
    sowing_method="Transplant 25-30 day seedlings about 60 x 45 cm.", anchor="transplanting",
    sowing_window={"start": [10, 1], "end": [11, 30]}, duration_days=[70, 90],
    irrigation="Irrigate every 8-10 days; critical during head formation.",
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 20), stage("Leaf growth", "পাতা বৃদ্ধি", 20, 45), stage("Head formation", "মাথা গঠন", 45, 90)],
    tasks=[task(0, "sowing", "Transplant seedlings"), task(20, "monitoring", "Check diamondback moth and aphids"), task(80, "harvest", "Harvest firm heads")],
    pests_diseases=["Diamondback moth", "Aphid", "Black rot", "Cutworm"], harvest="Cut firm, compact heads.", yield_t_ha=[50.0, 70.0],
    storage="Cool place for 1-2 weeks.",
    home_garden=garden(True, 0.27, 20, per_plant=[1.0, 2.0], spaces=["rooftop", "backyard", "small_garden"]))

profile(id="CAULIFLOWER", crop_db_name="Cauliflower", name_en="Cauliflower", name_bn="ফুলকপি", category="Vegetable",
    seasons=["Rabi"], soil_types=["Loam", "Clay Loam"], temperature="Cool; variety-specific", rainfall="Dry season", water_demand="medium",
    water_requirement="Regular irrigation; boron deficiency causes hollow stem/browning.", seed_selection="Early, mid or late variety to match sowing time.",
    land_preparation="Fine tilth.", sowing_method="Transplant 25-30 day seedlings about 60 x 45 cm.", anchor="transplanting",
    sowing_window={"start": [9, 15], "end": [11, 30]}, duration_days=[60, 90],
    irrigation="Irrigate every 8-10 days.",
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 20), stage("Leaf growth", "পাতা বৃদ্ধি", 20, 45), stage("Curd formation", "ফুল গঠন", 45, 90)],
    tasks=[task(0, "sowing", "Transplant seedlings"), task(45, "monitoring", "Blanch curds (tie leaves) for white curd"), task(75, "harvest", "Harvest compact curds")],
    pests_diseases=["Diamondback moth", "Black rot", "Boron deficiency"], harvest="Harvest compact white curds.", yield_t_ha=[25.0, 35.0],
    storage="Use within days.",
    home_garden=garden(True, 0.27, 20, per_plant=[0.5, 1.0], spaces=["rooftop", "backyard", "small_garden"]))

profile(id="RED_AMARANTH", crop_db_name="Red Amaranth", name_en="Red amaranth", name_bn="লালশাক", category="Leafy vegetable",
    seasons=["Rabi", "Kharif-I", "Kharif-II"], soil_types=["Loam", "Sandy Loam"], temperature="Grows most of the year", rainfall="Avoid waterlogging",
    water_demand="low", water_requirement="Light frequent watering.", seed_selection="Fresh seed; mix with sand for even sowing.",
    land_preparation="Fine tilth or container mix.", sowing_method="Broadcast or rows; thin early.", anchor="sowing",
    sowing_window={"start": [1, 1], "end": [12, 31]}, duration_days=[25, 35], irrigation="Keep soil moist.",
    growth_stages=[stage("Germination", "অঙ্কুরোদগম", 0, 7), stage("Leaf growth", "পাতা বৃদ্ধি", 7, 35)],
    tasks=[task(0, "sowing", "Sow red amaranth"), task(28, "harvest", "Harvest whole plants (resow every 3-4 weeks)")],
    pests_diseases=["Leaf caterpillar", "White rust"], harvest="Uproot or cut at 25-35 days.", yield_t_ha=[8.0, 12.0],
    storage="Use fresh.",
    home_garden=garden(True, 0.01, 6, per_m2=[0.8, 1.5], spaces=["rooftop", "balcony", "backyard", "small_garden"]))

profile(id="SPINACH", crop_db_name="Spinach", name_en="Spinach", name_bn="পালংশাক", category="Leafy vegetable",
    seasons=["Rabi"], soil_types=["Loam", "Sandy Loam"], temperature="Cool season", rainfall="Dry season", water_demand="low",
    water_requirement="Light frequent watering.", seed_selection="Soak seed overnight before sowing.", land_preparation="Fine tilth.",
    sowing_method="Rows or broadcast.", anchor="sowing", sowing_window={"start": [10, 1], "end": [12, 31]}, duration_days=[35, 45],
    irrigation="Keep soil moist.",
    growth_stages=[stage("Germination", "অঙ্কুরোদগম", 0, 10), stage("Leaf growth", "পাতা বৃদ্ধি", 10, 45)],
    tasks=[task(0, "sowing", "Sow spinach"), task(35, "harvest", "Start cutting leaves")],
    pests_diseases=["Leaf spot", "Aphid"], harvest="Cut leaves from 35 days; several cuttings.", yield_t_ha=[10.0, 15.0], storage="Use fresh.",
    home_garden=garden(True, 0.01, 6, per_m2=[1.0, 2.0], spaces=["rooftop", "balcony", "backyard", "small_garden"]))

profile(id="MALABAR_SPINACH", crop_db_name="Malabar Spinach", name_en="Malabar spinach", name_bn="পুঁইশাক", category="Leafy vegetable",
    seasons=["Kharif-I", "Kharif-II"], soil_types=["Loam", "Sandy Loam"], temperature="Warm; about 25-35 C", rainfall="Tolerates monsoon with drainage",
    water_demand="medium", water_requirement="Regular watering in dry weather.", seed_selection="Soak seed 24 h.",
    land_preparation="Pits or containers with trellis.", sowing_method="Sow 2-3 seeds per pit; give support.", anchor="sowing",
    sowing_window={"start": [2, 15], "end": [5, 31]}, duration_days=[120, 180], duration_note="Leaf/shoot picking from about 40 days for months.",
    irrigation="Water when topsoil dries.",
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 30), stage("Vine growth & picking", "লতা বৃদ্ধি ও সংগ্রহ", 30, 180)],
    tasks=[task(0, "sowing", "Sow seeds"), task(20, "monitoring", "Provide trellis"), task(40, "harvest", "Start picking tender shoots")],
    pests_diseases=["Leaf spot (Cercospora)"], harvest="Pick tender shoots every 7-10 days.", yield_t_ha=[25.0, 40.0], storage="Use fresh.",
    home_garden=garden(True, 0.25, 20, per_plant=[2.0, 4.0], spaces=["rooftop", "balcony", "backyard", "small_garden"]))

profile(id="OKRA", crop_db_name="Okra", name_en="Okra (Lady's finger)", name_bn="ঢেঁড়স", category="Vegetable",
    seasons=["Kharif-I"], soil_types=["Loam", "Sandy Loam"], temperature="Warm; about 25-35 C", rainfall="Needs drainage", water_demand="medium",
    water_requirement="Regular irrigation in dry periods.", seed_selection="YVMV-tolerant variety; soak seed overnight.",
    land_preparation="Fine tilth.", sowing_method="Direct sow about 60 x 40 cm.", anchor="sowing",
    sowing_window={"start": [2, 1], "end": [4, 30]}, duration_days=[90, 110], duration_note="Picking from ~45 days.",
    irrigation="Every 7-10 days in dry weather.",
    growth_stages=[stage("Vegetative", "অঙ্গজ বৃদ্ধি", 0, 40), stage("Flowering & picking", "ফুল ও সংগ্রহ", 40, 110)],
    tasks=[task(0, "sowing", "Sow okra"), task(25, "monitoring", "Rogue yellow vein mosaic plants; check whitefly"), task(45, "harvest", "Pick tender pods every 2-3 days")],
    pests_diseases=["Yellow vein mosaic virus", "Shoot and fruit borer", "Jassid"], harvest="Pick pods 3-5 days after flowering.",
    yield_t_ha=[10.0, 15.0], storage="Use within 2-3 days.",
    home_garden=garden(True, 0.24, 15, per_plant=[0.3, 0.6], spaces=["rooftop", "balcony", "backyard", "small_garden"]))

profile(id="BOTTLE_GOURD", crop_db_name="Bottle Gourd", name_en="Bottle gourd", name_bn="লাউ", category="Vegetable",
    seasons=["Rabi", "Kharif-I"], soil_types=["Loam", "Sandy Loam", "Clay Loam"], temperature="About 18-32 C", rainfall="Drainage needed",
    water_demand="medium", water_requirement="Regular irrigation in pits.", seed_selection="Healthy seed; soak 12-24 h.",
    land_preparation="Pits about 50 x 50 x 45 cm with compost; trellis (macha).", sowing_method="2-3 seeds or 1 seedling per pit, about 2 m apart.",
    anchor="sowing", sowing_window={"start": [9, 1], "end": [10, 31]}, duration_days=[120, 150], duration_note="Fruiting from about 60-70 days.",
    irrigation="Water pits every 5-7 days in dry weather.",
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 25), stage("Vine growth", "লতা বৃদ্ধি", 25, 55), stage("Flowering & fruiting", "ফুল ও ফল", 55, 150)],
    tasks=[task(0, "sowing", "Sow in pits"), task(25, "monitoring", "Build trellis"), task(50, "monitoring", "Hand-pollinate in morning if fruit set is poor; fruit fly traps"),
           task(65, "harvest", "First harvest of tender fruits")],
    pests_diseases=["Fruit fly", "Red pumpkin beetle", "Downy mildew"], harvest="Harvest tender fruits.", yield_t_ha=[30.0, 45.0], storage="Use within a week.",
    home_garden=garden(True, 2.0, 60, per_plant=[10.0, 20.0], spaces=["rooftop", "backyard", "small_garden"], note="Needs a large drum/half-drum and a trellis."))

profile(id="BITTER_GOURD", crop_db_name="Bitter Gourd", name_en="Bitter gourd", name_bn="করলা", category="Vegetable",
    seasons=["Kharif-I"], soil_types=["Loam", "Sandy Loam"], temperature="Warm", rainfall="Drainage needed", water_demand="medium",
    water_requirement="Regular irrigation in dry weather.", seed_selection="Soak seed 24 h.", land_preparation="Pits with compost; trellis.",
    sowing_method="2-3 seeds per pit about 1.5 m apart.", anchor="sowing", sowing_window={"start": [2, 1], "end": [4, 30]},
    duration_days=[100, 130], duration_note="Picking from about 50-60 days.", irrigation="Water pits every 5-7 days in dry weather.",
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 25), stage("Vine growth", "লতা বৃদ্ধি", 25, 45), stage("Flowering & fruiting", "ফুল ও ফল", 45, 130)],
    tasks=[task(0, "sowing", "Sow in pits"), task(20, "monitoring", "Trellis; fruit fly traps"), task(55, "harvest", "Pick tender fruits every 3-4 days")],
    pests_diseases=["Fruit fly", "Downy mildew", "Powdery mildew"], harvest="Pick tender green fruits.", yield_t_ha=[15.0, 25.0], storage="Use within days.",
    home_garden=garden(True, 0.5, 25, per_plant=[1.5, 3.0], spaces=["rooftop", "balcony", "backyard", "small_garden"]))

# ------------------------------------------------------------------ fruits
profile(id="PAPAYA", crop_db_name="Papaya", name_en="Papaya", name_bn="পেঁপে", category="Fruit",
    seasons=["Rabi", "Kharif-I"], soil_types=["Loam", "Sandy Loam"], temperature="Warm; frost/waterlogging sensitive", rainfall="Must not stand in water",
    water_demand="medium", water_requirement="Regular watering; even short waterlogging can kill plants.",
    seed_selection="Seedlings of a recommended variety (e.g. Shahi); plant extra and keep female/bisexual plants.",
    land_preparation="Raised pits with compost.", sowing_method="Plant 40-50 day seedlings about 2 x 2 m.", anchor="planting",
    sowing_window={"start": [9, 15], "end": [10, 31]}, duration_days=[300, 730], duration_note="First fruit about 6-8 months after planting; productive ~2 years.",
    irrigation="Water when topsoil dries; ensure drainage.",
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 60), stage("Vegetative", "অঙ্গজ বৃদ্ধি", 60, 150), stage("Flowering & fruiting", "ফুল ও ফল", 150, 730)],
    tasks=[task(0, "sowing", "Plant seedlings"), task(120, "monitoring", "Identify and thin male plants"), task(210, "harvest", "First fruits (green or ripe)")],
    pests_diseases=["Papaya ring spot virus", "Mealybug", "Stem/root rot"], harvest="Green as vegetable or when yellow streaks appear.",
    yield_t_ha=[40.0, 80.0], storage="Ripe fruit 2-3 days.",
    home_garden=garden(True, 4.0, 80, per_plant=[15.0, 30.0], spaces=["rooftop", "backyard", "small_garden"], note="Large drum; yield over ~1 year."))

profile(id="LEMON", crop_db_name="Lemon", name_en="Lemon", name_bn="লেবু", category="Fruit",
    seasons=["Kharif-I", "Kharif-II"], soil_types=["Loam", "Sandy Loam"], temperature="Warm", rainfall="Good drainage", water_demand="low",
    water_requirement="Water in dry season; avoid waterlogging.", seed_selection="Grafted/layered plants (e.g. BARI Lebu varieties) from a reliable nursery.",
    land_preparation="Pit with compost.", sowing_method="Plant grafted saplings in monsoon (May-Sep) about 2.5-3 m apart.", anchor="planting",
    sowing_window={"start": [5, 1], "end": [9, 30]}, duration_days=[365, 1095], duration_note="Grafted plants may fruit from about the second year.",
    irrigation="Water every 7-10 days in dry season.",
    growth_stages=[stage("Establishment", "প্রতিষ্ঠা", 0, 180), stage("Vegetative", "অঙ্গজ বৃদ্ধি", 180, 540), stage("Bearing", "ফল ধরা", 540, 1095)],
    tasks=[task(0, "sowing", "Plant sapling"), task(90, "monitoring", "Check citrus canker and leaf miner")],
    pests_diseases=["Citrus canker", "Leaf miner", "Lemon butterfly"], harvest="Pick when fruits reach full size.", yield_t_ha=[10.0, 20.0],
    storage="Room temperature 1-2 weeks.",
    home_garden=garden(True, 2.0, 80, per_plant=[3.0, 8.0], spaces=["rooftop", "backyard", "small_garden"], note="Half drum; yearly yield after establishment."))

# ------------------------------------------------------------------ fertilizer guides
FG = [
    {
        "id": "FERT_RICE_BORO", "profile_id": "RICE_BORO", "crop": "Rice (Boro)", "quality": "published_reference",
        "unit": "kg/ha",
        "products": {"Urea": [272, 272], "TSP": [90, 90], "MoP": [106, 106], "Gypsum": [76, 76], "Zinc sulphate": [7.6, 7.6]},
        "schedule": [
            {"timing": "Final land preparation (basal)", "products": ["TSP", "MoP", "Gypsum", "Zinc sulphate"], "share": "all"},
            {"timing": "Top-dressing in three splits after transplanting", "products": ["Urea"], "share": "1/3 each"}],
        "source": "BRRI (2011) general recommendation as cited in Bangladesh J. Agriculturist / banglajol AGRIC 15236 (BRRI dhan47 nutrient-omission study).",
        "source_url": "https://banglajol.info/index.php/AGRIC/article/view/15236",
        "note": "Other published studies use different 'recommended' Boro doses (e.g. urea 250, TSP 75, MoP 100, gypsum 75, ZnSO4 7 kg/ha for BRRI dhan28). Soil-test based doses from SRDI/DAE are always preferable."
    },
    {
        "id": "FERT_RICE_AMAN", "profile_id": "RICE_AMAN", "crop": "Rice (T. Aman)", "quality": "published_reference",
        "unit": "kg/ha",
        "products": {"Urea": [150, 160], "TSP": [65, 110], "MoP": [70, 90], "Gypsum": [60, 70], "Zinc sulphate": [5, 10]},
        "schedule": [
            {"timing": "Final land preparation (basal)", "products": ["TSP", "MoP", "Gypsum", "Zinc sulphate"], "share": "all"},
            {"timing": "Top-dressing in splits after transplanting", "products": ["Urea"], "share": "splits"}],
        "source": "Range spans the 'recommended dose' used in two published T. Aman studies: Ali, Sarkar & Paul (2018) and Sarker et al. (2021), via AGRIS/FAO.",
        "source_url": "https://agris.fao.org/search/en/records/65eadef8e40cd00f2527b69f",
        "note": "Ranges reflect different studies and varieties, not a single official table."
    },
    {
        "id": "FERT_POTATO", "profile_id": "POTATO", "crop": "Potato", "quality": "published_reference",
        "unit": "kg/ha",
        "products": {"Urea": [220, 250], "TSP": [120, 150], "MoP": [220, 250], "Gypsum": [100, 120],
                     "Zinc sulphate": [8, 10], "Boron fertilizer (as stated in source)": [8, 10], "Cow dung (tonnes/ha)": [8, 10]},
        "schedule": [
            {"timing": "Final land preparation (basal)", "products": ["Cow dung", "TSP", "MoP", "Gypsum", "Zinc sulphate", "Boron", "Urea (half)"], "share": "all; urea half"},
            {"timing": "32-35 days after planting, with earthing up", "products": ["Urea"], "share": "remaining half"}],
        "source": "BARI recommended practice as tabulated in Bangladesh J. Agril. Res. (banglajol BJAR 20145, potato technology adoption study).",
        "source_url": "https://banglajol.info/index.php/BJAR/article/view/20145",
        "note": "A 2025 BARI-related news report cites higher ranges (urea 250-300, TSP 150-200, MOP 250-300, gypsum 100-150 kg/ha). Doses vary by variety and soil test."
    },
    {
        "id": "FERT_MUSTARD", "profile_id": "MUSTARD", "crop": "Mustard", "quality": "published_reference",
        "unit": "kg/ha",
        "products": {"Urea": [250, 300], "TSP": [170, 180], "MoP": [85, 100], "Gypsum": [150, 180], "Zinc sulphate": [5, 7], "Boric acid / Borax": [10, 15]},
        "schedule": [
            {"timing": "Final land preparation (basal)", "products": ["Urea (half)", "TSP", "MoP", "Gypsum", "Zinc sulphate", "Boric acid"], "share": "all; urea half"},
            {"timing": "About 30 days after sowing", "products": ["Urea"], "share": "remaining half"}],
        "source": "Course material citing BARI dose table for Sonali Sarisha / BARI Sarisha-6, -7, -8 (lower-confidence secondary source; Scribd document 667625304). Tori-7/Rai-5 group: urea 200-250, TSP 150-170, MoP 70-85, gypsum 120-150, ZnSO4 4-5, boric acid 10-15 kg/ha.",
        "source_url": "https://www.scribd.com/document/667625304/Mustard",
        "note": "Secondary source - confirm against BARI Krishi Projukti Hatboi before use."
    },
    {
        "id": "FERT_WHEAT", "profile_id": "WHEAT", "crop": "Wheat", "quality": "conflicting",
        "unit": "kg/ha",
        "products": {},
        "conflicting_values": [
            "Urea 220, TSP 157, MoP 110 kg/ha (field study, Agriculture & Environmental Science Academy 2025)",
            "Urea 200, TSP 160, MoP 40, Gypsum 120 kg/ha described as 100% recommended dose (J. Agrofor. Environ. study, Mahabub et al.)"],
        "schedule": [{"timing": "Commonly: P, K, S basal; urea split basal + top-dress after CRI irrigation", "products": [], "share": "-"}],
        "source": "Two published studies give materially different 'recommended' doses.",
        "source_url": "",
        "note": "Because sources disagree, the app shows no single wheat dose. Use the DAE online fertilizer recommendation or BWMRI guidance."
    },
]

PRODUCTS = [
    {"name": "Urea", "name_bn": "ইউরিয়া", "nutrients": {"N": 46}, "purpose": "Nitrogen - leaf and tiller growth, green colour. Split applications reduce losses.", "quality": "verified", "source": "Standard product grade (46-0-0)"},
    {"name": "TSP", "name_bn": "টিএসপি", "nutrients": {"P": 20, "Ca": 13}, "purpose": "Phosphorus - root development, early growth, flowering. Applied basal.", "quality": "verified", "source": "Triple superphosphate ~46% P2O5 (~20% P)"},
    {"name": "DAP", "name_bn": "ডিএপি", "nutrients": {"N": 18, "P": 20}, "purpose": "Nitrogen + phosphorus; if DAP replaces TSP, reduce urea accordingly.", "quality": "verified", "source": "Diammonium phosphate 18-46-0 (~20% P)"},
    {"name": "MoP", "name_bn": "এমওপি", "nutrients": {"K": 50}, "purpose": "Potassium - stem strength, disease tolerance, grain/tuber filling.", "quality": "verified", "source": "Muriate of potash ~60% K2O (~50% K)"},
    {"name": "Gypsum", "name_bn": "জিপসাম", "nutrients": {"S": 18, "Ca": 23}, "purpose": "Sulphur and calcium - important for oilseeds and rice.", "quality": "verified", "source": "Calcium sulphate dihydrate (~18% S)"},
    {"name": "Zinc sulphate", "name_bn": "জিংক সালফেট", "nutrients": {"Zn": 21}, "purpose": "Zinc - corrects zinc deficiency common in rice soils.", "quality": "verified", "source": "Heptahydrate ~21% Zn (monohydrate ~36% Zn - check bag)"},
    {"name": "Boric acid", "name_bn": "বরিক এসিড", "nutrients": {"B": 17}, "purpose": "Boron - flowering, seed set; important for mustard, cauliflower, vegetables.", "quality": "verified", "source": "H3BO3 ~17% B"},
    {"name": "Compost / Cow dung", "name_bn": "কম্পোস্ট / গোবর", "nutrients": {}, "purpose": "Organic matter - improves soil structure, water holding and microbial life; nutrient content varies.", "quality": "verified", "source": "General soil science"},
]


def main():
    os.makedirs(OUT, exist_ok=True)
    ids = [p["id"] for p in P]
    assert len(ids) == len(set(ids)), "duplicate profile ids"
    for p in P:
        for t in p["tasks"]:
            assert t["type"] in {"seed_prep", "sowing", "fertilizer", "irrigation", "monitoring", "harvest", "stage"}, t
    with open(os.path.join(OUT, "crop_profiles.json"), "w", encoding="utf-8") as f:
        json.dump(P, f, ensure_ascii=False, indent=2)
    with open(os.path.join(OUT, "fertilizer_guides.json"), "w", encoding="utf-8") as f:
        json.dump(FG, f, ensure_ascii=False, indent=2)
    with open(os.path.join(OUT, "fertilizer_products.json"), "w", encoding="utf-8") as f:
        json.dump(PRODUCTS, f, ensure_ascii=False, indent=2)
    print(f"Wrote {len(P)} crop profiles, {len(FG)} fertilizer guides, {len(PRODUCTS)} products to {OUT}")


if __name__ == "__main__":
    main()
