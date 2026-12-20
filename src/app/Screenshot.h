// Reads the presented frame back from the GLES3 device and writes a BMP
// (debugging and the headless EGL smoke run; not part of the original).
#pragma once

#include <string>

namespace XBJam {
class CRenderManager;
}

namespace app {

// Returns false when there is no GL render manager or the file can't be written.
bool SaveScreenshot(XBJam::CRenderManager& manager, const std::string& path);

}  // namespace app
