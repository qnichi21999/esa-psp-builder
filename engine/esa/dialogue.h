#pragma once
#include "common.h"

namespace esa {
inline std::string dialogue_page(const std::string &raw) {
    std::string page = lowercase_string(raw);
    // Fusion reads up to the first NUL. Keep the end token reachable.
    const auto nul = page.find('\0');
    if (nul != std::string::npos) page.resize(nul);
    if (page.empty()) page = "...";
    if (page.back() != '\305' && page.back() != '\326')
        page += '\326';
    return page;
}
}
