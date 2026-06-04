#ifndef DISTRIBUTED_LOG_ENGINE_METRICS_H
#define DISTRIBUTED_LOG_ENGINE_METRICS_H

#include "LogParser.h"

#include <cstdint>
#include <iosfwd>
#include <vector>
#include <string>
#include <unordered_map>
#include <unordered_set>

struct TopCount {
    std::string key;
    std::uint64_t count = 0;
};

class Metrics {
public:
    void addEntry(const ParsedLogEntry& entry);
    void merge(const Metrics& other);
    void setProcessingTime(double seconds);
    void recordBatchMemory(std::size_t lineCount, std::size_t bytes);

    std::uint64_t totalLines() const;
    std::uint64_t validLines() const;
    std::uint64_t malformedLines() const;
    std::uint64_t infoCount() const;
    std::uint64_t warnCount() const;
    std::uint64_t errorCount() const;
    std::uint64_t debugCount() const;
    std::uint64_t uniqueUsers() const;
    std::size_t maxBatchLines() const;
    std::size_t maxBatchBytes() const;
    double processingTimeSeconds() const;
    double throughputLinesPerSecond() const;
    std::vector<TopCount> topErrorActions(std::size_t limit = 5) const;
    std::vector<TopCount> topErrorIps(std::size_t limit = 5) const;
    std::vector<TopCount> timeWindows(const std::string& window, std::size_t limit = 8) const;

    std::string toJsonString() const;
    static Metrics fromJsonString(const std::string& jsonText);

    void printSummary(
        std::ostream& out,
        const std::string& mode,
        const std::string& filePath,
        int threads = 0,
        std::size_t batchSize = 0,
        const std::string& filters = "",
        const std::string& timeWindow = "minute"
    ) const;

private:
    std::uint64_t totalLines_ = 0;
    std::uint64_t infoCount_ = 0;
    std::uint64_t warnCount_ = 0;
    std::uint64_t errorCount_ = 0;
    std::uint64_t debugCount_ = 0;
    std::uint64_t malformedLines_ = 0;
    std::unordered_set<int> userIds_;
    std::unordered_map<std::string, std::uint64_t> actionCounts_;
    std::unordered_map<std::string, std::uint64_t> ipCounts_;
    std::unordered_map<std::string, std::uint64_t> errorActionCounts_;
    std::unordered_map<std::string, std::uint64_t> errorIpCounts_;
    std::unordered_map<std::string, std::uint64_t> minuteCounts_;
    std::unordered_map<std::string, std::uint64_t> hourCounts_;
    std::size_t maxBatchLines_ = 0;
    std::size_t maxBatchBytes_ = 0;
    double processingTimeSeconds_ = 0.0;
    double throughputLinesPerSecond_ = 0.0;
};

#endif
