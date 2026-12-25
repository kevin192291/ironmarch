#pragma once
// Small helpers for the sentences in the message log.

#include <cctype>
#include <string>

namespace im {

inline std::string article(const std::string& word) {
    return !word.empty() && std::string("AEIOUaeiou").find(word[0]) != std::string::npos ? "an" : "a";
}

inline std::string lower(std::string s) {
    if (!s.empty()) s[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[0])));
    return s;
}

}  // namespace im
