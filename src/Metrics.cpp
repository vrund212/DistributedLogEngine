#include "Metrics.h"

#include "JsonUtils.h"

#include <algorithm>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

template <typename Map>
std::vector<std::pair<std::string, std::uint64_t>> sortedPairs(const Map& values) {
    std::vector<std::pair<std::string, std::uint64_t>> pairs(values.begin(), values.end());
    std::sort(pairs.begin(), pairs.end(), [](const auto& left, const auto& right) {
        return left.first < right.first;
    });
    return pairs;
}

template <typename Map>
std::vector<TopCount> topCounts(const Map& values, std::size_t limit) {
    std::vector<TopCount> counts;
    counts.reserve(values.size());
    for (const auto& item : values) {
        counts.push_back({item.first, item.second});
    }

    std::sort(counts.begin(), counts.end(), [](const TopCount& left, const TopCount& right) {
        if (left.count == right.count) {
            return left.key < right.key;
        }
        return left.count > right.count;
    });

    if (counts.size() > limit) {
        counts.resize(limit);
    }
    return counts;
}

void appendStringCountMap(std::ostringstream& out, const std::string& name, const std::unordered_map<std::string, std::uint64_t>& values, int indent) {
    const std::string padding(static_cast<std::size_t>(indent), ' ');
    out << padding << "\"" << name << "\": {";

    if (!values.empty()) {
        out << "\n";
        const auto pairs = sortedPairs(values);
        for (std::size_t i = 0; i < pairs.size(); ++i) {
            out << padding << "  " << JsonUtils::quote(pairs[i].first) << ": " << pairs[i].second;
            if (i + 1 < pairs.size()) {
                out << ",";
            }
            out << "\n";
        }
        out << padding;
    }

    out << "}";
}

std::string minuteWindow(const ParsedLogEntry& entry) {
    return entry.date + " " + entry.time.substr(0, 5);
}

std::string hourWindow(const ParsedLogEntry& entry) {
    return entry.date + " " + entry.time.substr(0, 2) + ":00";
}

void printTopSection(std::ostream& out, const std::string& title, const std::vector<TopCount>& counts) {
    out << "\n" << title << ":\n";
    if (counts.empty()) {
        out << "  none\n";
        return;
    }

    for (const TopCount& item : counts) {
        out << "  " << item.key << ": " << item.count << "\n";
    }
}

} // namespace

void Metrics::addEntry(const ParsedLogEntry& entry) {
    ++totalLines_;

    if (!entry.valid) {
        ++malformedLines_;
        return;
    }

    if (entry.level == "INFO") {
        ++infoCount_;
    } else if (entry.level == "WARN") {
        ++warnCount_;
    } else if (entry.level == "ERROR") {
        ++errorCount_;
    } else if (entry.level == "DEBUG") {
        ++debugCount_;
    } else {
        ++malformedLines_;
        return;
    }

    userIds_.insert(entry.userId);
    ++actionCounts_[entry.action];
    ++ipCounts_[entry.ip];
    ++minuteCounts_[minuteWindow(entry)];
    ++hourCounts_[hourWindow(entry)];

    if (entry.level == "ERROR") {
        ++errorActionCounts_[entry.action];
        ++errorIpCounts_[entry.ip];
    }
}

void Metrics::merge(const Metrics& other) {
    totalLines_ += other.totalLines_;
    infoCount_ += other.infoCount_;
    warnCount_ += other.warnCount_;
    errorCount_ += other.errorCount_;
    debugCount_ += other.debugCount_;
    malformedLines_ += other.malformedLines_;
    processingTimeSeconds_ += other.processingTimeSeconds_;

    userIds_.insert(other.userIds_.begin(), other.userIds_.end());

    for (const auto& item : other.actionCounts_) {
        actionCounts_[item.first] += item.second;
    }

    for (const auto& item : other.ipCounts_) {
        ipCounts_[item.first] += item.second;
    }

    for (const auto& item : other.errorActionCounts_) {
        errorActionCounts_[item.first] += item.second;
    }

    for (const auto& item : other.errorIpCounts_) {
        errorIpCounts_[item.first] += item.second;
    }

    for (const auto& item : other.minuteCounts_) {
        minuteCounts_[item.first] += item.second;
    }

    for (const auto& item : other.hourCounts_) {
        hourCounts_[item.first] += item.second;
    }

    maxBatchLines_ = std::max(maxBatchLines_, other.maxBatchLines_);
    maxBatchBytes_ = std::max(maxBatchBytes_, other.maxBatchBytes_);

    throughputLinesPerSecond_ = processingTimeSeconds_ > 0.0
        ? static_cast<double>(totalLines_) / processingTimeSeconds_
        : 0.0;
}

