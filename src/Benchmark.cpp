#include "Benchmark.h"

#include "FileReader.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct BenchmarkRow {
    std::string mode;
    double seconds = 0.0;
    std::uint64_t lines = 0;
    double throughput = 0.0;
    std::string improvement;
};

std::string formatPercent(double value, const std::string& label) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << value << "% " << label;
    return out.str();
}

void printConsoleTable(const std::vector<BenchmarkRow>& rows) {
    std::cout << std::left
              << std::setw(20) << "Mode"
              << std::right
              << std::setw(12) << "Time(s)"
              << std::setw(14) << "Lines"
              << std::setw(28) << "Throughput(lines/sec)"
              << "    Improvement\n";

    for (const BenchmarkRow& row : rows) {
        std::cout << std::left << std::setw(20) << row.mode
                  << std::right
                  << std::setw(12) << std::fixed << std::setprecision(4) << row.seconds
                  << std::setw(14) << row.lines
                  << std::setw(28) << std::fixed << std::setprecision(0) << row.throughput
                  << "    " << row.improvement << "\n";
    }
}

void writeMarkdownResults(const std::vector<BenchmarkRow>& rows, const std::string& filePath, int threadCount, std::size_t batchSize) {
    std::filesystem::create_directories("benchmarks");
    std::ofstream output("benchmarks/benchmark_results.md");
    if (!output) {
        throw std::runtime_error("Unable to write benchmarks/benchmark_results.md");
    }

    output << "# Benchmark Results\n\n";
    output << "These results are generated from an actual local benchmark run.\n\n";
    output << "- Input file: `" << filePath << "`\n";
    output << "- Worker threads: `" << threadCount << "`\n";
    output << "- Buffered batch size: `" << batchSize << "`\n\n";
    output << "| Mode | Time(s) | Lines | Throughput(lines/sec) | Improvement |\n";
    output << "| --- | ---: | ---: | ---: | --- |\n";

    for (const BenchmarkRow& row : rows) {
        output << "| " << row.mode
               << " | " << std::fixed << std::setprecision(4) << row.seconds
               << " | " << row.lines
               << " | " << std::fixed << std::setprecision(0) << row.throughput
               << " | " << row.improvement
               << " |\n";
    }
}

} // namespace

void Benchmark::runBenchmark(
    const std::string& filePath,
    int threadCount,
    std::size_t batchSize,
    const LogFilter& filter
) {
    if (threadCount <= 0) {
        throw std::invalid_argument("Thread count must be greater than zero");
    }
    if (batchSize == 0) {
        throw std::invalid_argument("Batch size must be greater than zero");
    }

    const std::size_t threadedBatchSize = std::min<std::size_t>(batchSize, 100);

    const Metrics single = FileReader::processSingleThreaded(filePath, filter);
    const Metrics threaded = FileReader::processThreaded(filePath, threadCount, threadedBatchSize, filter);
    const Metrics buffered = FileReader::processThreaded(filePath, threadCount, batchSize, filter);

    double latencyReduction = 0.0;
    if (single.processingTimeSeconds() > 0.0) {
        latencyReduction = (single.processingTimeSeconds() - threaded.processingTimeSeconds())
            / single.processingTimeSeconds() * 100.0;
    }

    double throughputImprovement = 0.0;
    if (threaded.throughputLinesPerSecond() > 0.0) {
        throughputImprovement = (buffered.throughputLinesPerSecond() - threaded.throughputLinesPerSecond())
            / threaded.throughputLinesPerSecond() * 100.0;
    }

    const std::vector<BenchmarkRow> rows = {
        {"Single-threaded", single.processingTimeSeconds(), single.totalLines(), single.throughputLinesPerSecond(), "baseline"},
        {"Threaded", threaded.processingTimeSeconds(), threaded.totalLines(), threaded.throughputLinesPerSecond(), formatPercent(latencyReduction, "latency reduction")},
        {"Buffered", buffered.processingTimeSeconds(), buffered.totalLines(), buffered.throughputLinesPerSecond(), formatPercent(throughputImprovement, "throughput improvement over threaded")}
    };

    printConsoleTable(rows);
    writeMarkdownResults(rows, filePath, threadCount, batchSize);
}
