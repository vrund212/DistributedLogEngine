#ifndef DISTRIBUTED_LOG_ENGINE_CLI_OPTIONS_H
#define DISTRIBUTED_LOG_ENGINE_CLI_OPTIONS_H

#include <cstddef>
#include <string>

struct CliOptions {
    std::string mode;
    std::string filePath;
    std::string outputPath;
    std::string resultPath;
    std::string filterLevel;
    std::string filterAction;
    std::string timeWindow = "minute";
    int filterUser = -1;
    int threads = 0;
    std::size_t batchSize = 10000;
    int chunks = 4;
    bool batchSizeProvided = false;
    bool filterUserProvided = false;
    bool help = false;
};

class CliOptionsParser {
public:
    static CliOptions parse(int argc, char* argv[]);
    static std::string helpText();
};

#endif
