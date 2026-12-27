/**
 * @file
 * @brief Implementation of locale-aware sorting.
 */

#include "collation.hpp"

#include <locale.h>
#include <string.h>

namespace subdromos::core {
namespace {
/**
 * @brief Finds a locale that provides an alphabetical order. The global locale is left unchanged, as it
 * affects how numbers are parsed and formatted.
 * @return The user's locale or a fallback, owned by the caller, or 0 if none is suitable.
 */
locale_t find_locale() {
    for(const char *name : {"", "en_US.UTF-8"}) {
        const locale_t locale = newlocale(LC_CTYPE_MASK | LC_COLLATE_MASK, name, static_cast<locale_t>(0));
        if(locale == static_cast<locale_t>(0)) continue;
        // The C and C.UTF-8 locales compare bytes, which places all uppercase letters first.
        if(strcoll_l("a", "B", locale) < 0) return locale;
        freelocale(locale);
    }
    return static_cast<locale_t>(0);
}
}

std::string collation_key(const std::string &text) {
    static const locale_t locale = find_locale(); // Intentionally never freed

    if(locale == static_cast<locale_t>(0)) {
        std::string key = text;
        for(char &c : key) {
            if(c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return key;
    }

    std::string key(text.size() * 4 + 16, '\0');
    std::size_t size = strxfrm_l(key.data(), text.c_str(), key.size(), locale);
    if(size >= key.size()) {
        key.resize(size + 1);
        size = strxfrm_l(key.data(), text.c_str(), key.size(), locale);
    }
    key.resize(size);
    return key;
}
}
