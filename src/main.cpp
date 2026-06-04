#include "Benchmark.h"
#include "CliOptions.h"
#include "FileReader.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

std::size_t effectiveBatchSize(const CliOptions& options) {
    if (options.mode == "threaded" && !options.batchSizeProvided) {
        return 100;
    }
    return options.batchSize;
}

void writeWorkerResult(const std::string& resultPath, const Metrics& metrics) {
    const std::filesystem::path path(resultPath);
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path());
    }

    std::ofstream output(path);
    if (!output) {
        throw std::runtime_error("Unable to write result file: " + resultPath);
    }
    output << metrics.toJsonString();
}

LogFilter buildFilter(const CliOptions& options) {
    LogFilter filter;
    filter.level = options.filterLevel;
    filter.action = options.filterAction;
    filter.userId = options.filterUser;
    filter.hasUserId = options.filterUserProvided;
    return filter;
}

std::string describeFilters(const LogFilter& filter) {
    if (!filter.active()) {
        return "";
    }

    std::ostringstream out;
    bool first = true;
    if (!filter.level.empty()) {
        out << "level=" << filter.level;
        first = false;
    }
    if (!filter.action.empty()) {
        if (!first) {
            out << ", ";
        }
        out << "action=" << filter.action;
        first = false;
    }
    if (filter.hasUserId) {
        if (!first) {
            out << ", ";
        }
        out << "user_id=" << filter.userId;
    }
    return out.str();
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        const CliOptions options = CliOptionsParser::parse(argc, argv);

        if (options.help) {
            std::cout << CliOptionsParser::helpText();
            return 0;
        }

        const LogFilter filter = buildFilter(options);
        const std::string filterDescription = describeFilters(filter);

        if (options.mode == "single") {
            const Metrics metrics = FileReader::processSingleThreaded(options.filePath, filter);
            metrics.printSummary(std::cout, "single", options.filePath, 0, 0, filterDescription, options.timeWindow);
        } else if (options.mode == "threaded") {
            const std::size_t batchSize = effectiveBatchSize(options);
            const Metrics metrics = FileReader::processThreaded(options.filePath, options.threads, batchSize, filter);
            metrics.printSummary(std::cout, "threaded", options.filePath, options.threads, batchSize, filterDescription, options.timeWindow);
        } else if (options.mode == "buffered") {
            const Metrics metrics = FileReader::processThreaded(options.filePath, options.threads, options.batchSize, filter);
            metrics.printSummary(std::cout, "buffered", options.filePath, options.threads, options.batchSize, filterDescription, options.timeWindow);
        } else if (options.mode == "benchmark") {
            Benchmark::runBenchmark(options.filePath, options.threads, options.batchSize, filter);
        } else if (options.mode == "split") {
            FileReader::splitFile(options.filePath, options.chunks, options.outputPath);
            std::cout << "Split " << options.filePath << " into " << options.chunks
                      << " chunks under " << options.outputPath << "\n";
        } else if (options.mode == "worker") {
            const Metrics metrics = FileReader::processWorkerFile(options.filePath, filter);
            writeWorkerResult(options.resultPath, metrics);
            metrics.printSummary(std::cout, "worker", options.filePath, 0, 0, filterDescription, options.timeWindow);
            std::cout << "\nResult written to: " << options.resultPath << "\n";
        } else if (options.mode == "coordinator") {
            const Metrics metrics = FileReader::processCoordinator(
                options.filePath,
                options.chunks,
                options.outputPath,
                options.threads,
                filter
            );
            metrics.printSummary(std::cout, "coordinator", options.filePath, options.threads, 0, filterDescription, options.timeWindow);
            std::cout << "\nDistributed simulation output: " << options.outputPath << "\n";
        }

        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n\n";
        std::cerr << CliOptionsParser::helpText();
        return 1;
    }
}
