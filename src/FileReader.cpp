#include "FileReader.h"

#include "BlockingQueue.h"
#include "LogParser.h"
#include "ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

using Clock = std::chrono::high_resolution_clock;

double secondsSince(Clock::time_point start, Clock::time_point end) {
    return std::chrono::duration<double>(end - start).count();
}

std::uint64_t countLines(const std::string& filePath) {
    std::ifstream input(filePath);
    if (!input) {
        throw std::runtime_error("Unable to open input file: " + filePath);
    }

    std::uint64_t lines = 0;
    std::string line;
    while (std::getline(input, line)) {
        ++lines;
    }
    return lines;
}

std::filesystem::path chunkPath(const std::string& outputDir, int index) {
    return std::filesystem::path(outputDir) / ("chunk_" + std::to_string(index) + ".log");
}

std::filesystem::path resultPath(const std::string& outputDir, int index) {
    return std::filesystem::path(outputDir) / ("result_" + std::to_string(index) + ".json");
}

std::string readWholeFile(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("Unable to open result file: " + path.string());
    }

    return std::string(
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>()
    );
}

void writeResultFile(const std::filesystem::path& path, const Metrics& metrics) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path);
    if (!output) {
        throw std::runtime_error("Unable to write result file: " + path.string());
    }
    output << metrics.toJsonString();
}

std::size_t estimateBatchBytes(std::size_t lineCount, std::size_t payloadBytes) {
    return payloadBytes + lineCount * sizeof(std::string);
}

} // namespace

Metrics FileReader::processSingleThreaded(const std::string& filePath, const LogFilter& filter) {
    std::ifstream input(filePath);
    if (!input) {
        throw std::runtime_error("Unable to open input file: " + filePath);
    }

    Metrics metrics;
    std::string line;

    const auto start = Clock::now();
    while (std::getline(input, line)) {
        metrics.recordBatchMemory(1, estimateBatchBytes(1, line.size()));
        const ParsedLogEntry entry = LogParser::parseLine(line);
        if (filter.matches(entry)) {
            metrics.addEntry(entry);
        }
    }
    const auto end = Clock::now();

    metrics.setProcessingTime(secondsSince(start, end));
    return metrics;
}

Metrics FileReader::processThreaded(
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

    std::ifstream input(filePath);
    if (!input) {
        throw std::runtime_error("Unable to open input file: " + filePath);
    }

    BlockingQueue<std::vector<std::string>> queue;
    std::vector<Metrics> workerMetrics(static_cast<std::size_t>(threadCount));
    std::vector<std::thread> workers;
    workers.reserve(static_cast<std::size_t>(threadCount));

    const auto start = Clock::now();

    for (int i = 0; i < threadCount; ++i) {
        workers.emplace_back([&queue, &workerMetrics, i, filter]() {
            std::vector<std::string> batch;
            while (queue.pop(batch)) {
                for (const std::string& line : batch) {
                    const ParsedLogEntry entry = LogParser::parseLine(line);
                    if (filter.matches(entry)) {
                        workerMetrics[static_cast<std::size_t>(i)].addEntry(entry);
                    }
                }
                batch.clear();
            }
        });
    }

    std::vector<std::string> batch;
    batch.reserve(batchSize);

    std::size_t batchPayloadBytes = 0;
    std::size_t maxBatchLines = 0;
    std::size_t maxBatchBytes = 0;
    std::string line;
    while (std::getline(input, line)) {
        batchPayloadBytes += line.size();
        batch.emplace_back(std::move(line));
        if (batch.size() >= batchSize) {
            maxBatchLines = std::max(maxBatchLines, batch.size());
            maxBatchBytes = std::max(maxBatchBytes, estimateBatchBytes(batch.size(), batchPayloadBytes));
            queue.push(std::move(batch));
            batch = std::vector<std::string>();
            batch.reserve(batchSize);
            batchPayloadBytes = 0;
        }
    }

    if (!batch.empty()) {
        maxBatchLines = std::max(maxBatchLines, batch.size());
        maxBatchBytes = std::max(maxBatchBytes, estimateBatchBytes(batch.size(), batchPayloadBytes));
        queue.push(std::move(batch));
    }

    queue.close();
    for (std::thread& worker : workers) {
        worker.join();
    }

    Metrics combined;
    for (const Metrics& localMetrics : workerMetrics) {
        combined.merge(localMetrics);
    }
    combined.recordBatchMemory(maxBatchLines, maxBatchBytes);

    const auto end = Clock::now();
    combined.setProcessingTime(secondsSince(start, end));
    return combined;
}