void Metrics::setProcessingTime(double seconds) {
    processingTimeSeconds_ = seconds;
    throughputLinesPerSecond_ = seconds > 0.0
        ? static_cast<double>(totalLines_) / seconds
        : 0.0;
}

void Metrics::recordBatchMemory(std::size_t lineCount, std::size_t bytes) {
    maxBatchLines_ = std::max(maxBatchLines_, lineCount);
    maxBatchBytes_ = std::max(maxBatchBytes_, bytes);
}

std::uint64_t Metrics::totalLines() const {
    return totalLines_;
}

std::uint64_t Metrics::validLines() const {
    return totalLines_ >= malformedLines_ ? totalLines_ - malformedLines_ : 0;
}

std::uint64_t Metrics::malformedLines() const {
    return malformedLines_;
}

std::uint64_t Metrics::infoCount() const {
    return infoCount_;
}

std::uint64_t Metrics::warnCount() const {
    return warnCount_;
}

std::uint64_t Metrics::errorCount() const {
    return errorCount_;
}

std::uint64_t Metrics::debugCount() const {
    return debugCount_;
}

std::uint64_t Metrics::uniqueUsers() const {
    return static_cast<std::uint64_t>(userIds_.size());
}

std::size_t Metrics::maxBatchLines() const {
    return maxBatchLines_;
}

std::size_t Metrics::maxBatchBytes() const {
    return maxBatchBytes_;
}

double Metrics::processingTimeSeconds() const {
    return processingTimeSeconds_;
}

double Metrics::throughputLinesPerSecond() const {
    return throughputLinesPerSecond_;
}

std::vector<TopCount> Metrics::topErrorActions(std::size_t limit) const {
    return topCounts(errorActionCounts_, limit);
}

std::vector<TopCount> Metrics::topErrorIps(std::size_t limit) const {
    return topCounts(errorIpCounts_, limit);
}

std::vector<TopCount> Metrics::timeWindows(const std::string& window, std::size_t limit) const {
    if (window == "hour") {
        return topCounts(hourCounts_, limit);
    }
    if (window == "minute") {
        return topCounts(minuteCounts_, limit);
    }
    return {};
}

std::string Metrics::toJsonString() const {
    std::ostringstream out;
    out << std::fixed << std::setprecision(6);
    out << "{\n";
    out << "  \"totalLines\": " << totalLines_ << ",\n";
    out << "  \"validLines\": " << validLines() << ",\n";
    out << "  \"infoCount\": " << infoCount_ << ",\n";
    out << "  \"warnCount\": " << warnCount_ << ",\n";
    out << "  \"errorCount\": " << errorCount_ << ",\n";
    out << "  \"debugCount\": " << debugCount_ << ",\n";
    out << "  \"malformedLines\": " << malformedLines_ << ",\n";
    out << "  \"uniqueUsers\": " << uniqueUsers() << ",\n";

    std::vector<int> sortedUsers(userIds_.begin(), userIds_.end());
    std::sort(sortedUsers.begin(), sortedUsers.end());
    out << "  \"userIds\": [";
    for (std::size_t i = 0; i < sortedUsers.size(); ++i) {
        out << sortedUsers[i];
        if (i + 1 < sortedUsers.size()) {
            out << ", ";
        }
    }
    out << "],\n";

    appendStringCountMap(out, "actionCounts", actionCounts_, 2);
    out << ",\n";
    appendStringCountMap(out, "ipCounts", ipCounts_, 2);
    out << ",\n";
    appendStringCountMap(out, "errorActionCounts", errorActionCounts_, 2);
    out << ",\n";
    appendStringCountMap(out, "errorIpCounts", errorIpCounts_, 2);
    out << ",\n";
    appendStringCountMap(out, "minuteCounts", minuteCounts_, 2);
    out << ",\n";
    appendStringCountMap(out, "hourCounts", hourCounts_, 2);
    out << ",\n";
    out << "  \"maxBatchLines\": " << maxBatchLines_ << ",\n";
    out << "  \"maxBatchBytes\": " << maxBatchBytes_ << ",\n";
    out << "  \"processingTimeSeconds\": " << processingTimeSeconds_ << ",\n";
    out << "  \"throughputLinesPerSecond\": " << throughputLinesPerSecond_ << "\n";
    out << "}\n";
    return out.str();
}

