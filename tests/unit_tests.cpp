#include "CliOptions.h"
#include "FileReader.h"
#include "LogFilter.h"
#include "LogParser.h"
#include "Metrics.h"

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, const std::string& message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << "\n";
    }
}

template <typename Expected, typename Actual>
void expectEqual(const Expected& expected, const Actual& actual, const std::string& message) {
    if (!(expected == actual)) {
        ++failures;
        std::cerr << "FAIL: " << message << " expected=" << expected << " actual=" << actual << "\n";
    }
}

CliOptions parseArgs(const std::vector<std::string>& args) {
    std::vector<char*> rawArgs;
    rawArgs.reserve(args.size());
    for (const std::string& arg : args) {
        rawArgs.push_back(const_cast<char*>(arg.c_str()));
    }
    return CliOptionsParser::parse(static_cast<int>(rawArgs.size()), rawArgs.data());
}

void expectSampleMetrics(const Metrics& metrics, const std::string& label) {
    expectEqual<std::uint64_t>(11, metrics.totalLines(), label + " total lines");
    expectEqual<std::uint64_t>(10, metrics.validLines(), label + " valid lines");
    expectEqual<std::uint64_t>(1, metrics.malformedLines(), label + " malformed lines");
    expectEqual<std::uint64_t>(3, metrics.infoCount(), label + " INFO count");
    expectEqual<std::uint64_t>(2, metrics.warnCount(), label + " WARN count");
    expectEqual<std::uint64_t>(3, metrics.errorCount(), label + " ERROR count");
    expectEqual<std::uint64_t>(2, metrics.debugCount(), label + " DEBUG count");
    expectEqual<std::uint64_t>(10, metrics.uniqueUsers(), label + " unique users");
}

void testParser() {
    const ParsedLogEntry entry = LogParser::parseLine(
        "2026-06-03 10:15:30 ERROR user_id=492 action=payment_failed ip=10.0.0.6"
    );

    expect(entry.valid, "valid log line parses");
    expectEqual(std::string("2026-06-03"), entry.date, "parser date");
    expectEqual(std::string("10:15:30"), entry.time, "parser time");
    expectEqual(std::string("ERROR"), entry.level, "parser level");
    expectEqual(492, entry.userId, "parser user id");
    expectEqual(std::string("payment_failed"), entry.action, "parser action");
    expectEqual(std::string("10.0.0.6"), entry.ip, "parser ip");

    expect(!LogParser::parseLine("not a log").valid, "short malformed line is invalid");
    expect(!LogParser::parseLine("2026-06-03 10:15:30 ERROR action=payment_failed ip=10.0.0.6").valid,
           "missing user_id is invalid");
    expect(!LogParser::parseLine("2026-06-03 10:15:30 ERROR user_id=42 action=payment_failed ip=999.0.0.1").valid,
           "invalid IPv4 address is invalid");
}

