// sysui_skin.h - Re:Fine: the console's system screens drawn by the port (sysui_skin.cpp).
#pragma once
#include <string>

namespace Rml { class Context; }

// Loads ui/sysui.rml into the menu's context and takes the drawing over from sysui. false: it stays sysui's.
bool sysui_skin_init(Rml::Context* ctx, const std::string& dir);
// Once a frame on the render thread, before the context's Update. true: a screen is up (or going): draw.
bool sysui_skin_frame(double now);
