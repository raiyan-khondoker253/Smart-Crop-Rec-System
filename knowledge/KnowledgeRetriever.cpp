#include "KnowledgeRetriever.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace {
using json = nlohmann::json;

struct Candidate {
    int score;
    std::string category;
    std::string record;
};

std::string lowerAscii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

// Splits on ASCII whitespace/punctuation. UTF-8 Bengali words remain intact
// because their bytes are not treated as ASCII separators.
std::vector<std::string> tokenize(const std::string& text) {
    static const std::string separators =
        " \t\r\n,.;:!?()[]{}<>/\\\"'|+-=_*#@";
    std::vector<std::string> tokens;
    std::string current;

    for (unsigned char ch : text) {
        if (ch < 128 && separators.find(static_cast<char>(ch)) != std::string::npos) {
            if (current.size() >= 2) tokens.push_back(lowerAscii(current));
            current.clear();
        } else {
            current.push_back(static_cast<char>(ch));
        }
    }
    if (current.size() >= 2) tokens.push_back(lowerAscii(current));
    return tokens;
}

bool isVerified(const json& record) {
    if (!record.is_object() || !record.contains("verification_status") ||
        !record["verification_status"].is_string()) return false;
    return lowerAscii(record["verification_status"].get<std::string>()) == "verified";
}

std::string readCategory(const std::string& path, const std::string& category,
                         const std::vector<std::string>& queryTokens,
                         std::vector<Candidate>& output) {
    std::ifstream input(path);
    if (!input) return ""; // Missing file is allowed; other categories can still work.

    try {
        json records;
        input >> records;
        if (!records.is_array()) return "Invalid JSON shape: expected an array in " + path;

        for (const auto& record : records) {
            if (!isVerified(record)) continue;

            const std::string serialized = lowerAscii(record.dump());
            int score = 0;
            for (const auto& token : queryTokens) {
                if (token.size() >= 2 && serialized.find(token) != std::string::npos) {
                    score += (token.size() > 4 ? 2 : 1);
                }
            }

            if (score > 0) {
                output.push_back({score, category, record.dump(2)});
            }
        }
    } catch (const std::exception& ex) {
        return "Could not parse " + path + ": " + ex.what();
    }
    return "";
}
} // namespace

KnowledgeRetriever::KnowledgeRetriever(const std::string& dataDirectory)
    : dataDirectory_(dataDirectory) {}

std::string KnowledgeRetriever::retrieve(const std::string& userQuery,
                                         std::size_t maxRecords) const {
    const auto tokens = tokenize(userQuery);
    if (tokens.empty()) return "";

    std::vector<Candidate> candidates;
    const std::string prefix = dataDirectory_;

    // Each JSON file is an array of records. Only verified records are eligible.
    std::string errors;
    errors += readCategory(prefix + "/crops.json", "CROP PRODUCTION", tokens, candidates);
    errors += readCategory(prefix + "/crop_diseases.json", "DISEASE & PEST", tokens, candidates);
    errors += readCategory(prefix + "/fertilizers.json", "FERTILIZER", tokens, candidates);
    errors += readCategory(prefix + "/crop_medicines.json", "REGISTERED PESTICIDE / MEDICINE", tokens, candidates);
    errors += readCategory(prefix + "/dae_offices.json", "DAE OFFICE & OFFICERS", tokens, candidates);
    errors += readCategory(prefix + "/dae_sources.json", "DAE OFFICIAL SOURCE DIRECTORY", tokens, candidates);

    std::stable_sort(candidates.begin(), candidates.end(),
        [](const Candidate& a, const Candidate& b) { return a.score > b.score; });

    if (candidates.empty()) return "";

    std::ostringstream context;
    context << "OFFLINE DAE / AGRICULTURE KNOWLEDGE (verified local records only)\n";
    context << "Use only the following records as factual evidence. Do not invent missing details.\n";

    const std::size_t count = std::min(maxRecords, candidates.size());
    for (std::size_t i = 0; i < count; ++i) {
        context << "\n--- " << candidates[i].category
                << " (match score " << candidates[i].score << ") ---\n";
        context << candidates[i].record << "\n";
    }

    if (!errors.empty()) context << "\nLOCAL DATA WARNING: Some files could not be read.\n";
    return context.str();
}
