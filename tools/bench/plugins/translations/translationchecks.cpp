#include "translationchecks.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <regex>
#include <string_view>

namespace
{
enum class EndingPunctuation
{
   Ellipsis,
   FullStop,
   ExclamationMark,
   QuestionMark,
   Colon,
   Semicolon,
};

/// \brief a way to write an ending punctuation mark; scripts such as japanese have their own
struct PunctuationSpelling
{
   std::string_view _text;
   EndingPunctuation _punctuation;
};

// longer spellings first, so "..." is an ellipsis rather than a full stop
constexpr std::array punctuation_spellings{
   PunctuationSpelling{"...", EndingPunctuation::Ellipsis},
   PunctuationSpelling{"…", EndingPunctuation::Ellipsis},
   PunctuationSpelling{".", EndingPunctuation::FullStop},
   PunctuationSpelling{"。", EndingPunctuation::FullStop},
   PunctuationSpelling{"．", EndingPunctuation::FullStop},
   PunctuationSpelling{"!", EndingPunctuation::ExclamationMark},
   PunctuationSpelling{"！", EndingPunctuation::ExclamationMark},
   PunctuationSpelling{"?", EndingPunctuation::QuestionMark},
   PunctuationSpelling{"？", EndingPunctuation::QuestionMark},
   PunctuationSpelling{":", EndingPunctuation::Colon},
   PunctuationSpelling{"：", EndingPunctuation::Colon},
   PunctuationSpelling{";", EndingPunctuation::Semicolon},
   PunctuationSpelling{"；", EndingPunctuation::Semicolon},
};

/// \brief the placeholders of a text, sorted, so reordering them in a translation is no problem
///
/// covers std::format's `{}` and `{0}`, printf's `%s` and `%5.2f`, and qt's `%1`; `%%` is a percent
/// sign rather than a placeholder
std::vector<std::string> findPlaceholders(const std::string& text)
{
   static const std::regex placeholder_pattern{R"(\{[^{}]*\}|%%|%[-+ #0]*[0-9]*(\.[0-9]+)?[sdifuxXcp]|%[0-9]+)"};
   std::vector<std::string> placeholders;
   for (auto match = std::sregex_iterator(text.begin(), text.end(), placeholder_pattern); match != std::sregex_iterator(); ++match)
   {
      if (match->str() != "%%")
      {
         placeholders.push_back(match->str());
      }
   }
   std::ranges::sort(placeholders);
   return placeholders;
}

bool isSpace(char character)
{
   return std::isspace(static_cast<unsigned char>(character)) != 0;
}

std::optional<EndingPunctuation> endingPunctuation(std::string_view text)
{
   const auto spelling =
      std::ranges::find_if(punctuation_spellings, [text](const auto& candidate) { return text.ends_with(candidate._text); });
   if (spelling == punctuation_spellings.end())
   {
      return std::nullopt;
   }

   return spelling->_punctuation;
}

std::string_view trimTrailingSpace(std::string_view text)
{
   while (!text.empty() && isSpace(text.back()))
   {
      text.remove_suffix(1);
   }
   return text;
}
}  // namespace

std::vector<std::string> checkTranslation(const std::string& source_text, const std::string& translation)
{
   std::vector<std::string> problems;
   if (translation.empty())
   {
      return problems;
   }

   if (findPlaceholders(source_text) != findPlaceholders(translation))
   {
      problems.emplace_back("The placeholders differ from the source text.");
   }

   const auto starts_with_space = [](const std::string& text) { return !text.empty() && isSpace(text.front()); };
   const auto ends_with_space = [](const std::string& text) { return !text.empty() && isSpace(text.back()); };
   if (starts_with_space(source_text) != starts_with_space(translation))
   {
      problems.emplace_back("Leading white space differs from the source text.");
   }

   if (ends_with_space(source_text) != ends_with_space(translation))
   {
      problems.emplace_back("Trailing white space differs from the source text.");
   }

   if (endingPunctuation(trimTrailingSpace(source_text)) != endingPunctuation(trimTrailingSpace(translation)))
   {
      problems.emplace_back("The ending punctuation differs from the source text.");
   }

   if (std::ranges::count(source_text, '\n') != std::ranges::count(translation, '\n'))
   {
      problems.emplace_back("The number of line breaks differs from the source text.");
   }

   return problems;
}
