#pragma once

namespace bfp {

bool InitD3D11Overlay();
void ShutdownD3D11Overlay();
void RequestScreenshot(const char* filename = "BeepFP_shot.bmp");

} // namespace bfp
