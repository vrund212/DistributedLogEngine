#ifndef DISTRIBUTED_LOG_ENGINE_JSON_UTILS_H
#define DISTRIBUTED_LOG_ENGINE_JSON_UTILS_H

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>

class JsonUtils {
public:
    static std::string escape(const std::string& value);
    static std::string quote(const std::string& value);

    static std::uint64_t extractUnsigned(
        const std::string& jsonText,
        const std::string& key,
        std::uint64_t defaultValue = 0
    );

    static double extractDouble(
        const std::string& jsonText,
        const std::string& key,
        double defaultValue = 0.0
    );

    static std::unordered_map<std::string, std::uint64_t> extractStringUnsignedMap(
        const std::string& jsonText,
        const std::string& key
    );

    static std::unordered_set<int> extractIntSet(
        const std::string& jsonText,
        const std::string& key
    );
};

#endif