void testCliOptions() {
    const CliOptions options = parseArgs({
        "DistributedLogEngine",
        "--mode",
        "buffered",
        "--file",
        "data/sample.log",
        "--threads",
        "4",
        "--batch-size",
        "1000",
        "--filter-level",
        "ERROR",
        "--filter-user",
        "42",
        "--time-window",
        "hour"
    });

    expectEqual(std::string("buffered"), options.mode, "CLI mode");
    expectEqual(std::string("data/sample.log"), options.filePath, "CLI file path");
    expectEqual(4, options.threads, "CLI threads");
    expectEqual<std::size_t>(1000, options.batchSize, "CLI batch size");
    expectEqual(std::string("ERROR"), options.filterLevel, "CLI filter level");
    expectEqual(42, options.filterUser, "CLI filter user");
    expect(options.filterUserProvided, "CLI filter user flag");
    expectEqual(std::string("hour"), options.timeWindow, "CLI time window");

    bool threw = false;
    try {
        parseArgs({"DistributedLogEngine", "--mode", "buffered", "--file", "data/sample.log", "--threads", "0"});
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    expect(threw, "CLI rejects non-positive thread count");
}

void testMetrics() {
    Metrics metrics;
    metrics.addEntry(LogParser::parseLine("2026-06-03 10:15:30 ERROR user_id=492 action=payment_failed ip=10.0.0.6"));
    metrics.addEntry(LogParser::parseLine("2026-06-03 10:15:31 ERROR user_id=493 action=payment_failed ip=10.0.0.7"));
    metrics.addEntry(LogParser::parseLine("2026-06-03 11:01:00 INFO user_id=494 action=login ip=10.0.0.8"));
    metrics.addEntry(LogParser::parseLine("malformed"));
    metrics.setProcessingTime(2.0);

    expectEqual<std::uint64_t>(4, metrics.totalLines(), "metrics total lines");
    expectEqual<std::uint64_t>(3, metrics.validLines(), "metrics valid lines");
    expectEqual<std::uint64_t>(1, metrics.malformedLines(), "metrics malformed lines");
    expectEqual<std::uint64_t>(2, metrics.errorCount(), "metrics error count");
    expectEqual<std::uint64_t>(1, metrics.infoCount(), "metrics info count");
    expectEqual<std::uint64_t>(3, metrics.uniqueUsers(), "metrics unique users");
    expect(metrics.throughputLinesPerSecond() > 0.0, "metrics throughput is calculated");

    const std::vector<TopCount> topErrors = metrics.topErrorActions(1);
    expectEqual<std::size_t>(1, topErrors.size(), "top error action size");
    expectEqual(std::string("payment_failed"), topErrors.front().key, "top error action key");
    expectEqual<std::uint64_t>(2, topErrors.front().count, "top error action count");

    const Metrics restored = Metrics::fromJsonString(metrics.toJsonString());
    expectEqual(metrics.totalLines(), restored.totalLines(), "metrics JSON total lines");
    expectEqual(metrics.errorCount(), restored.errorCount(), "metrics JSON error count");
    expectEqual(metrics.uniqueUsers(), restored.uniqueUsers(), "metrics JSON unique users");
}

void testFileReaderModes() {
    const std::string sampleFile = "tests/sample_validation.log";

    const Metrics single = FileReader::processSingleThreaded(sampleFile);
    expectSampleMetrics(single, "single-threaded sample");
    expectEqual<std::size_t>(1, single.maxBatchLines(), "single max batch lines");

    const Metrics threaded = FileReader::processThreaded(sampleFile, 2, 3);
    expectSampleMetrics(threaded, "threaded sample");
    expectEqual<std::size_t>(3, threaded.maxBatchLines(), "threaded max batch lines");

    LogFilter errorFilter;
    errorFilter.level = "ERROR";
    const Metrics filtered = FileReader::processThreaded(sampleFile, 2, 3, errorFilter);
    expectEqual<std::uint64_t>(3, filtered.totalLines(), "filtered total lines");
    expectEqual<std::uint64_t>(3, filtered.validLines(), "filtered valid lines");
    expectEqual<std::uint64_t>(0, filtered.malformedLines(), "filtered malformed lines");
    expectEqual<std::uint64_t>(3, filtered.errorCount(), "filtered error count");
    expectEqual<std::uint64_t>(3, filtered.uniqueUsers(), "filtered unique users");
}

void testCoordinatorMode() {
    const std::filesystem::path outputDir =
        std::filesystem::temp_directory_path() / "distributed_log_engine_unit_tests";

    std::filesystem::remove_all(outputDir);
    const Metrics coordinator = FileReader::processCoordinator(
        "tests/sample_validation.log",
        4,
        outputDir.string(),
        2
    );

    expectSampleMetrics(coordinator, "coordinator sample");
    expect(std::filesystem::exists(outputDir / "chunks" / "chunk_0.log"), "coordinator writes chunk files");
    expect(std::filesystem::exists(outputDir / "results" / "result_0.json"), "coordinator writes result files");
    std::filesystem::remove_all(outputDir);
}

} // namespace

int main() {
    testParser();
    testCliOptions();
    testMetrics();
    testFileReaderModes();
    testCoordinatorMode();

    if (failures != 0) {
        std::cerr << failures << " test failure(s)\n";
        return 1;
    }

    std::cout << "All unit tests passed\n";
    return 0;
}
