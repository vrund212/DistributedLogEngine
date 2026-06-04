#ifndef DISTRIBUTED_LOG_ENGINE_LOG_PARSER_H
#define DISTRIBUTED_LOG_ENGINE_LOG_PARSER_H

#include <string>

struct ParsedLogEntry {
    std::string date;
    std::string time;
    std::string level;
    int userId = -1;
    std::string action;
    std::string ip;
    bool valid = false;
};

class LogParser {
public:
    static ParsedLogEntry parseLine(const std::string& line);
};

#endif
