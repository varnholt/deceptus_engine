#pragma once

#include <string>
#include <vector>

/// \brief qt linguist's validation of one translation against its source text
///
/// finds placeholders (`{}`, `{0}`, `%s`, `%d`, `%1`) that differ, leading or trailing white space
/// that differs, a different ending punctuation mark (a japanese full stop matches a latin one)
/// and a different number of line breaks. an empty translation is not checked.
///
/// \return one sentence per problem, empty when the translation passes
[[nodiscard]] std::vector<std::string> checkTranslation(const std::string& source_text, const std::string& translation);
