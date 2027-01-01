/**
 * @file
 * @brief Locale-aware alphabetical sorting.
 */
#pragma once

#include <algorithm>
#include <cstddef>
// #include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace subdromos::core {
/**
 * @brief Returns a key whose byte order matches the alphabetical order of the user's language. Case
 * and accents are only significant between otherwise identical strings.
 * @param text String to transform.
 * @return The sort key.
 */
std::string collation_key(const std::string &text);

/**
 * @brief Sorts items alphabetically. The sort is stable.
 * @tparam T Item type, must be movable.
 * @tparam Name Callable returning the string of an item.
 * @param items Items to sort in place.
 * @param name Returns the string by which an item is sorted.
 */
template<typename T, typename Name>
void sort_by_name(std::vector<T> &items, Name name) {
    // Keys are expensive to compute, so each one is computed only once.
    std::vector<std::pair<std::string, std::size_t>> keys;
    keys.reserve(items.size());
    for(std::size_t i = 0; i < items.size(); ++i) keys.emplace_back(collation_key(name(items[i])), i);
    std::sort(keys.begin(), keys.end());

    std::vector<T> sorted;
    sorted.reserve(items.size());
    for(const auto &[key, i] : keys) sorted.push_back(std::move(items[i]));
    items = std::move(sorted);
}
}