void FileReader::splitFile(
    const std::string& filePath,
    int chunks,
    const std::string& outputDir
) {
    if (chunks <= 0) {
        throw std::invalid_argument("Chunk count must be greater than zero");
    }

    const std::uint64_t totalLines = countLines(filePath);
    const std::uint64_t linesPerChunk = std::max<std::uint64_t>(
        1,
        (totalLines + static_cast<std::uint64_t>(chunks) - 1) / static_cast<std::uint64_t>(chunks)
    );

    std::error_code error;
    std::filesystem::create_directories(outputDir, error);
    if (error) {
        throw std::runtime_error("Unable to create output directory: " + outputDir + " (" + error.message() + ")");
    }

    std::ifstream input(filePath);
    if (!input) {
        throw std::runtime_error("Unable to open input file: " + filePath);
    }

    int currentChunk = 0;
    std::uint64_t lineInChunk = 0;
    std::ofstream output(chunkPath(outputDir, currentChunk));
    if (!output) {
        throw std::runtime_error("Unable to create chunk file: " + chunkPath(outputDir, currentChunk).string());
    }

    std::string line;
    while (std::getline(input, line)) {
        if (lineInChunk >= linesPerChunk && currentChunk + 1 < chunks) {
            output.close();
            ++currentChunk;
            lineInChunk = 0;
            output.open(chunkPath(outputDir, currentChunk));
            if (!output) {
                throw std::runtime_error("Unable to create chunk file: " + chunkPath(outputDir, currentChunk).string());
            }
        }

        output << line << '\n';
        ++lineInChunk;
    }

    output.close();

    for (int i = currentChunk + 1; i < chunks; ++i) {
        std::ofstream emptyChunk(chunkPath(outputDir, i));
        if (!emptyChunk) {
            throw std::runtime_error("Unable to create empty chunk file: " + chunkPath(outputDir, i).string());
        }
    }
}

Metrics FileReader::processWorkerFile(const std::string& filePath, const LogFilter& filter) {
    return processSingleThreaded(filePath, filter);
}

Metrics FileReader::processCoordinator(
    const std::string& filePath,
    int chunks,
    const std::string& outputDir,
    int workerThreads,
    const LogFilter& filter
) {
    if (chunks <= 0) {
        throw std::invalid_argument("Chunk count must be greater than zero");
    }
    if (workerThreads <= 0) {
        workerThreads = std::max(1, static_cast<int>(std::thread::hardware_concurrency()));
    }

    const auto start = Clock::now();

    const std::filesystem::path baseDir(outputDir);
    const std::filesystem::path chunkDir = baseDir / "chunks";
    const std::filesystem::path resultsDir = baseDir / "results";

    std::filesystem::create_directories(baseDir);
    std::filesystem::create_directories(resultsDir);

    splitFile(filePath, chunks, chunkDir.string());

    ThreadPool pool(static_cast<std::size_t>(std::min(workerThreads, chunks)));
    std::mutex errorMutex;
    std::vector<std::string> errors;

    for (int i = 0; i < chunks; ++i) {
        pool.enqueue([chunkDir, resultsDir, i, &errorMutex, &errors, filter]() {
            try {
                const Metrics metrics = FileReader::processWorkerFile(chunkPath(chunkDir.string(), i).string(), filter);
                writeResultFile(resultPath(resultsDir.string(), i), metrics);
            } catch (const std::exception& ex) {
                std::lock_guard<std::mutex> lock(errorMutex);
                errors.push_back(ex.what());
            }
        });
    }

    pool.wait();
    pool.shutdown();

    if (!errors.empty()) {
        throw std::runtime_error("Coordinator worker failed: " + errors.front());
    }

    Metrics combined;
    for (int i = 0; i < chunks; ++i) {
        const std::string jsonText = readWholeFile(resultPath(resultsDir.string(), i));
        combined.merge(Metrics::fromJsonString(jsonText));
    }

    const auto end = Clock::now();
    combined.setProcessingTime(secondsSince(start, end));
    return combined;
}
