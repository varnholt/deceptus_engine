#pragma once

#include <string_view>

/// \brief opens an address in the user's default browser; does nothing where that is not supported
void openInBrowser(std::string_view address);
