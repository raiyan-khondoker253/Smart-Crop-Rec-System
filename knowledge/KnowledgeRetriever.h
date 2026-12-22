#ifndef KNOWLEDGE_RETRIEVER_H
#define KNOWLEDGE_RETRIEVER_H

#include <cstddef>
#include <string>

class KnowledgeRetriever {
public:
    // Reads only locally stored, verified records from data/agriculture.
    // The directory is relative to the application's working directory by default.
    explicit KnowledgeRetriever(const std::string& dataDirectory = "data/agriculture");

    // Returns a compact context block suitable for the local Qwen prompt.
    // Empty string means no verified matching records were found.
    std::string retrieve(const std::string& userQuery,
                         std::size_t maxRecords = 5) const;

private:
    std::string dataDirectory_;
};

#endif
