#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

/// \brief one line of a unified diff hunk
struct HunkLine
{
   enum class Kind
   {
      Context,
      Removal,
      Addition,
   };

   Kind _kind = Kind::Context;
   std::string _text;  //!< the line without its leading ' ', '-' or '+'
};

/// \brief one `@@` block of a unified diff; its line numbers are ignored on purpose
struct Hunk
{
   std::vector<HunkLine> _lines;
};

/// \brief the hunks a unified diff holds for one file
struct FilePatch
{
   std::string _filename;  //!< file name only: patches always apply inside one target directory
   std::vector<Hunk> _hunks;
};

/// \brief what happened to one hunk
struct HunkResult
{
   enum class Outcome
   {
      Applied,
      AlreadyApplied,
      Failed,
   };

   Outcome _outcome = Outcome::Failed;
   std::string _failure_message;  //!< only set when the hunk failed
};

/// \brief the hunk results for one file
struct ApplyReport
{
   std::string _filename;
   std::vector<HunkResult> _hunk_results;
};

/// \brief splits a unified diff (git diff, diff -u, WinMerge) into per-file patches
///
/// files without any hunk are dropped, as are hunks that come before the first file header
[[nodiscard]] std::vector<FilePatch> parseDiff(std::string_view diff_text);

/// \brief applies a file patch to the file of the same name inside the target directory
///
/// every hunk is searched by its content anywhere in the file, so the patch still applies after
/// lines were added or removed elsewhere. the file is only written when no hunk failed and at
/// least one was applied; the previous version is then kept as `<file>.bak`. the file's line
/// ending and trailing newline are preserved.
[[nodiscard]] ApplyReport applyFilePatch(const std::filesystem::path& target_directory, const FilePatch& patch);

/// \brief reads a file as utf-8 text, byte for byte
/// \return the content, or the reason when the file is unreadable or not valid utf-8
[[nodiscard]] std::expected<std::string, std::string> readUtf8File(const std::filesystem::path& path);
