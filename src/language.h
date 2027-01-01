#pragma once
#include <stdexcept>

// Mesh loading also runs in Explorer. Pass a dictionary key to the viewer
// without reading the user's preferences or loading UI resources in the DLL.
class ViewerError final : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};
