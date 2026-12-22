// SPDX-License-Identifier: GPL-2.0-only
// Screen text, kept apart from the code that shows it (from version 1.1 on), so that the
// Bahasa Indonesia interface (F-CLS4, version 1.4) is mostly a matter of filling in this table.
#pragma once

#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace cpulab::viewmodel {

enum class Language { English, Indonesian };

/// The screen text for a key, such as "presentation.title". A key with no Indonesian text yet
/// gives the English text. An unknown key gives the key itself, so a mistake shows on screen
/// instead of an empty label (the tests check that every key used is in the table).
[[nodiscard]] std::string_view text(std::string_view key, Language language = Language::English);

/// Puts values into a text: "{1}" becomes the first value, "{2}" the second, and so on. A slot
/// with no value stays as it is. Translations can move the slots, so order is free.
[[nodiscard]] std::string fill(std::string_view pattern,
                               std::initializer_list<std::string_view> values);

/// Every key in the table, in table order.
[[nodiscard]] std::vector<std::string_view> textKeys();

} // namespace cpulab::viewmodel
