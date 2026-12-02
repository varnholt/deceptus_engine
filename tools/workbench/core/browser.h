#pragma once

#include <string_view>

/// \brief opens an address in the user's default browser: through the shell on windows, `open` on
///        macos and `xdg-open` elsewhere
void openInBrowser(std::string_view address);
