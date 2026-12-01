#include "fuzzypatch.h"

#include <algorithm>
#include <array>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <ranges>
#include <utility>

namespace
{
constexpr std::string_view minus_header_prefix = "--- ";
constexpr std::string_view plus_header_prefix = "+++ ";
constexpr std::string_view hunk_header_prefix = "@@ ";
constexpr std::string_view backup_suffix = ".bak";
constexpr std::string_view windows_line_ending = "\r\n";
constexpr std::string_view unix_line_ending = "\n";
constexpr std::string_view whitespace = " \t\r\n\v\f";
constexpr std::string_view path_separators = "/\\";
constexpr std::string_view parent_directory = "..";
constexpr std::string_view current_directory = ".";
constexpr std::string_view git_old_side_prefix = "a/";
constexpr std::string_view git_new_side_prefix = "b/";

// splits like rust's str::lines, which the patch format was defined with: a '\r' is only
// dropped when it ends a line terminated by '\n', and a final line ending adds no empty line
std::vector<std::string> splitLines(std::string_view text)
{
   std::vector<std::string> lines;

   while (!text.empty())
   {
      const auto newline_position = text.find('\n');
      if (newline_position == std::string_view::npos)
      {
         lines.emplace_back(text);
         break;
      }

      auto line = text.substr(0, newline_position);
      if (line.ends_with('\r'))
      {
         line.remove_suffix(1);
      }

      lines.emplace_back(line);
      text.remove_prefix(newline_position + 1);
   }

   return lines;
}

std::string_view trimWhitespace(std::string_view text)
{
   const auto first = text.find_first_not_of(whitespace);
   if (first == std::string_view::npos)
   {
      return {};
   }

   const auto last = text.find_last_not_of(whitespace);
   return text.substr(first, last - first + 1);
}

// the last real component of a path, or nothing when the path ends in '..' or has none
std::optional<std::string_view> lastPathComponent(std::string_view path)
{
   std::optional<std::string_view> last_component;

   std::size_t component_start = 0;
   while (component_start <= path.size())
   {
      const auto separator_position = path.find_first_of(path_separators, component_start);
      const auto component_end = (separator_position == std::string_view::npos) ? path.size() : separator_position;
      const auto component = path.substr(component_start, component_end - component_start);

      if (!component.empty() && (component != current_directory))
      {
         last_component = component;
      }

      component_start = component_end + 1;
   }

   if (last_component == parent_directory)
   {
      return std::nullopt;
   }

   return last_component;
}

// "+++ b/data/level-catacombs/foo.tmx\t<timestamp>" -> "foo.tmx"
std::string extractFilename(std::string_view header_line)
{
   auto path = header_line;
   path.remove_prefix(std::min(path.find_first_not_of('+'), path.size()));
   path.remove_prefix(std::min(path.find_first_not_of('-'), path.size()));
   path = trimWhitespace(path);

   // git prefixes the old and new side with a/ and b/
   if (path.starts_with(git_old_side_prefix) || path.starts_with(git_new_side_prefix))
   {
      path.remove_prefix(git_old_side_prefix.size());
   }

   // some diff tools append a tab and a timestamp
   path = path.substr(0, path.find('\t'));

   return std::string{lastPathComponent(path).value_or(path)};
}

class DiffParser
{
public:
   std::vector<FilePatch> parse(std::string_view diff_text)
   {
      for (const auto& line : splitLines(diff_text))
      {
         readLine(line);
      }

      flushHunk();
      flushFile();
      return std::move(_patches);
   }

private:
   void readLine(std::string_view line)
   {
      if (line.starts_with(minus_header_prefix))
      {
         flushHunk();
         flushFile();
         _saw_minus_header = true;
         return;
      }

      if (line.starts_with(plus_header_prefix) && _saw_minus_header)
      {
         _saw_minus_header = false;
         _current_file = FilePatch{extractFilename(line), {}};
         return;
      }

      _saw_minus_header = false;

      if (line.starts_with(hunk_header_prefix))
      {
         flushHunk();
         _current_hunk = Hunk{};
         return;
      }

      if (_current_hunk.has_value())
      {
         readHunkLine(line);
      }
   }

   // markers such as "\ No newline at end of file" are not part of the content and are skipped
   void readHunkLine(std::string_view line)
   {
      // diff tools and editors often strip the space of an empty context line
      if (line.empty())
      {
         _current_hunk->_lines.push_back({HunkLine::Kind::Context, {}});
         return;
      }

      const auto content = std::string{line.substr(1)};
      switch (line.front())
      {
         case '-':
            _current_hunk->_lines.push_back({HunkLine::Kind::Removal, content});
            break;
         case '+':
            _current_hunk->_lines.push_back({HunkLine::Kind::Addition, content});
            break;
         case ' ':
            _current_hunk->_lines.push_back({HunkLine::Kind::Context, content});
            break;
         default:
            break;
      }
   }