Metrics Metrics::fromJsonString(const std::string& jsonText) {
    Metrics metrics;
    metrics.totalLines_ = JsonUtils::extractUnsigned(jsonText, "totalLines");
    metrics.infoCount_ = JsonUtils::extractUnsigned(jsonText, "infoCount");
    metrics.warnCount_ = JsonUtils::extractUnsigned(jsonText, "warnCount");
    metrics.errorCount_ = JsonUtils::extractUnsigned(jsonText, "errorCount");
    metrics.debugCount_ = JsonUtils::extractUnsigned(jsonText, "debugCount");
    metrics.malformedLines_ = JsonUtils::extractUnsigned(jsonText, "malformedLines");
    metrics.userIds_ = JsonUtils::extractIntSet(jsonText, "userIds");
    metrics.actionCounts_ = JsonUtils::extractStringUnsignedMap(jsonText, "actionCounts");
    metrics.ipCounts_ = JsonUtils::extractStringUnsignedMap(jsonText, "ipCounts");
    metrics.errorActionCounts_ = JsonUtils::extractStringUnsignedMap(jsonText, "errorActionCounts");
    metrics.errorIpCounts_ = JsonUtils::extractStringUnsignedMap(jsonText, "errorIpCounts");
    metrics.minuteCounts_ = JsonUtils::extractStringUnsignedMap(jsonText, "minuteCounts");
    metrics.hourCounts_ = JsonUtils::extractStringUnsignedMap(jsonText, "hourCounts");
    metrics.maxBatchLines_ = static_cast<std::size_t>(JsonUtils::extractUnsigned(jsonText, "maxBatchLines"));
    metrics.maxBatchBytes_ = static_cast<std::size_t>(JsonUtils::extractUnsigned(jsonText, "maxBatchBytes"));
    metrics.processingTimeSeconds_ = JsonUtils::extractDouble(jsonText, "processingTimeSeconds");
    metrics.throughputLinesPerSecond_ = JsonUtils::extractDouble(jsonText, "throughputLinesPerSecond");
    return metrics;
}

void Metrics::printSummary(
    std::ostream& out,
    const std::string& mode,
    const std::string& filePath,
    int threads,
    std::size_t batchSize,
    const std::string& filters,
    const std::string& timeWindow
) const {
    out << "Mode: " << mode << "\n";
    out << "File: " << filePath << "\n";
    if (threads > 0) {
        out << "Threads: " << threads << "\n";
    }
    if (batchSize > 0) {
        out << "Batch size: " << batchSize << "\n";
    }
    if (!filters.empty()) {
        out << "Filters: " << filters << "\n";
    }
    if (timeWindow != "none") {
        out << "Time window: " << timeWindow << "\n";
    }
    out << "\n";

    out << "Total lines: " << totalLines_ << "\n";
    out << "Valid lines: " << validLines() << "\n";
    out << "Malformed lines: " << malformedLines_ << "\n";
    out << "INFO: " << infoCount_ << "\n";
    out << "WARN: " << warnCount_ << "\n";
    out << "ERROR: " << errorCount_ << "\n";
    out << "DEBUG: " << debugCount_ << "\n";
    out << "Unique users: " << uniqueUsers() << "\n";
    out << "Max batch lines: " << maxBatchLines_ << "\n";
    out << "Approx max batch memory: " << maxBatchBytes_ << " bytes\n";
    out << "Processing time: " << std::fixed << std::setprecision(6) << processingTimeSeconds_ << " seconds\n";
    out << "Throughput: " << std::fixed << std::setprecision(0) << throughputLinesPerSecond_ << " lines/sec\n";

    printTopSection(out, "Top ERROR actions", topErrorActions(5));
    printTopSection(out, "Top ERROR IPs", topErrorIps(5));
    if (timeWindow != "none") {
        printTopSection(out, "Top time windows (" + timeWindow + ")", timeWindows(timeWindow, 8));
    }
}
