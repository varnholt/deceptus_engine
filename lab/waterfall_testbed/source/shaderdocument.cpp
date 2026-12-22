#include "shaderdocument.h"

#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace
{
std::string replaceAll(std::string text, const std::string& search_text, const std::string& replacement)
{
   for (auto position = text.find(search_text); position != std::string::npos;
        position = text.find(search_text, position + replacement.size()))
   {
      text.replace(position, search_text.size(), replacement);
   }
   return text;
}
}  // namespace

ShaderDocument::ShaderDocument(std::filesystem::path path) : _path(std::move(path))
{
   reload();
}

const std::filesystem::path& ShaderDocument::path() const
{
   return _path;
}

const std::string& ShaderDocument::text() const
{
   return _text;
}

void ShaderDocument::setText(const std::string& text)
{
   _text = text;
   _shader.compile(_text);
}

bool ShaderDocument::hasUnsavedChanges() const
{
   return _text != _saved_text;
}

bool ShaderDocument::hasConflict() const
{
   return _conflict;
}

bool ShaderDocument::save()
{
   std::ofstream file(_path, std::ios::binary);
   file << (_uses_carriage_returns ? replaceAll(_text, "\n", "\r\n") : _text);
   file.close();
   if (!file)
   {
      return false;
   }

   _saved_text = _text;
   _write_time = readWriteTime();
   _conflict = false;
   return true;
}

void ShaderDocument::reload()
{
   std::ifstream file(_path, std::ios::binary);
   const std::string file_text{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};

   _uses_carriage_returns = file_text.contains("\r\n");
   _saved_text = replaceAll(file_text, "\r\n", "\n");
   _write_time = readWriteTime();
   _conflict = false;
   setText(_saved_text);
}

void ShaderDocument::pollFile()
{
   const auto write_time = readWriteTime();
   if (write_time == _write_time)
   {
      return;
   }

   if (hasUnsavedChanges())
   {
      _write_time = write_time;
      _conflict = true;
      return;
   }

   reload();
}

WaterfallShader& ShaderDocument::shader()
{
   return _shader;
}

std::filesystem::file_time_type ShaderDocument::readWriteTime() const
{
   // editors replace files in two steps, so the file may be missing for a moment
   std::error_code error;
   const auto write_time = std::filesystem::last_write_time(_path, error);
   return error ? _write_time : write_time;
}
