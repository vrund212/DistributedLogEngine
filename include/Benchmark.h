#ifndef DISTRIBUTED_LOG_ENGINE_BENCHMARK_H
#define DISTRIBUTED_LOG_ENGINE_BENCHMARK_H

#include "LogFilter.h"

#include <cstddef>
#include <string>

class Benchmark {
public:
    static void runBenchmark(
        const std::string& filePath,
        int threadCount,
        std::size_t batchSize,
        const LogFilter& filter = LogFilter()
    );
};

#endif
