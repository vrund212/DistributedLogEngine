#include "CliOptions.h"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_set>

namespace {

int defaultThreadCount() {
    const unsigned int detected = std::thread::hardware_concurrency();
    return detected == 0 ? 2 : static_cast<int>(detected);
}

bool requiresFile(const std::string& mode) {
    return mode == "single" || mode == "threaded" || mode == "buffered" ||
           mode == "benchmark" || mode == "split" || mode == "worker" ||
           mode == "coordinator";
}

int parsePositiveInt(const std::string& value, const std::string& optionName) {
    if (value.empty() || !std::all_of(value.begin(), value.end(), [](char ch) {
        return ch >= '0' && ch <= '9';
    })) {
        throw std::invalid_argument(optionName + " must be a positive integer");
    }

    const long parsed = std::stol(value);
    if (parsed <= 0 || parsed > 2147483647L) {
        throw std::invalid_argument(optionName + " must be a positive integer");
    }
    return static_cast<int>(parsed);
}

std::size_t parsePositiveSize(const std::string& value, const std::string& optionName) {
    if (value.empty() || !std::all_of(value.begin(), value.end(), [](char ch) {
        return ch >= '0' && ch <= '9';
    })) {
        throw std::invalid_argument(optionName + " must be a positive integer");
    }

    const unsigned long long parsed = std::stoull(value);
    if (parsed == 0) {
        throw std::invalid_argument(optionName + " must be greater than zero");
    }
    return static_cast<std::size_t>(parsed);
}

std::string requireValue(int& index, int argc, char* argv[], const std::string& optionName) {
    if (index + 1 >= argc) {
        throw std::invalid_argument(optionName + " requires a value");
    }
    ++index;
    return argv[index];
}

} // namespace

CliOptions CliOptionsParser::parse(int argc, char* argv[]) {
    CliOptions options;
    options.threads = defaultThreadCount();

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];

        if (arg == "--help" || arg == "-h") {
            options.help = true;
        } else if (arg == "--mode") {
            options.mode = requireValue(i, argc, argv, "--mode");
        } else if (arg == "--file") {
            options.filePath = requireValue(i, argc, argv, "--file");
        } else if (arg == "--threads") {
            options.threads = parsePositiveInt(requireValue(i, argc, argv, "--threads"), "--threads");
        } else if (arg == "--batch-size") {
            options.batchSize = parsePositiveSize(requireValue(i, argc, argv, "--batch-size"), "--batch-size");
            options.batchSizeProvided = true;
        } else if (arg == "--chunks") {
            options.chunks = parsePositiveInt(requireValue(i, argc, argv, "--chunks"), "--chunks");
        } else if (arg == "--output") {
            options.outputPath = requireValue(i, argc, argv, "--output");
        } else if (arg == "--result") {
            options.resultPath = requireValue(i, argc, argv, "--result");
        } else if (arg == "--filter-level") {
            options.filterLevel = requireValue(i, argc, argv, "--filter-level");
        } else if (arg == "--filter-action") {
            options.filterAction = requireValue(i, argc, argv, "--filter-action");
        } else if (arg == "--filter-user") {
            options.filterUser = parsePositiveInt(requireValue(i, argc, argv, "--filter-user"), "--filter-user");
            options.filterUserProvided = true;
        } else if (arg == "--time-window") {
            options.timeWindow = requireValue(i, argc, argv, "--time-window");
        } else {
            throw std::invalid_argument("Unknown option: " + arg);
        }
    }

    if (options.help) {
        return options;
    }

    const std::unordered_set<std::string> validModes = {
        "single", "threaded", "buffered", "benchmark", "split", "worker", "coordinator"
    };

    if (options.mode.empty()) {
        throw std::invalid_argument("Missing required option: --mode");
    }
    if (validModes.find(options.mode) == validModes.end()) {
        throw std::invalid_argument("Invalid mode: " + options.mode);
    }
    if (!options.filterLevel.empty()) {
        const std::unordered_set<std::string> validLevels = {"INFO", "WARN", "ERROR", "DEBUG"};
        if (validLevels.find(options.filterLevel) == validLevels.end()) {
            throw std::invalid_argument("--filter-level must be INFO, WARN, ERROR, or DEBUG");
        }
    }
    const std::unordered_set<std::string> validWindows = {"minute", "hour", "none"};
    if (validWindows.find(options.timeWindow) == validWindows.end()) {
        throw std::invalid_argument("--time-window must be minute, hour, or none");
    }
    if (requiresFile(options.mode) && options.filePath.empty()) {
        throw std::invalid_argument("Missing required option: --file");
    }
    if (options.mode == "worker" && options.resultPath.empty()) {
        throw std::invalid_argument("Worker mode requires --result");
    }
    if (options.mode == "split" && options.outputPath.empty()) {
        options.outputPath = "chunks";
    }
    if (options.mode == "coordinator" && options.outputPath.empty()) {
        options.outputPath = "distributed_results";
    }

    return options;
}

std::string CliOptionsParser::helpText() {
    return
        "DistributedLogEngine\n"
        "\n"
        "Usage:\n"
        "  DistributedLogEngine --mode single --file data/sample.log\n"
        "  DistributedLogEngine --mode threaded --file data/large.log --threads 8\n"
        "  DistributedLogEngine --mode buffered --file data/large.log --threads 8 --batch-size 10000\n"
        "  DistributedLogEngine --mode buffered --file data/large.log --filter-level ERROR --filter-action payment_failed\n"
        "  DistributedLogEngine --mode benchmark --file data/large.log --threads 8 --batch-size 10000\n"
        "  DistributedLogEngine --mode split --file data/large.log --chunks 4 --output chunks\n"
        "  DistributedLogEngine --mode worker --file chunks/chunk_0.log --result results/result_0.json\n"
        "  DistributedLogEngine --mode coordinator --file data/large.log --chunks 4 --output distributed_results\n"
        "\n"
        "Options:\n"
        "  --mode single|threaded|buffered|benchmark|split|worker|coordinator\n"
        "  --file PATH           Input log file\n"
        "  --threads N           Worker thread count\n"
        "  --batch-size N        Batch size for threaded/buffered parsing\n"
        "  --chunks N            Number of chunks for split/coordinator modes\n"
        "  --output PATH         Output folder for split/coordinator modes\n"
        "  --result PATH         Worker result JSON-like output file\n"
        "  --filter-level LEVEL  Include only INFO, WARN, ERROR, or DEBUG entries\n"
        "  --filter-action NAME  Include only entries with this action value\n"
        "  --filter-user ID      Include only entries for this user_id\n"
        "  --time-window VALUE   minute, hour, or none for summary aggregation\n"
        "  --help                Show this help text\n";
}
