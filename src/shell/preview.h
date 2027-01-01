#pragma once
#include "mesh.h"
#include <windows.h>
#include <chrono>
#include <functional>

namespace preview {
using Clock = std::chrono::steady_clock;

// The first scan measures the complete silhouette. The second draws each batch
// into the same depth buffer. A batch can be reused as soon as the visitor returns.
using Visit = std::function<bool(Mesh&)>;
using Scan = std::function<HRESULT(const Visit&)>;
HRESULT render(const Scan& scan, UINT requestedSize, Clock::time_point deadline, HBITMAP* image);
}

