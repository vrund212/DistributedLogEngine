#ifndef DISTRIBUTED_LOG_ENGINE_LOG_FILTER_H
#define DISTRIBUTED_LOG_ENGINE_LOG_FILTER_H

#include "LogParser.h"

#include <string>

struct LogFilter {
    std::string level;
    std::string action;
    int userId = -1;
    bool hasUserId = false;

    bool active() const {
        return !level.empty() || !action.empty() || hasUserId;
    }

    bool matches(const ParsedLogEntry& entry) const {
        if (!entry.valid) {
            return !active();
        }
        if (!level.empty() && entry.level != level) {
            return false;
        }
        if (!action.empty() && entry.action != action) {
            return false;
        }
        if (hasUserId && entry.userId != userId) {
            return false;
        }
        return true;
    }
};

#endif
