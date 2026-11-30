#pragma once
#include <string>
#include <vector>

namespace rme {
constexpr unsigned pairCount(unsigned channels) { return channels / 2 + channels % 2; }
inline std::string pairLabel(const std::string& first, const std::string& second, unsigned pair) {
    if (first.empty() || second.empty())
        return "CH " + std::to_string(pair * 2 + 1) + "/" + std::to_string(pair * 2 + 2);
    if (first == second) return first;
    auto left = first.find_last_of(' ');
    auto right = second.find_last_of(' ');
    if (left != std::string::npos && right != std::string::npos &&
        first.substr(0, left) == second.substr(0, right)) {
        auto a = first.substr(left + 1), b = second.substr(right + 1);
        if (a == "L" && b == "R") return first.substr(0, left);
        if (!a.empty() && !b.empty() && a.find_first_not_of("0123456789") == std::string::npos &&
            b.find_first_not_of("0123456789") == std::string::npos)
            return first + "/" + b;
    }
    return first + " / " + second;
}
inline int resolvePair(const std::vector<std::string>& names, int saved, const std::string& name) {
    if (saved >= 0 && size_t(saved) < names.size() && (name.empty() || names[saved] == name)) return saved;
    int found = -1;
    if (!name.empty()) for (size_t i=0; i<names.size(); ++i) {
        if (names[i] != name) continue;
        if (found != -1) return -1;
        found = int(i);
    }
    return found;
}
inline std::string hardwareKey(const std::string& uid, const std::string& model,
                               const std::string& serial, const std::string& name) {
    // Length prefixes avoid collisions when a driver reuses a UID across models.
    std::string key = "rme-device-v2";
    for (const auto& part : {uid, model, serial.empty() ? name : serial})
        key += "|" + std::to_string(part.size()) + ":" + part;
    return key;
}
}
