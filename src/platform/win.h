// Windows headers and small helpers used by the platform layer.
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include "../core/types.h"

namespace dc {

// The simulation works in logical px: physical virtual-screen px divided by
// the primary monitor's scale. The process is Per-Monitor-V2 DPI aware.
inline Vec2 toLogical(POINT p, float s) { return {p.x / s, p.y / s}; }
inline Rect toLogical(const RECT& r, float s) { return {r.left / s, r.top / s, r.right / s, r.bottom / s}; }

// Contents of an asset. Looks for <exe folder>\assets\<kind>\<file> first, so that art and
// sounds can be tried without rebuilding, then for the resource embedded in the exe:
// type RCDATA, name "SPR_<name>" or "SND_<name>" (file name without extension).
// Empty when missing. Implemented in asset_file.cpp.
enum class AssetKind { Sprite, Sound };
std::vector<unsigned char> loadAsset(AssetKind kind, const std::string& name);

void logLine(const wchar_t* format, ...);  // only writes when --log is on, see log.cpp
void enableLog(const std::wstring& path);

}  // namespace dc
