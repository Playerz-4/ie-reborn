// IE Reborn - the Chromium content engine adapter.
//
// This file is the only place where the IE Reborn application layer touches
// Chromium.  It implements ierb::engine::IContentEngine on top of the CEF
// host, so the interface, the tab model, the navigation policy, the themes
// and the extensions stay free of Chromium types.
//
// The content engine is a *separate component* from the IE11-style
// interface: nothing here knows about the tab strip, the address bar or the
// favourites bar, and nothing in the interface knows about CEF.

#pragma once

#include "ierb_engine.h"

namespace ierb::browser {

// Creates the Chromium content engine adapter.  The caller owns the result.
engine::IContentEngine* CreateCefEngine();

// Enables the Blink/V8 probe.  When it is enabled, the engine injects a small
// script into every document it loads and reports the result back through
// the document title, which the application layer turns into an observable
// proof that the content area is a real Blink document with a working V8
// runtime.
//
// The probe is off by default because it borrows the document title for a
// moment.  The proof of concept turns it on.
void SetEngineProbeEnabled(bool enabled);
bool EngineProbeEnabled();

} // namespace ierb::browser