   void flushHunk()
   {
      if (_current_hunk.has_value() && _current_file.has_value())
      {
         _current_file->_hunks.push_back(std::move(*_current_hunk));
      }
      _current_hunk.reset();
   }

   void flushFile()
   {
      if (_current_file.has_value() && !_current_file->_hunks.empty())
      {
         _patches.push_back(std::move(*_current_file));
      }
      _current_file.reset();
   }

   std::vector<FilePatch> _patches;
   std::optional<FilePatch> _current_file;
   std::optional<Hunk> _current_hunk;
   bool _saw_minus_header = false;  //!< a "+++" line only names a file right after a "---" line
};

std::vector<std::string> collectLines(const Hunk& hunk, HunkLine::Kind skipped_kind)
{
   std::vector<std::string> lines;
   for (const auto& hunk_line : hunk._lines)
   {
      if (hunk_line._kind != skipped_kind)
      {
         lines.push_back(hunk_line._text);
      }
   }
   return lines;
}

std::optional<std::size_t> findSequence(const std::vector<std::string>& haystack, const std::vector<std::string>& needle)
{
   if (needle.empty() || (needle.size() > haystack.size()))
   {
      return std::nullopt;
   }

   const auto match = std::ranges::search(haystack, needle);
   if (match.empty())
   {
      return std::nullopt;
   }

   return static_cast<std::size_t>(std::distance(haystack.begin(), match.begin()));
}

// quotes a line the way the original tool's messages did, with control characters escaped
std::string quoteLine(std::string_view line)
{
   constexpr auto first_printable_character = 0x20;
   constexpr auto delete_character = 0x7f;

   std::string quoted = "\"";
   for (const auto character : line)
   {
      switch (character)
      {
         case '"':
            quoted += "\\\"";
            break;
         case '\\':
            quoted += "\\\\";
            break;
         case '\t':
            quoted += "\\t";
            break;
         case '\r':
            quoted += "\\r";
            break;
         case '\0':
            quoted += "\\0";
            break;
         default:
         {
            const auto code = static_cast<unsigned char>(character);
            if ((code < first_printable_character) || (code == delete_character))
            {
               quoted += std::format("\\u{{{:x}}}", code);
            }
            else
            {
               quoted += character;
            }
         }
      }
   }

   quoted += "\"";
   return quoted;
}

HunkResult failure(std::string message)
{
   return {HunkResult::Outcome::Failed, std::move(message)};
}

// search = context and removal lines, the file as it should be now; replacement = context and
// addition lines, the file as it should be afterwards. line numbers are ignored entirely.
HunkResult applyHunk(std::vector<std::string>& file_lines, const Hunk& hunk)
{
   const auto search = collectLines(hunk, HunkLine::Kind::Addition);
   const auto replacement = collectLines(hunk, HunkLine::Kind::Removal);

   if (search.empty())
   {
      return failure("Hunk has no context or removal lines to search for");
   }

   if (const auto match_start = findSequence(file_lines, search))
   {
      const auto match_begin = file_lines.begin() + static_cast<std::ptrdiff_t>(*match_start);
      const auto match_end = match_begin + static_cast<std::ptrdiff_t>(search.size());
      file_lines.insert(file_lines.erase(match_begin, match_end), replacement.begin(), replacement.end());
      return {HunkResult::Outcome::Applied, {}};
   }

   if (!replacement.empty() && findSequence(file_lines, replacement).has_value())
   {
      return {HunkResult::Outcome::AlreadyApplied, {}};
   }

   return failure(std::format("Context not found in file (first search line: {})", quoteLine(search.front())));
}

std::string joinLines(const std::vector<std::string>& lines, std::string_view line_ending, bool add_trailing_line_ending)
{
   std::string text;
   for (const auto& [line_index, line] : std::views::enumerate(lines))
   {
      if (line_index > 0)
      {
         text += line_ending;
      }
      text += line;
   }

   if (add_trailing_line_ending)
   {
      text += line_ending;
   }

   return text;
}

bool writeFile(const std::filesystem::path& path, const std::string& content)
{
   std::ofstream file(path, std::ios::binary | std::ios::trunc);
   file.write(content.data(), static_cast<std::streamsize>(content.size()));
   return file.good();
}

// one row of the unicode standard's table of well-formed utf-8 byte sequences
struct Utf8SequenceRule
{
   unsigned char _lead_minimum;
   unsigned char _lead_maximum;
   unsigned char _second_minimum;  //!< the second byte is narrowed to rule out overlong forms and surrogates
   unsigned char _second_maximum;
   std::size_t _length;
};

constexpr unsigned char continuation_minimum = 0x80;
constexpr unsigned char continuation_maximum = 0xbf;

// table 3-7 of the unicode standard; rust rejects exactly what falls outside of it
constexpr std::array<Utf8SequenceRule, 8> utf8_sequence_rules{{
   {0x00, 0x7f, 0x00, 0x00, 1},
   {0xc2, 0xdf, continuation_minimum, continuation_maximum, 2},
   {0xe0, 0xe0, 0xa0, continuation_maximum, 3},
   {0xe1, 0xec, continuation_minimum, continuation_maximum, 3},
   {0xed, 0xed, continuation_minimum, 0x9f, 3},
   {0xee, 0xef, continuation_minimum, continuation_maximum, 3},
   {0xf0, 0xf0, 0x90, continuation_maximum, 4},
   {0xf1, 0xf4, continuation_minimum, continuation_maximum, 4},
}};

bool isInRange(unsigned char byte, unsigned char minimum, unsigned char maximum)
{
   return (byte >= minimum) && (byte <= maximum);
}

// whether a well-formed sequence starts at the beginning of the text, and how long it is
std::optional<std::size_t> wellFormedSequenceLength(std::string_view text)
{
   const auto lead = static_cast<unsigned char>(text.front());
   const auto rule = std::ranges::find_if(
      utf8_sequence_rules, [lead](const auto& candidate) { return isInRange(lead, candidate._lead_minimum, candidate._lead_maximum); }
   );

   if ((rule == utf8_sequence_rules.end()) || (rule->_length > text.size()))
   {
      return std::nullopt;
   }

   if (rule->_length == 1)
   {
      return rule->_length;
   }

   if (!isInRange(static_cast<unsigned char>(text[1]), rule->_second_minimum, rule->_second_maximum))
   {
      return std::nullopt;
   }

   const auto continuation_bytes = text.substr(2, rule->_length - 2);
   const auto all_continuations = std::ranges::all_of(
      continuation_bytes,
      [](const auto byte) { return isInRange(static_cast<unsigned char>(byte), continuation_minimum, continuation_maximum); }
   );

   return all_continuations ? std::optional{rule->_length} : std::nullopt;
}

bool isValidUtf8(std::string_view text)
{
   while (!text.empty())
   {
      const auto sequence_length = wellFormedSequenceLength(text);
      if (!sequence_length.has_value())
      {
         return false;
      }
      text.remove_prefix(*sequence_length);
   }

   return true;
}

// worded like the messages of the rust tool this replaces, e.g. "... (os error 2)"
std::string describeError(const std::error_code& error)
{
   return std::format("{} (os error {})", error.message(), error.value());
}
}  // namespace

