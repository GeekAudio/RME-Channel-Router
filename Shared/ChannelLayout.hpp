#pragma once
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace rme {
enum class HardwareFamily { Other, RME, TotalMix };

// Core Audio may provide only a generic USB manufacturer in class-compliant
// mode. Use the hardware identifiers too, without assuming a channel layout.
inline HardwareFamily hardwareFamily(const std::string& maker, const std::string& name,
                                     const std::string& model, const std::string& uid) {
    if (uid.starts_with("com.geekaudio.rme.")) return HardwareFamily::Other;
    std::string identity = " ";
    for (const auto* field : {&maker, &name, &model, &uid}) {
        for (unsigned char c : *field) {
            if (std::isalnum(c)) identity += static_cast<char>(std::tolower(c));
            else if (identity.back() != ' ') identity += ' ';
        }
        if (identity.back() != ' ') identity += ' ';
    }
    auto contains = [&](std::string_view text) { return identity.find(text) != std::string::npos; };
    if (contains(" adi 2 ") || contains(" adi2 ") || contains(" octamic ") ||
        contains(" octamicxtc ") || contains(" adi 2pro") || contains(" adi 2dac") ||
        contains(" adi2pro") || contains(" adi2dac"))
        return HardwareFamily::RME;
    for (auto series : {" fireface", " babyface", " digiface", " madiface", " multiface",
                        " hammerfall", " hdsp", " raydat ", " aio pro ", " aox d ", " aox m "}) {
        if (contains(series)) return HardwareFamily::TotalMix;
    }
    if (name.starts_with("USB.IO") || name.starts_with("USB.MADI")) return HardwareFamily::TotalMix;
    if (contains(" rme ") || contains(" rmeaudio") || contains(" rmeusb") ||
        contains(" rmehdsp") || contains(" rmefireface") || contains(" rmefirewire")) {
        if (contains(" rpm ") || contains(" aio ") || contains(" aox ") || contains(" ufx ") ||
            contains(" ucx ") || contains(" madi fx ") || contains(" usb io ") ||
            contains(" usb madi ")) return HardwareFamily::TotalMix;
        return HardwareFamily::RME;
    }
    return HardwareFamily::Other;
}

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
