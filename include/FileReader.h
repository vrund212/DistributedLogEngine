#ifndef DISTRIBUTED_LOG_ENGINE_FILE_READER_H
#define DISTRIBUTED_LOG_ENGINE_FILE_READER_H

#include "LogFilter.h"
#include "Metrics.h"

#include <cstddef>
#include <string>

class FileReader {
public:
    static Metrics processSingleThreaded(
        const std::string& filePath,
        const LogFilter& filter = LogFilter()
    );

    static Metrics processThreaded(
        const std::string& filePath,
        int threadCount,
        std::size_t batchSize,
        const LogFilter& filter = LogFilter()
    );

    static void splitFile(
        const std::string& filePath,
        int chunks,
        const std::string& outputDir
    );

    static Metrics processWorkerFile(
        const std::string& filePath,
        const LogFilter& filter = LogFilter()
    );

    static Metrics processCoordinator(
        const std::string& filePath,
        int chunks,
        const std::string& outputDir,
        int workerThreads,
        const LogFilter& filter = LogFilter()
    );
};

#endif
