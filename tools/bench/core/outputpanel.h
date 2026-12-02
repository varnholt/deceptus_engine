#pragma once

#include <string>

#include "outputlog.h"

/// \brief the output log docked below the page: a header line that is always there and, when open,
///        the lines themselves, following new output like tail -f
class OutputPanel
{
public:
   /// \brief the height the panel needs below the page this frame
   [[nodiscard]] float height() const;

   /// \brief draws the panel into the remaining space of the current window
   void draw(OutputLog& log);

   void open();

private:
   void drawHeader(OutputLog& log);
   void drawSplitter();
   void drawLines(const OutputLog& log);

   bool _is_open = false;
   float _open_height = 260.0f;  //!< what the panel takes up when open, dragged at its top edge
   std::string _filter;
   bool _is_following = true;  //!< keeps the newest line in view while the log is scrolled to its end
};
