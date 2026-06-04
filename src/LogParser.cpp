#include "LogParser.h"

#include <cctype>
#include <string>

namespace {

bool isKnownLevel(const std::string& level) {
    return level == "INFO" || level == "WARN" || level == "ERROR" || level == "DEBUG";
}

bool parsePositiveInteger(const std::string& value, int& output) {
    if (value.empty()) {
        return false;
    }

    int result = 0;
    for (char ch : value) {
        if (!std::isdigit(static_cast<unsigned char>(ch))) {
            return false;
        }

        const int digit = ch - '0';
        if (result > (2147483647 - digit) / 10) {
            return false;
        }
        result = result * 10 + digit;
    }

    output = result;
    return true;
}

std::string extractTokenValue(const std::string& line, const std::string& key) {
    const std::size_t start = line.find(key);
    if (start == std::string::npos) {
        return {};
    }

    const std::size_t valueStart = start + key.size();
    const std::size_t valueEnd = line.find(' ', valueStart);
    if (valueEnd == std::string::npos) {
        return line.substr(valueStart);
    }

    return line.substr(valueStart, valueEnd - valueStart);
}

bool looksLikeDate(const std::string& date) {
    if (date.size() != 10) {
        return false;
    }

    for (std::size_t i = 0; i < date.size(); ++i) {
        if (i == 4 || i == 7) {
            if (date[i] != '-') {
                return false;
            }
        } else if (!std::isdigit(static_cast<unsigned char>(date[i]))) {
            return false;
        }
    }

    return true;
}

bool looksLikeTime(const std::string& time) {
    if (time.size() != 8) {
        return false;
    }

    for (std::size_t i = 0; i < time.size(); ++i) {
        if (i == 2 || i == 5) {
            if (time[i] != ':') {
                return false;
            }
        } else if (!std::isdigit(static_cast<unsigned char>(time[i]))) {
            return false;
        }
    }

    return true;
}

bool looksLikeIp(const std::string& ip) {
    if (ip.empty()) {
        return false;
    }

    int dotCount = 0;
    int digitsInSegment = 0;
    int segmentValue = 0;

    for (char ch : ip) {
        if (std::isdigit(static_cast<unsigned char>(ch))) {
            segmentValue = segmentValue * 10 + (ch - '0');
            ++digitsInSegment;
            if (digitsInSegment > 3 || segmentValue > 255) {
                return false;
            }
        } else if (ch == '.') {
            if (digitsInSegment == 0) {
                return false;
            }
            ++dotCount;
            digitsInSegment = 0;
            segmentValue = 0;
        } else {
            return false;
        }
    }

    return dotCount == 3 && digitsInSegment > 0;
}

} // namespace

ParsedLogEntry LogParser::parseLine(const std::string& line) {
    ParsedLogEntry entry;

    if (line.size() < 24) {
        return entry;
    }

    entry.date = line.substr(0, 10);
    entry.time = line.substr(11, 8);

    if (line[10] != ' ' || line[19] != ' ' || !looksLikeDate(entry.date) || !looksLikeTime(entry.time)) {
        return entry;
    }

    const std::size_t levelStart = 20;
    const std::size_t levelEnd = line.find(' ', levelStart);
    if (levelEnd == std::string::npos) {
        return entry;
    }

    entry.level = line.substr(levelStart, levelEnd - levelStart);
    if (!isKnownLevel(entry.level)) {
        return entry;
    }

    const std::string userText = extractTokenValue(line, "user_id=");
    entry.action = extractTokenValue(line, "action=");
    entry.ip = extractTokenValue(line, "ip=");

    if (!parsePositiveInteger(userText, entry.userId) || entry.action.empty() || !looksLikeIp(entry.ip)) {
        return entry;
    }

    entry.valid = true;
    return entry;
}
