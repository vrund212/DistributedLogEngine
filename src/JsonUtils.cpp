#include "JsonUtils.h"

#include <cctype>
#include <cstdlib>
#include <string>

namespace {

std::size_t findValueStart(const std::string& jsonText, const std::string& key) {
    const std::string quotedKey = "\"" + key + "\"";
    const std::size_t keyPos = jsonText.find(quotedKey);
    if (keyPos == std::string::npos) {
        return std::string::npos;
    }

    const std::size_t colonPos = jsonText.find(':', keyPos + quotedKey.size());
    if (colonPos == std::string::npos) {
        return std::string::npos;
    }

    std::size_t valueStart = colonPos + 1;
    while (valueStart < jsonText.size() && std::isspace(static_cast<unsigned char>(jsonText[valueStart]))) {
        ++valueStart;
    }
    return valueStart;
}

std::string extractBalancedBody(const std::string& jsonText, const std::string& key, char open, char close) {
    const std::size_t valueStart = findValueStart(jsonText, key);
    if (valueStart == std::string::npos || valueStart >= jsonText.size() || jsonText[valueStart] != open) {
        return {};
    }

    int depth = 0;
    bool inString = false;
    bool escaped = false;
    for (std::size_t i = valueStart; i < jsonText.size(); ++i) {
        const char ch = jsonText[i];

        if (escaped) {
            escaped = false;
            continue;
        }
        if (ch == '\\' && inString) {
            escaped = true;
            continue;
        }
        if (ch == '"') {
            inString = !inString;
            continue;
        }
        if (inString) {
            continue;
        }

        if (ch == open) {
            ++depth;
        } else if (ch == close) {
            --depth;
            if (depth == 0) {
                return jsonText.substr(valueStart + 1, i - valueStart - 1);
            }
        }
    }

    return {};
}

std::string parseQuotedString(const std::string& text, std::size_t& pos) {
    if (pos >= text.size() || text[pos] != '"') {
        return {};
    }

    ++pos;
    std::string value;
    bool escaped = false;
    while (pos < text.size()) {
        const char ch = text[pos++];
        if (escaped) {
            switch (ch) {
                case 'n':
                    value.push_back('\n');
                    break;
                case 'r':
                    value.push_back('\r');
                    break;
                case 't':
                    value.push_back('\t');
                    break;
                default:
                    value.push_back(ch);
                    break;
            }
            escaped = false;
        } else if (ch == '\\') {
            escaped = true;
        } else if (ch == '"') {
            break;
        } else {
            value.push_back(ch);
        }
    }

    return value;
}

void skipSeparators(const std::string& text, std::size_t& pos) {
    while (pos < text.size() && (std::isspace(static_cast<unsigned char>(text[pos])) || text[pos] == ',')) {
        ++pos;
    }
}

} // namespace

std::string JsonUtils::escape(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());

    for (char ch : value) {
        switch (ch) {
            case '\\':
                escaped += "\\\\";
                break;
            case '"':
                escaped += "\\\"";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped.push_back(ch);
                break;
        }
    }

    return escaped;
}

std::string JsonUtils::quote(const std::string& value) {
    return "\"" + escape(value) + "\"";
}

std::uint64_t JsonUtils::extractUnsigned(
    const std::string& jsonText,
    const std::string& key,
    std::uint64_t defaultValue
) {
    const std::size_t valueStart = findValueStart(jsonText, key);
    if (valueStart == std::string::npos) {
        return defaultValue;
    }

    const char* begin = jsonText.c_str() + valueStart;
    char* end = nullptr;
    const unsigned long long value = std::strtoull(begin, &end, 10);
    if (end == begin) {
        return defaultValue;
    }
    return static_cast<std::uint64_t>(value);
}

double JsonUtils::extractDouble(
    const std::string& jsonText,
    const std::string& key,
    double defaultValue
) {
    const std::size_t valueStart = findValueStart(jsonText, key);
    if (valueStart == std::string::npos) {
        return defaultValue;
    }

    const char* begin = jsonText.c_str() + valueStart;
    char* end = nullptr;
    const double value = std::strtod(begin, &end);
    if (end == begin) {
        return defaultValue;
    }
    return value;
}

std::unordered_map<std::string, std::uint64_t> JsonUtils::extractStringUnsignedMap(
    const std::string& jsonText,
    const std::string& key
) {
    std::unordered_map<std::string, std::uint64_t> values;
    const std::string body = extractBalancedBody(jsonText, key, '{', '}');
    std::size_t pos = 0;

    while (pos < body.size()) {
        skipSeparators(body, pos);
        if (pos >= body.size()) {
            break;
        }

        const std::string mapKey = parseQuotedString(body, pos);
        skipSeparators(body, pos);
        if (pos >= body.size() || body[pos] != ':') {
            break;
        }

        ++pos;
        skipSeparators(body, pos);
        const char* begin = body.c_str() + pos;
        char* end = nullptr;
        const unsigned long long value = std::strtoull(begin, &end, 10);
        if (end == begin) {
            break;
        }

        values[mapKey] = static_cast<std::uint64_t>(value);
        pos = static_cast<std::size_t>(end - body.c_str());
    }

    return values;
}

std::unordered_set<int> JsonUtils::extractIntSet(const std::string& jsonText, const std::string& key) {
    std::unordered_set<int> values;
    const std::string body = extractBalancedBody(jsonText, key, '[', ']');
    std::size_t pos = 0;

    while (pos < body.size()) {
        skipSeparators(body, pos);
        if (pos >= body.size()) {
            break;
        }

        const char* begin = body.c_str() + pos;
        char* end = nullptr;
        const long value = std::strtol(begin, &end, 10);
        if (end == begin) {
            break;
        }

        values.insert(static_cast<int>(value));
        pos = static_cast<std::size_t>(end - body.c_str());
    }

    return values;
}
