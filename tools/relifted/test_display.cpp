// Standalone, no game files or GPU required.
#include "../../app/src/renderer/display.h"
#include <cassert>

using namespace nfsmw::renderer::display;

// Auto internal resolution selection for PC monitors
static_assert(ResolveAutoInternalResolution(1280, 720).width == 1280 &&
              ResolveAutoInternalResolution(1280, 720).height == 720);
static_assert(ResolveAutoInternalResolution(1366, 768).width == 1280 &&
              ResolveAutoInternalResolution(1366, 768).height == 720);
static_assert(ResolveAutoInternalResolution(1600, 900).width == 1600 &&
              ResolveAutoInternalResolution(1600, 900).height == 900);
static_assert(ResolveAutoInternalResolution(1920, 1080).width == 1920 &&
              ResolveAutoInternalResolution(1920, 1080).height == 1080);
static_assert(ResolveAutoInternalResolution(2560, 1080).width == 1920 &&
              ResolveAutoInternalResolution(2560, 1080).height == 1080);
static_assert(ResolveAutoInternalResolution(2560, 1440).width == 2560 &&
              ResolveAutoInternalResolution(2560, 1440).height == 1440);
static_assert(ResolveAutoInternalResolution(3440, 1440).width == 2560 &&
              ResolveAutoInternalResolution(3440, 1440).height == 1440);
static_assert(ResolveAutoInternalResolution(3840, 2160).width == 2560 &&
              ResolveAutoInternalResolution(3840, 2160).height == 1440);
static_assert(ResolveAutoInternalResolution(0, 0).width == 1920 &&
              ResolveAutoInternalResolution(0, 0).height == 1080);

// Aspect ratio calculations (auto + explicit modes)
static_assert(AspectWidth(3840, 2160, "auto", true) == 1280);
static_assert(AspectWidth(1920, 1080, "auto", true) == 1280);
static_assert(AspectWidth(2560, 1080, "auto", true) == 1707);
static_assert(AspectWidth(3440, 1440, "auto", true) == 1720);
static_assert(AspectWidth(5120, 1440, "auto", true) == 2560);
static_assert(AspectWidth(5120, 1440, "auto", false) == 1280);
static_assert(AspectWidth(3840, 2160, "32:9", true) == 1280);
static_assert(AspectWidth(1280, 720, "32:9", true) == 1280);
static_assert(AspectWidth(1920, 1080, "21:9", true) == 1280);
static_assert(AspectWidth(3440, 1440, "21:9", true) == 1720);
static_assert(AspectWidth(5120, 1440, "32:9", true) == 2560);
static_assert(AspectWidth(5120, 1440, "32:9", false) == 1280);
static_assert(AspectWidth(2560, 1080, "32:9", true) == 1707);
static_assert(AspectWidth(5120, 1440, "16:9", true) == 1280);
static_assert(AspectWidth(0, 0, "32:9", true) == 1280);

static_assert(IsHud(0x4BEFC35E0247719DULL, false));
static_assert(!IsHud(0x4BEFC35E0247719DULL, true));
static_assert(!IsHud(0, false));
static_assert(HorizontalScale(1280) == 1.f);
static_assert(HorizontalScale(2560) == .5f);

int main() {
  SetMonitorSize(2560, 1440);
  assert(MonitorSize().width == 2560 && MonitorSize().height == 1440);
  Resize(5120, 1440);
  NextFrame("auto", true);
  assert(aspect_width == 2560);
  NextFrame("16:9", true);
  assert(aspect_width == 1280);
  Resize(3840, 2160);
  assert(aspect_width == 1280);
  NextFrame("32:9", true);
  assert(aspect_width == 1280);
}
