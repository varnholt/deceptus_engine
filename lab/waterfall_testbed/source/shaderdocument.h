#pragma once

#include "waterfallshader.h"

#include <filesystem>
#include <string>

/// \brief a shader file open in the testbed: its text, the compiled shader and the state on disk
class ShaderDocument
{
public:
   /// \brief reads and compiles a fragment shader file
   explicit ShaderDocument(std::filesystem::path path);

   //! path relative to the repository's root
   [[nodiscard]] const std::filesystem::path& path() const;

   [[nodiscard]] const std::string& text() const;

   /// \brief replaces the text and compiles it; a broken text keeps the last working shader on screen
   void setText(const std::string& text);

   [[nodiscard]] bool hasUnsavedChanges() const;

   //! the file changed on disk while the text here had unsaved changes, so one of them has to give way
   [[nodiscard]] bool hasConflict() const;

   /// \brief writes the text to the file
   /// \return false when the file could not be written
   bool save();

   /// \brief replaces the text by the file's current content
   void reload();

   /// \brief picks up changes another program made to the file, unless there are unsaved changes here
   void pollFile();

   [[nodiscard]] WaterfallShader& shader();

private:
   [[nodiscard]] std::filesystem::file_time_type readWriteTime() const;

   std::filesystem::path _path;
   std::string _text;
   std::string _saved_text;  //!< the text the file had when it was last read or written
   std::filesystem::file_time_type _write_time;
   bool _uses_carriage_returns = false;  //!< the file has windows line endings; the text never does
   bool _conflict = false;
   WaterfallShader _shader;
};