std::vector<FilePatch> parseDiff(std::string_view diff_text)
{
   return DiffParser{}.parse(diff_text);
}

std::expected<std::string, std::string> readUtf8File(const std::filesystem::path& path)
{
   if (std::filesystem::is_directory(path))
   {
      return std::unexpected(std::make_error_code(std::errc::is_a_directory).message());
   }

   std::error_code error;
   const auto file_size = std::filesystem::file_size(path, error);
   if (error)
   {
      return std::unexpected(describeError(error));
   }

   std::ifstream file(path, std::ios::binary);
   std::string content(file_size, '\0');
   if (!file.read(content.data(), static_cast<std::streamsize>(content.size())))
   {
      return std::unexpected(std::string{"the file could not be read"});
   }

   if (!isValidUtf8(content))
   {
      return std::unexpected(std::string{"stream did not contain valid UTF-8"});
   }

   return content;
}

ApplyReport applyFilePatch(const std::filesystem::path& target_directory, const FilePatch& patch)
{
   const auto file_path = target_directory / patch._filename;

   const auto content = readUtf8File(file_path);
   if (!content.has_value())
   {
      return {patch._filename, {failure(std::format("Cannot read '{}': {}", patch._filename, content.error()))}};
   }

   const auto line_ending = content->contains(windows_line_ending) ? windows_line_ending : unix_line_ending;
   const auto had_trailing_newline = content->ends_with('\n');

   auto file_lines = splitLines(*content);

   ApplyReport report{patch._filename, {}};
   for (const auto& hunk : patch._hunks)
   {
      report._hunk_results.push_back(applyHunk(file_lines, hunk));
   }

   const auto any_applied =
      std::ranges::any_of(report._hunk_results, [](const auto& result) { return result._outcome == HunkResult::Outcome::Applied; });
   const auto none_failed =
      std::ranges::none_of(report._hunk_results, [](const auto& result) { return result._outcome == HunkResult::Outcome::Failed; });

   if (!any_applied || !none_failed)
   {
      return report;
   }

   // the backup is a convenience, a failed copy must not stop the patch
   auto backup_path = file_path;
   backup_path += backup_suffix;
   std::error_code backup_error;
   std::filesystem::copy_file(file_path, backup_path, std::filesystem::copy_options::overwrite_existing, backup_error);

   if (!writeFile(file_path, joinLines(file_lines, line_ending, had_trailing_newline)))
   {
      return {patch._filename, {failure(std::format("Write failed: unable to write '{}'", file_path.string()))}};
   }

   return report;
}
