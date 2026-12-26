// nfsmw - dynamic on-screen button prompt replacement (see button_prompts.h).

#include "button_prompts.h"

#include <rex/cvar.h>
#include <rex/input/input_system.h>
#include <rex/input/mnk/mnk_input_driver.h>
#include <rex/logging.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

REXCVAR_DEFINE_STRING(nfsmw_iconos_botones, "auto", "Input",
                      "Iconos de botones en pantalla: auto (cambia en vivo entre teclado/raton, Xbox y PlayStation "
                      "segun el ultimo dispositivo usado), teclado, xbox, playstation u original (sin reemplazar)")
    .allowed({"auto", "teclado", "xbox", "playstation", "original"});

namespace nfsmw::renderer::button_prompts {

namespace {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

constexpr u32 kPromptSize = 128;

// ---------------------------------------------------------------------------
// Catalog of all 52 32x32 DXT5 Xbox 360 button prompt textures in NFS:MW
// (GLOBALB TPK, visually verified against decoded pixel data — note EA used
// legacy PS2 internal names where TRIANGLE=Xbox B, CIRCLE=Xbox Y, L1=LT, L2=LB,
// R1=RT, R2/SELECT=RB). Includes English, Spanish, French, Italian & Swedish.
// ---------------------------------------------------------------------------

struct CatalogEntry {
  u64 hash;
  PromptButton button;
};

constexpr CatalogEntry kCatalog[] = {
    // Face buttons
    {0x8a122bafbf00bed0ull, PromptButton::kA},  // CROSS -> Xbox A
    {0x1119befb9fc9bd73ull, PromptButton::kB},  // TRIANGLE -> Xbox B
    {0x36a3bc4d7ef761faull, PromptButton::kX},  // SQUARE -> Xbox X
    {0xe75a8b104617b189ull, PromptButton::kY},  // CIRCLE -> Xbox Y

    // Shoulders & Triggers (including French GT / DT variants)
    {0xa9bc77f5bf94b242ull, PromptButton::kLB},  // L2 -> Xbox LB
    {0x8c6db85aa66f122dull, PromptButton::kRB},  // R2 / SELECT -> Xbox RB
    {0x61676b9455dc1ecdull, PromptButton::kLT},  // L1 -> Xbox LT
    {0x7e5904dbbb111524ull, PromptButton::kLT},  // LEFT_TRIGGER_FRENCH -> GT
    {0x496ae961384e645full, PromptButton::kRT},  // R1 -> Xbox RT
    {0x8fbd5f30346c4ad9ull, PromptButton::kRT},  // RIGHT_TRIGGER_FRENCH -> DT

    // System buttons
    {0x6df245c57c3354beull, PromptButton::kStart},  // START
    {0xa0d24f777dbe4e1aull, PromptButton::kBack},   // BACK
    {0x85e17555ab8f4169ull, PromptButton::kGuide},  // GUIDE

    // Right stick click (English, Spanish, Italian, French)
    {0x5f6b20c0b872a49bull, PromptButton::kR3},  // R3
    {0xd34d084f85e09e15ull, PromptButton::kR3},  // R3_SPANISH
    {0x54e53e64afc679caull, PromptButton::kR3},  // R3_ITALIAN
    {0x04cd99032e379416ull, PromptButton::kR3},  // R3_FRENCH

    // D-Pad (all 7 directional states)
    {0xbd31bebb7d6a1fe9ull, PromptButton::kDpad},
    {0x045c40c859758e4bull, PromptButton::kDpadUp},
    {0xb91c1629c2a80c56ull, PromptButton::kDpadDown},
    {0xa9bd2fd681faaf36ull, PromptButton::kDpadLeft},
    {0xe0594b776288d1eeull, PromptButton::kDpadRight},
    {0x3ca34455b3132f22ull, PromptButton::kDpadUpDown},
    {0x2df20dfb4b4300beull, PromptButton::kDpadLeftRight},

    // Left analog stick (English, French, Spanish, Italian)
    {0xfafe46d692d2f600ull, PromptButton::kLStick},           // LEFT_ANALOG
    {0xa7d93c123c88e951ull, PromptButton::kLStick},           // LEFT_ANALOG_FRENCH
    {0x8ec5d60f390f7723ull, PromptButton::kLStick},           // LEFT_ANALOG_SPANISH
    {0xade5bc960e0d5b64ull, PromptButton::kLStick},           // LEFT_ANALOG_ITALIAN
    {0x3677cffcc0b39b24ull, PromptButton::kLStickUp},         // LEFT_ANALOG_UP
    {0xf3373e6cf3ed8e3bull, PromptButton::kLStickUp},         // LEFT_ANALOG_UP_SPANISH
    {0x291ab371780bda1cull, PromptButton::kLStickUp},         // LEFT_ANALOG_UP_FRENCH
    {0xfa2b6fd9c670d2e5ull, PromptButton::kLStickDown},       // LEFT_ANALOG_DOWN
    {0x4e0a28773ce556e4ull, PromptButton::kLStickDown},       // LEFT_ANALOG_DOWN_FRENCH
    {0xc5f3b6d9ebfba846ull, PromptButton::kLStickDown},       // LEFT_ANALOG_DOWN_SPANISH
    {0x3593faf2ed76ce37ull, PromptButton::kLStickLeftRight},  // LEFT_ANALOG_LEFTRIGHT
    {0x56505250f9bba7a4ull, PromptButton::kLStickLeftRight},  // LEFT_ANALOG_LEFTRIGHT_FRENCH

    // Right analog stick (English, French, Spanish, Italian, Swedish)
    {0xb266930c6009f99aull, PromptButton::kRStick},      // RIGHT_ANALOG
    {0x5aea81bade1b849aull, PromptButton::kRStick},      // RIGHT_ANALOG_FRENCH / SPANISH
    {0xded0343ed24db964ull, PromptButton::kRStick},      // RIGHT_ANALOG_ITALIAN
    {0x355fab1e4a26127cull, PromptButton::kRStick},      // RIGHT_ANALOG_SWEDISH
    {0x52b788ce26aaaba6ull, PromptButton::kRStickUp},    // RIGHT_ANALOG_UP
    {0xca2748cf8bab32c1ull, PromptButton::kRStickUp},    // RIGHT_ANALOG_UP_SPANISH / FRENCH
    {0x6686c711f377c3e2ull, PromptButton::kRStickUp},    // RIGHT_ANALOG_UP_ITALIAN
    {0xb81d9c598e9cd55dull, PromptButton::kRStickUp},    // RIGHT_ANALOG_UP_SWEDISH
    {0x2e6f73227bc85ba3ull, PromptButton::kRStickDown},  // RIGHT_ANALOG_DOWN
    {0x6aa962906b159924ull, PromptButton::kRStickDown},  // RIGHT_ANALOG_DOWN_SPANISH / FRENCH
    {0xf3a09e6441b29864ull, PromptButton::kRStickDown},  // RIGHT_ANALOG_DOWN_ITALIAN
    {0x0862aef5475769b2ull, PromptButton::kRStickDown},  // RIGHT_ANALOG_DOWN_SWEDISH
};

// ---------------------------------------------------------------------------
// Palette & SDF 2D Canvas (crisp high-contrast style matching NFS:MW HUD)
// ---------------------------------------------------------------------------

struct Color {
  float r, g, b;
};

constexpr Color kCapTop = {0.22f, 0.22f, 0.24f};
constexpr Color kCapBottom = {0.07f, 0.07f, 0.085f};
constexpr Color kRim = {0.96f, 0.96f, 0.96f};
constexpr Color kText = {0.99f, 0.99f, 0.99f};
constexpr Color kAmber = {0.98f, 0.68f, 0.14f};
constexpr Color kDimGrey = {0.42f, 0.42f, 0.45f};
constexpr Color kPsCross = {0.44f, 0.72f, 1.00f};
constexpr Color kPsCircle = {1.00f, 0.42f, 0.42f};
constexpr Color kPsSquare = {0.96f, 0.56f, 0.78f};
constexpr Color kPsTriangle = {0.32f, 0.88f, 0.68f};

inline Color Mix(Color a, Color b, float t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

inline float Cov(float d) { return std::clamp(0.5f - d, 0.0f, 1.0f); }

inline float RoundedRectSdf(float x, float y, float cx, float cy, float hw, float hh, float r) {
  const float rr = std::min(r, std::min(hw, hh));
  const float qx = std::fabs(x - cx) - hw + rr;
  const float qy = std::fabs(y - cy) - hh + rr;
  const float ox = std::max(qx, 0.0f);
  const float oy = std::max(qy, 0.0f);
  return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - rr;
}

inline float SegmentSdf(float px, float py, float ax, float ay, float bx, float by) {
  const float pax = px - ax, pay = py - ay;
  const float bax = bx - ax, bay = by - ay;
  const float denom = bax * bax + bay * bay;
  const float h = denom > 1e-6f ? std::clamp((pax * bax + pay * bay) / denom, 0.0f, 1.0f) : 0.0f;
  return std::hypot(pax - bax * h, pay - bay * h);
}

struct Canvas {
  u32 w = 0, h = 0;
  std::vector<float> px;  // straight-alpha RGBA float

  Canvas(u32 width, u32 height) : w(width), h(height), px(size_t(width) * height * 4u, 0.0f) {}

  void Blend(int x, int y, Color c, float a) {
    if (x < 0 || y < 0 || x >= int(w) || y >= int(h) || a <= 0.0f) return;
    if (a > 1.0f) a = 1.0f;
    float* p = &px[(size_t(y) * w + size_t(x)) * 4u];
    const float keep = p[3] * (1.0f - a);
    const float out_a = a + keep;
    if (out_a <= 1e-6f) return;
    p[0] = (c.r * a + p[0] * keep) / out_a;
    p[1] = (c.g * a + p[1] * keep) / out_a;
    p[2] = (c.b * a + p[2] * keep) / out_a;
    p[3] = out_a;
  }
};

template <typename SdfFn>
void DrawCap(Canvas& c, float x0, float y0, float x1, float y1, SdfFn sdf, float rim_thick = 5.5f,
             Color rim_col = kRim, const Color* face_override = nullptr) {
  const int ix0 = std::max(0, int(std::floor(x0)) - 10);
  const int iy0 = std::max(0, int(std::floor(y0)) - 10);
  const int ix1 = std::min(int(c.w), int(std::ceil(x1)) + 10);
  const int iy1 = std::min(int(c.h), int(std::ceil(y1)) + 10);
  const float inv_h = 1.0f / std::max(y1 - y0, 1.0f);
  for (int y = iy0; y < iy1; ++y) {
    for (int x = ix0; x < ix1; ++x) {
      const float d = sdf(x + 0.5f, y + 0.5f);
      if (d > -1.0f && d < 7.0f) {
        const float ha = 0.55f * std::clamp(1.0f - d / 6.5f, 0.0f, 1.0f);
        c.Blend(x, y, {0.0f, 0.0f, 0.0f}, ha);
      }
      const float outer = Cov(d);
      if (outer <= 0.0f) continue;
      c.Blend(x, y, rim_col, outer);
      const float t = std::clamp((y + 0.5f - y0) * inv_h, 0.0f, 1.0f);
      const Color body = face_override ? *face_override : Mix(kCapTop, kCapBottom, t);
      c.Blend(x, y, body, Cov(d + rim_thick));
    }
  }
}

void DrawFilledTriangle(Canvas& c, float ax, float ay, float bx, float by, float cx, float cy, Color col) {
  const int ix0 = std::max(0, int(std::floor(std::min({ax, bx, cx}))) - 2);
  const int iy0 = std::max(0, int(std::floor(std::min({ay, by, cy}))) - 2);
  const int ix1 = std::min(int(c.w), int(std::ceil(std::max({ax, bx, cx}))) + 2);
  const int iy1 = std::min(int(c.h), int(std::ceil(std::max({ay, by, cy}))) + 2);
  auto edge = [](float x0, float y0, float x1, float y1, float px, float py) {
    return (px - x0) * (y1 - y0) - (py - y0) * (x1 - x0);
  };
  const float area = edge(ax, ay, bx, by, cx, cy);
  const float sign = area >= 0.0f ? 1.0f : -1.0f;
  for (int y = iy0; y < iy1; ++y) {
    for (int x = ix0; x < ix1; ++x) {
      int hits = 0;
      for (int sy = 0; sy < 4; ++sy) {
        for (int sx = 0; sx < 4; ++sx) {
          const float px = x + (sx + 0.5f) * 0.25f;
          const float py = y + (sy + 0.5f) * 0.25f;
          if (edge(ax, ay, bx, by, px, py) * sign >= 0.0f &&
              edge(bx, by, cx, cy, px, py) * sign >= 0.0f &&
              edge(cx, cy, ax, ay, px, py) * sign >= 0.0f) {
            ++hits;
          }
        }
      }
      if (hits > 0) c.Blend(x, y, col, float(hits) / 16.0f);
    }
  }
}

// ---------------------------------------------------------------------------
// Crisp antialiased text (Windows GDI 2x supersampled with optical centering)
// ---------------------------------------------------------------------------

void DrawTextCentered(Canvas& c, const std::wstring& text, float cx, float cy, float max_w, float max_h,
                      Color col = kText) {
  if (text.empty() || max_w < 4.0f || max_h < 4.0f) return;
#ifdef _WIN32
  constexpr int kSs = 2;
  const int box_w = std::max(32, int(std::ceil(max_w * kSs)) + 32);
  const int box_h = std::max(32, int(std::ceil(max_h * kSs)) + 32);

  HDC hdc = CreateCompatibleDC(nullptr);
  if (!hdc) return;

  BITMAPINFO bmi{};
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biWidth = box_w;
  bmi.bmiHeader.biHeight = -box_h;
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;

  void* bits = nullptr;
  HBITMAP bmp = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!bmp || !bits) {
    if (bmp) DeleteObject(bmp);
    DeleteDC(hdc);
    return;
  }
  HGDIOBJ old_bmp = SelectObject(hdc, bmp);
  std::memset(bits, 0, size_t(box_w) * size_t(box_h) * 4u);

  const auto make_font = [](int px_h) -> HFONT {
    HFONT f = CreateFontW(-px_h, 0, 0, 0, FW_EXTRABOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                          CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    if (!f) {
      f = CreateFontW(-px_h, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                      CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Arial");
    }
    return f;
  };

  int font_px = std::max(14, int(std::lround(max_h * kSs * 0.96f)));
  HFONT font = make_font(font_px);
  HGDIOBJ old_font = font ? SelectObject(hdc, font) : nullptr;

  SIZE sz{};
  GetTextExtentPoint32W(hdc, text.c_str(), int(text.size()), &sz);
  const int limit_w = std::max(12, int(std::floor(max_w * kSs)));
  const int limit_h = std::max(12, int(std::floor(max_h * kSs)));
  if (sz.cx > limit_w || sz.cy > limit_h) {
    float scale = 1.0f;
    if (sz.cx > limit_w) scale = std::min(scale, float(limit_w) / float(sz.cx));
    if (sz.cy > limit_h) scale = std::min(scale, float(limit_h) / float(sz.cy));
    const int next_px = std::max(10, int(std::floor(font_px * scale)));
    if (next_px != font_px) {
      if (old_font) SelectObject(hdc, old_font);
      if (font) DeleteObject(font);
      font_px = next_px;
      font = make_font(font_px);
      old_font = font ? SelectObject(hdc, font) : nullptr;
    }
  }

  SetBkMode(hdc, TRANSPARENT);
  SetTextColor(hdc, RGB(255, 255, 255));
  RECT rc{0, 0, box_w, box_h};
  DrawTextW(hdc, text.c_str(), int(text.size()), &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  GdiFlush();

  const u8* buf = static_cast<const u8*>(bits);
  int min_x = box_w, min_y = box_h, max_x = -1, max_y = -1;
  for (int y = 0; y < box_h; ++y) {
    const u8* row = buf + size_t(y) * size_t(box_w) * 4u;
    for (int x = 0; x < box_w; ++x) {
      if (row[x * 4u + 1u] > 6u) {
        min_x = std::min(min_x, x);
        max_x = std::max(max_x, x);
        min_y = std::min(min_y, y);
        max_y = std::max(max_y, y);
      }
    }
  }

  if (max_x >= min_x && max_y >= min_y) {
    const float ink_w = float(max_x - min_x + 1);
    const float ink_h = float(max_y - min_y + 1);
    float dst_w = ink_w / float(kSs);
    float dst_h = ink_h / float(kSs);
    if (dst_w > max_w) {
      const float s = max_w / dst_w;
      dst_w *= s;
      dst_h *= s;
    }
    if (dst_h > max_h) {
      const float s = max_h / dst_h;
      dst_w *= s;
      dst_h *= s;
    }
    const float x0 = cx - dst_w * 0.5f;
    const float y0 = cy - dst_h * 0.5f;
    const int ix0 = std::max(0, int(std::floor(x0)) - 1);
    const int iy0 = std::max(0, int(std::floor(y0)) - 1);
    const int ix1 = std::min(int(c.w), int(std::ceil(x0 + dst_w)) + 1);
    const int iy1 = std::min(int(c.h), int(std::ceil(y0 + dst_h)) + 1);

    const auto sample = [&](float sx, float sy) -> float {
      const int x = int(std::floor(sx));
      const int y = int(std::floor(sy));
      if (x < 0 || y < 0 || x >= box_w || y >= box_h) return 0.0f;
      return buf[(size_t(y) * size_t(box_w) + size_t(x)) * 4u + 1u] * (1.0f / 255.0f);
    };

    for (int y = iy0; y < iy1; ++y) {
      for (int x = ix0; x < ix1; ++x) {
        float acc = 0.0f;
        for (int sy = 0; sy < 2; ++sy) {
          for (int sx = 0; sx < 2; ++sx) {
            const float u = ((x + (sx + 0.5f) * 0.5f) - x0) / std::max(dst_w, 1e-4f);
            const float v = ((y + (sy + 0.5f) * 0.5f) - y0) / std::max(dst_h, 1e-4f);
            if (u >= 0.0f && u <= 1.0f && v >= 0.0f && v <= 1.0f) {
              acc += sample(min_x + u * ink_w, min_y + v * ink_h);
            }
          }
        }
        const float a = std::min(1.0f, acc * 0.25f * 1.15f);
        if (a > 0.005f) c.Blend(x, y, col, a);
      }
    }
  }

  if (old_font) SelectObject(hdc, old_font);
  if (font) DeleteObject(font);
  SelectObject(hdc, old_bmp);
  DeleteObject(bmp);
  DeleteDC(hdc);
#else
  (void)c;
  (void)text;
  (void)cx;
  (void)cy;
  (void)max_w;
  (void)max_h;
  (void)col;
#endif
}

// ---------------------------------------------------------------------------
// Live keybind reading (reflects user remaps + Menu vs Driving context)
// ---------------------------------------------------------------------------

std::string FirstBindToken(const std::string& raw) {
  size_t start = 0;
  while (start < raw.size() && raw[start] == ' ') ++start;
  size_t end = raw.find(',', start);
  if (end == std::string::npos) end = raw.size();
  while (end > start && raw[end - 1] == ' ') --end;
  return raw.substr(start, end - start);
}

std::string UpperAscii(std::string s) {
  for (char& ch : s) {
    if (ch >= 'a' && ch <= 'z') ch = char(ch - 'a' + 'A');
  }
  return s;
}

// 0 = not mouse button, 1 = LMB, 2 = RMB, 4 = MMB
int MouseButtonFromToken(const std::string& tok) {
  const std::string u = UpperAscii(tok);
  if (u == "LBUTTON" || u == "LMB" || u == "MOUSELEFT" || u == "MOUSE1") return 1;
  if (u == "RBUTTON" || u == "RMB" || u == "MOUSERIGHT" || u == "MOUSE2") return 2;
  if (u == "MBUTTON" || u == "MMB" || u == "MOUSEMIDDLE" || u == "MOUSE3") return 4;
  return 0;
}

std::wstring KeyLabelFromToken(const std::string& tok) {
  if (tok.empty()) return L"-";
  // Strip optional modifier prefix (e.g. "Shift+W") -> display compactly.
  const size_t plus = tok.find('+');
  if (plus != std::string::npos && plus > 0 && plus + 1 < tok.size()) {
    const std::string head = UpperAscii(tok.substr(0, plus));
    const std::wstring tail = KeyLabelFromToken(tok.substr(plus + 1));
    if (head == "SHIFT") return L"S+" + tail;
    if (head == "CTRL" || head == "CONTROL") return L"C+" + tail;
    if (head == "ALT") return L"A+" + tail;
  }
  const std::string u = UpperAscii(tok);
  if (u.size() == 1 && ((u[0] >= 'A' && u[0] <= 'Z') || (u[0] >= '0' && u[0] <= '9'))) {
    return std::wstring(1, wchar_t(u[0]));
  }
  if (u == "RETURN" || u == "ENTER" || u == "NUMPADENTER") return L"ENTER";
  if (u == "ESCAPE" || u == "ESC") return L"ESC";
  if (u == "SPACE") return L"SPACE";
  if (u == "SHIFT" || u == "LSHIFT" || u == "RSHIFT") return L"SHIFT";
  if (u == "CONTROL" || u == "CTRL" || u == "LCONTROL" || u == "RCONTROL") return L"CTRL";
  if (u == "MENU" || u == "ALT" || u == "LMENU" || u == "RMENU") return L"ALT";
  if (u == "BACK" || u == "BACKSPACE") return L"BKSP";
  if (u == "TAB") return L"TAB";
  if (u == "CAPITAL" || u == "CAPSLOCK") return L"CAPS";
  if (u == "DELETE" || u == "DEL") return L"DEL";
  if (u == "INSERT" || u == "INS") return L"INS";
  if (u == "PRIOR" || u == "PAGEUP") return L"PGUP";
  if (u == "NEXT" || u == "PAGEDOWN") return L"PGDN";
  if (u == "HOME") return L"HOME";
  if (u == "END") return L"END";
  if (u == "UP") return L"\u2191";
  if (u == "DOWN") return L"\u2193";
  if (u == "LEFT") return L"\u2190";
  if (u == "RIGHT") return L"\u2192";
  if (u == "XBUTTON1" || u == "MOUSE4") return L"M4";
  if (u == "XBUTTON2" || u == "MOUSE5") return L"M5";
  if (u.rfind("NUMPAD", 0) == 0 && u.size() > 6) {
    std::wstring out = L"N";
    for (size_t i = 6; i < u.size(); ++i) out.push_back(wchar_t(u[i]));
    return out;
  }
  std::wstring out;
  out.reserve(u.size());
  for (char c : u) out.push_back(wchar_t(c));
  return out;
}

std::string ReadCvarStr(const char* name, const char* fallback = "") {
  std::string v = rex::cvar::GetFlagByName(name);
  return v.empty() ? std::string(fallback) : v;
}

bool ReadCvarBool(const char* name, bool fallback) {
  const std::string v = rex::cvar::GetFlagByName(name);
  if (v.empty()) return fallback;
  return v == "true" || v == "1";
}

// Applies mando_mapa in reverse to find which physical button triggers a logical Xbox button.
// e.g. mando_mapa="a=b,b=a": logical A is triggered by physical B.
PromptButton PhysicalForMandoMapa(PromptButton logical) {
  const std::string mapa = ReadCvarStr("mando_mapa");
  if (mapa.empty()) return logical;
  auto name_of = [](PromptButton b) -> std::string_view {
    switch (b) {
      case PromptButton::kA: return "a";
      case PromptButton::kB: return "b";
      case PromptButton::kX: return "x";
      case PromptButton::kY: return "y";
      case PromptButton::kLB: return "lb";
      case PromptButton::kRB: return "rb";
      case PromptButton::kStart: return "start";
      case PromptButton::kBack: return "back";
      case PromptButton::kGuide: return "guide";
      case PromptButton::kR3: return "rs";
      case PromptButton::kDpadUp: return "up";
      case PromptButton::kDpadDown: return "down";
      case PromptButton::kDpadLeft: return "left";
      case PromptButton::kDpadRight: return "right";
      default: return {};
    }
  };
  auto btn_of = [](std::string_view s) -> PromptButton {
    if (s == "a") return PromptButton::kA;
    if (s == "b") return PromptButton::kB;
    if (s == "x") return PromptButton::kX;
    if (s == "y") return PromptButton::kY;
    if (s == "lb") return PromptButton::kLB;
    if (s == "rb") return PromptButton::kRB;
    if (s == "start") return PromptButton::kStart;
    if (s == "back") return PromptButton::kBack;
    if (s == "guide") return PromptButton::kGuide;
    if (s == "rs") return PromptButton::kR3;
    if (s == "up") return PromptButton::kDpadUp;
    if (s == "down") return PromptButton::kDpadDown;
    if (s == "left") return PromptButton::kDpadLeft;
    if (s == "right") return PromptButton::kDpadRight;
    return PromptButton::kNone;
  };
  const std::string_view target = name_of(logical);
  if (target.empty()) return logical;
  std::string_view rest(mapa);
  while (!rest.empty()) {
    const size_t comma = rest.find(',');
    const std::string_view pair = rest.substr(0, comma);
    rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
    const size_t eq = pair.find('=');
    if (eq == std::string_view::npos) continue;
    const std::string_view phys = pair.substr(0, eq);
    const std::string_view dst = pair.substr(eq + 1);
    if (dst == target) {
      const PromptButton mapped = btn_of(phys);
      if (mapped != PromptButton::kNone) return mapped;
    }
  }
  return logical;
}

struct KeycapSpec {
  std::wstring label;
  int mouse_btn = 0;  // 0=keycap, 1=LMB, 2=RMB, 4=MMB, -1=mouse movement (look)
  bool wide = false;
  bool accent = false;
};

KeycapSpec ResolveKeycap(PromptButton button, bool menu_mode) {
  const bool ctx_keys = ReadCvarBool("mnk_context_menu_keys", true);
  const bool use_menu = ctx_keys && menu_mode;

  auto from_cvar = [](const char* cvar_name, const char* def_val) -> KeycapSpec {
    const std::string raw = ReadCvarStr(cvar_name, def_val);
    const std::string tok = FirstBindToken(raw);
    const int mb = MouseButtonFromToken(tok);
    if (mb != 0) return {L"", mb, false, false};
    const std::wstring lbl = KeyLabelFromToken(tok);
    return {lbl, 0, lbl.size() >= 3, false};
  };

  switch (button) {
    case PromptButton::kA: {
      const std::string raw = ReadCvarStr("keybind_a", "Space,Return");
      if (use_menu && raw == "Space,Return") return {L"ENTER", 0, true, true};
      return from_cvar("keybind_a", "Space,Return");
    }
    case PromptButton::kB: {
      const std::string raw = ReadCvarStr("keybind_b", "Shift");
      if (use_menu && raw == "Shift") return {L"ESC", 0, true, false};
      return from_cvar("keybind_b", "Shift");
    }
    case PromptButton::kX: {
      const std::string raw = ReadCvarStr("keybind_x", "Control,Backspace");
      if (use_menu && raw == "Control,Backspace") return {L"BKSP", 0, true, false};
      return from_cvar("keybind_x", "Control,Backspace");
    }
    case PromptButton::kY:
      return from_cvar("keybind_y", "C");
    case PromptButton::kLB:
      return from_cvar("keybind_left_shoulder", "Q");
    case PromptButton::kRB:
      return from_cvar("keybind_right_shoulder", "E");
    case PromptButton::kLT:
      return from_cvar("keybind_left_trigger", "S,Down");
    case PromptButton::kRT:
      return from_cvar("keybind_right_trigger", "W,Up");
    case PromptButton::kStart:
      return from_cvar("keybind_start", "Escape");
    case PromptButton::kBack:
      return from_cvar("keybind_back", "R");
    case PromptButton::kGuide:
      return {L"F7", 0, false, true};
    case PromptButton::kR3:
      return from_cvar("keybind_rstick_press", "V");
    case PromptButton::kDpadUp:
      return from_cvar("keybind_dpad_up", "1");
    case PromptButton::kDpadDown:
      return from_cvar("keybind_dpad_down", "2");
    case PromptButton::kDpadLeft:
      return from_cvar("keybind_dpad_left", "3,Tab");
    case PromptButton::kDpadRight:
      return from_cvar("keybind_dpad_right", "4");
    case PromptButton::kDpadUpDown: {
      const auto u = from_cvar("keybind_dpad_up", "1").label;
      const auto d = from_cvar("keybind_dpad_down", "2").label;
      return {u + L"/" + d, 0, true, false};
    }
    case PromptButton::kDpadLeftRight: {
      const auto l = from_cvar("keybind_dpad_left", "3,Tab").label;
      const auto r = from_cvar("keybind_dpad_right", "4").label;
      return {l + L"/" + r, 0, true, false};
    }
    case PromptButton::kDpad: {
      const auto u = from_cvar("keybind_dpad_up", "1").label;
      const auto r = from_cvar("keybind_dpad_right", "4").label;
      if (u == L"1" && r == L"4") return {L"1-4", 0, true, false};
      return {u + L"-" + r, 0, true, false};
    }
    case PromptButton::kLStick: {
      const auto w = from_cvar("keybind_lstick_up", "W,Up").label;
      const auto a = from_cvar("keybind_lstick_left", "A,Left").label;
      const auto s = from_cvar("keybind_lstick_down", "S,Down").label;
      const auto d = from_cvar("keybind_lstick_right", "D,Right").label;
      if (w.size() == 1 && a.size() == 1 && s.size() == 1 && d.size() == 1) {
        return {w + a + s + d, 0, true, false};
      }
      return {L"WASD", 0, true, false};
    }
    case PromptButton::kLStickUp:
      return from_cvar("keybind_lstick_up", "W,Up");
    case PromptButton::kLStickDown:
      return from_cvar("keybind_lstick_down", "S,Down");
    case PromptButton::kLStickLeftRight: {
      const auto l = from_cvar("keybind_lstick_left", "A,Left").label;
      const auto r = from_cvar("keybind_lstick_right", "D,Right").label;
      return {l + L"/" + r, 0, true, false};
    }
    case PromptButton::kRStick:
      if (ReadCvarBool("mnk_mouse", false)) return {L"", -1, false, false};
      return {L"NUM", 0, true, false};
    case PromptButton::kRStickUp:
      if (ReadCvarBool("mnk_mouse", false)) return {L"", -1, false, false};
      return from_cvar("keybind_rstick_up", "Numpad8");
    case PromptButton::kRStickDown:
      if (ReadCvarBool("mnk_mouse", false)) return {L"", -1, false, false};
      return from_cvar("keybind_rstick_down", "Numpad2");
    case PromptButton::kNone:
    default:
      return {L"?", 0, false, false};
  }
}

// ---------------------------------------------------------------------------
// Drawing: Keyboard & Mouse icons (128x128)
// ---------------------------------------------------------------------------

void DrawMouseIcon(Canvas& c, int button) {
  const float cx = 64.0f, cy = 64.0f;
  const float bw = 64.0f, bh = 96.0f;
  const float top = cy - bh * 0.5f;
  const float split = top + bh * 0.43f;
  DrawCap(
      c, cx - bw * 0.5f, top, cx + bw * 0.5f, top + bh,
      [&](float x, float y) { return RoundedRectSdf(x, y, cx, cy, bw * 0.5f, bh * 0.5f, bw * 0.46f); },
      5.0f, kRim);

  for (int y = int(top); y <= int(top + bh); ++y) {
    for (int x = int(cx - bw * 0.5f); x <= int(cx + bw * 0.5f); ++x) {
      const float px = x + 0.5f, py = y + 0.5f;
      const float inside = Cov(RoundedRectSdf(px, py, cx, cy, bw * 0.5f - 5.0f, bh * 0.5f - 5.0f, bw * 0.46f - 5.0f));
      if (inside <= 0.0f || py > split + 2.5f) continue;
      if ((button == 1 && px < cx - 2.0f) || (button == 2 && px > cx + 2.0f)) {
        c.Blend(x, y, kAmber, inside);
      }
      const float seam = std::max(1.0f - std::fabs(px - cx) / 2.2f, 1.0f - std::fabs(py - split) / 2.2f);
      c.Blend(x, y, kRim, inside * std::clamp(seam, 0.0f, 1.0f));
    }
  }
  // Scroll wheel
  const float ww = 7.0f, wh = 13.0f, wy = top + bh * 0.24f;
  const Color wheel_col = (button == 4) ? kAmber : kRim;
  for (int y = int(wy - wh) - 2; y <= int(wy + wh) + 2; ++y) {
    for (int x = int(cx - ww) - 2; x <= int(cx + ww) + 2; ++x) {
      c.Blend(x, y, wheel_col, Cov(RoundedRectSdf(x + 0.5f, y + 0.5f, cx, wy, ww, wh, ww)));
    }
  }
}

void DrawKeyboardPrompt(Canvas& c, PromptButton button, bool menu_mode) {
  const KeycapSpec spec = ResolveKeycap(button, menu_mode);
  if (spec.mouse_btn != 0) {
    DrawMouseIcon(c, spec.mouse_btn > 0 ? spec.mouse_btn : 0);
    return;
  }
  const float cx = 64.0f, cy = 64.0f;
  const bool multi = spec.label.size() >= 2;
  const float hw = multi ? 54.0f : 44.0f;
  const float hh = multi ? 38.0f : 44.0f;
  const float radius = 14.0f;
  DrawCap(
      c, cx - hw, cy - hh, cx + hw, cy + hh,
      [&](float x, float y) { return RoundedRectSdf(x, y, cx, cy, hw, hh, radius); },
      5.5f, spec.accent ? kAmber : kRim);
  const float max_w = hw * 2.0f - 20.0f;
  const float max_h = hh * 2.0f - (spec.label.size() >= 4 ? 28.0f : 22.0f);
  DrawTextCentered(c, spec.label, cx, cy, max_w, max_h, kText);
}

// ---------------------------------------------------------------------------
// Drawing: PlayStation DualShock / DualSense icons (128x128)
// ---------------------------------------------------------------------------

void DrawPsFaceButton(Canvas& c, PromptButton btn) {
  const float cx = 64.0f, cy = 64.0f, r = 49.0f;
  DrawCap(
      c, cx - r, cy - r, cx + r, cy + r,
      [&](float x, float y) { return std::hypot(x - cx, y - cy) - r; },
      5.5f, kRim);

  const float stroke = 5.0f;
  if (btn == PromptButton::kA) {
    // Cross (X)
    const float s = 23.0f;
    for (int y = 26; y < 102; ++y) {
      for (int x = 26; x < 102; ++x) {
        const float px = x + 0.5f, py = y + 0.5f;
        const float d1 = SegmentSdf(px, py, cx - s, cy - s, cx + s, cy + s) - stroke;
        const float d2 = SegmentSdf(px, py, cx + s, cy - s, cx - s, cy + s) - stroke;
        c.Blend(x, y, kPsCross, Cov(std::min(d1, d2)));
      }
    }
  } else if (btn == PromptButton::kB) {
    // Circle (O)
    const float rr = 25.0f;
    for (int y = 24; y < 104; ++y) {
      for (int x = 24; x < 104; ++x) {
        const float d = std::fabs(std::hypot(x + 0.5f - cx, y + 0.5f - cy) - rr) - stroke;
        c.Blend(x, y, kPsCircle, Cov(d));
      }
    }
  } else if (btn == PromptButton::kX) {
    // Square
    const float hs = 22.5f;
    for (int y = 26; y < 102; ++y) {
      for (int x = 26; x < 102; ++x) {
        const float d = std::fabs(RoundedRectSdf(x + 0.5f, y + 0.5f, cx, cy, hs, hs, 3.0f)) - stroke;
        c.Blend(x, y, kPsSquare, Cov(d));
      }
    }
  } else if (btn == PromptButton::kY) {
    // Equilateral Triangle
    const float ax = cx, ay = cy - 26.0f;
    const float bx = cx + 26.5f, by = cy + 20.0f;
    const float dx = cx - 26.5f, dy = cy + 20.0f;
    for (int y = 24; y < 104; ++y) {
      for (int x = 24; x < 104; ++x) {
        const float px = x + 0.5f, py = y + 0.5f;
        const float d1 = SegmentSdf(px, py, ax, ay, bx, by);
        const float d2 = SegmentSdf(px, py, bx, by, dx, dy);
        const float d3 = SegmentSdf(px, py, dx, dy, ax, ay);
        c.Blend(x, y, kPsTriangle, Cov(std::min({d1, d2, d3}) - stroke));
      }
    }
  }
}

void DrawPsShoulder(Canvas& c, const std::wstring& label, bool trigger) {
  const float cx = 64.0f, cy = 64.0f;
  if (!trigger) {
    // L1 / R1 bumper pill
    const float hw = 52.0f, hh = 34.0f;
    DrawCap(
        c, cx - hw, cy - hh, cx + hw, cy + hh,
        [&](float x, float y) { return RoundedRectSdf(x, y, cx, cy, hw, hh, 24.0f); },
        5.5f, kRim);
    DrawTextCentered(c, label, cx, cy, 76.0f, 44.0f, kText);
  } else {
    // L2 / R2 tall trigger shape (flared lower rounded rectangle)
    const float hw = 44.0f, hh = 48.0f;
    DrawCap(
        c, cx - hw, cy - hh, cx + hw, cy + hh,
        [&](float x, float y) {
          const float t = std::clamp((y - (cy - hh)) / (2.0f * hh), 0.0f, 1.0f);
          const float w_at_y = hw * (0.86f + 0.14f * t);
          return RoundedRectSdf(x, y, cx, cy, w_at_y, hh, 18.0f);
        },
        5.5f, kRim);
    DrawTextCentered(c, label, cx, cy + 2.0f, 68.0f, 46.0f, kText);
  }
}

void DrawPsDpad(Canvas& c, bool up, bool down, bool left, bool right) {
  const float cx = 64.0f, cy = 64.0f;
  const float arm_len = 46.0f, arm_w = 15.0f;
  // Subtle dark circular backing for contrast
  DrawCap(
      c, cx - 54.0f, cy - 54.0f, cx + 54.0f, cy + 54.0f,
      [&](float x, float y) { return std::hypot(x - cx, y - cy) - 54.0f; },
      3.5f, kDimGrey);

  auto draw_arm = [&](float x0, float y0, float x1, float y1, bool lit) {
    const float acx = (x0 + x1) * 0.5f, acy = (y0 + y1) * 0.5f;
    const float hw = (x1 - x0) * 0.5f, hh = (y1 - y0) * 0.5f;
    const Color fill = lit ? kRim : Color{0.25f, 0.25f, 0.28f};
    const Color border = lit ? kAmber : kRim;
    DrawCap(
        c, x0, y0, x1, y1,
        [&](float x, float y) { return RoundedRectSdf(x, y, acx, acy, hw, hh, 6.0f); },
        3.5f, border, &fill);
  };
  draw_arm(cx - arm_w, cy - arm_len, cx + arm_w, cy - 8.0f, up);
  draw_arm(cx - arm_w, cy + 8.0f, cx + arm_w, cy + arm_len, down);
  draw_arm(cx - arm_len, cy - arm_w, cx - 8.0f, cy + arm_w, left);
  draw_arm(cx + 8.0f, cy - arm_w, cx + arm_len, cy + arm_w, right);
}

void DrawPsStick(Canvas& c, const std::wstring& label, int dir_mask) {
  // dir_mask: bit0=up, bit1=down, bit2=left, bit3=right, bit4=press(R3)
  const float cx = 64.0f, cy = 64.0f;
  const float r = (dir_mask != 0) ? 38.0f : 46.0f;
  DrawCap(
      c, cx - r, cy - r, cx + r, cy + r,
      [&](float x, float y) { return std::hypot(x - cx, y - cy) - r; },
      5.5f, kRim);
  DrawTextCentered(c, label, cx, cy, r * 1.35f, r * 1.15f, kText);
  if (dir_mask & 1) DrawFilledTriangle(c, cx, 7.0f, cx - 14.0f, 22.0f, cx + 14.0f, 22.0f, kRim);
  if (dir_mask & 2) DrawFilledTriangle(c, cx, 121.0f, cx - 14.0f, 106.0f, cx + 14.0f, 106.0f, kRim);
  if (dir_mask & 4) DrawFilledTriangle(c, 7.0f, cy, 22.0f, cy - 14.0f, 22.0f, cy + 14.0f, kRim);
  if (dir_mask & 8) DrawFilledTriangle(c, 121.0f, cy, 106.0f, cy - 14.0f, 106.0f, cy + 14.0f, kRim);
  if (dir_mask & 16) DrawFilledTriangle(c, cx, 23.0f, cx - 13.0f, 8.0f, cx + 13.0f, 8.0f, kAmber);
}

void DrawPlayStationPrompt(Canvas& c, PromptButton logical) {
  const PromptButton btn = PhysicalForMandoMapa(logical);
  switch (btn) {
    case PromptButton::kA:
    case PromptButton::kB:
    case PromptButton::kX:
    case PromptButton::kY:
      DrawPsFaceButton(c, btn);
      break;
    case PromptButton::kLB:
      DrawPsShoulder(c, L"L1", false);
      break;
    case PromptButton::kRB:
      DrawPsShoulder(c, L"R1", false);
      break;
    case PromptButton::kLT:
      DrawPsShoulder(c, L"L2", true);
      break;
    case PromptButton::kRT:
      DrawPsShoulder(c, L"R2", true);
      break;
    case PromptButton::kStart: {
      // PlayStation OPTIONS pill
      const float cx = 64.0f, cy = 64.0f, hw = 52.0f, hh = 30.0f;
      DrawCap(
          c, cx - hw, cy - hh, cx + hw, cy + hh,
          [&](float x, float y) { return RoundedRectSdf(x, y, cx, cy, hw, hh, hh); },
          5.0f, kRim);
      DrawTextCentered(c, L"OPT", cx, cy, 78.0f, 36.0f, kText);
      break;
    }
    case PromptButton::kBack: {
      // PlayStation Touchpad / Share rounded rectangle
      const float cx = 64.0f, cy = 64.0f, hw = 52.0f, hh = 34.0f;
      DrawCap(
          c, cx - hw, cy - hh, cx + hw, cy + hh,
          [&](float x, float y) { return RoundedRectSdf(x, y, cx, cy, hw, hh, 12.0f); },
          5.0f, kRim);
      DrawTextCentered(c, L"PAD", cx, cy, 78.0f, 34.0f, kText);
      break;
    }
    case PromptButton::kGuide: {
      const float cx = 64.0f, cy = 64.0f, r = 48.0f;
      DrawCap(
          c, cx - r, cy - r, cx + r, cy + r,
          [&](float x, float y) { return std::hypot(x - cx, y - cy) - r; },
          5.5f, kRim);
      DrawTextCentered(c, L"PS", cx, cy, 66.0f, 44.0f, kText);
      break;
    }
    case PromptButton::kR3:
      DrawPsStick(c, L"R3", 16);
      break;
    case PromptButton::kDpad:
      DrawPsDpad(c, false, false, false, false);
      break;
    case PromptButton::kDpadUp:
      DrawPsDpad(c, true, false, false, false);
      break;
    case PromptButton::kDpadDown:
      DrawPsDpad(c, false, true, false, false);
      break;
    case PromptButton::kDpadLeft:
      DrawPsDpad(c, false, false, true, false);
      break;
    case PromptButton::kDpadRight:
      DrawPsDpad(c, false, false, false, true);
      break;
    case PromptButton::kDpadUpDown:
      DrawPsDpad(c, true, true, false, false);
      break;
    case PromptButton::kDpadLeftRight:
      DrawPsDpad(c, false, false, true, true);
      break;
    case PromptButton::kLStick:
      DrawPsStick(c, L"L", 0);
      break;
    case PromptButton::kLStickUp:
      DrawPsStick(c, L"L", 1);
      break;
    case PromptButton::kLStickDown:
      DrawPsStick(c, L"L", 2);
      break;
    case PromptButton::kLStickLeftRight:
      DrawPsStick(c, L"L", 4 | 8);
      break;
    case PromptButton::kRStick:
      DrawPsStick(c, L"R", 0);
      break;
    case PromptButton::kRStickUp:
      DrawPsStick(c, L"R", 1);
      break;
    case PromptButton::kRStickDown:
      DrawPsStick(c, L"R", 2);
      break;
    case PromptButton::kNone:
    default:
      break;
  }
}

// ---------------------------------------------------------------------------
// Mipmap pyramid & RGBA8 encoding
// ---------------------------------------------------------------------------

Canvas Downsample(const Canvas& src) {
  Canvas dst(std::max(1u, src.w / 2u), std::max(1u, src.h / 2u));
  for (u32 y = 0; y < dst.h; ++y) {
    for (u32 x = 0; x < dst.w; ++x) {
      float sum[4]{};
      for (u32 dy = 0; dy < 2u; ++dy) {
        for (u32 dx = 0; dx < 2u; ++dx) {
          const u32 sx = std::min(x * 2u + dx, src.w - 1u);
          const u32 sy = std::min(y * 2u + dy, src.h - 1u);
          const float* p = &src.px[(size_t(sy) * src.w + sx) * 4u];
          for (int k = 0; k < 3; ++k) sum[k] += p[k] * p[3];
          sum[3] += p[3];
        }
      }
      float* out = &dst.px[(size_t(y) * dst.w + x) * 4u];
      for (int k = 0; k < 3; ++k) out[k] = sum[3] > 1e-6f ? sum[k] / sum[3] : 0.0f;
      out[3] = sum[3] * 0.25f;
    }
  }
  return dst;
}

std::vector<u8> EncodeRgba8(const Canvas& c) {
  std::vector<u8> out(size_t(c.w) * c.h * 4u);
  for (size_t i = 0; i < out.size(); ++i) {
    out[i] = u8(std::lround(std::clamp(c.px[i], 0.0f, 1.0f) * 255.0f));
  }
  return out;
}

PromptTexture BuildTexture(PromptButton button, PromptStyle style, bool menu_mode) {
  Canvas level(kPromptSize, kPromptSize);
  if (style == PromptStyle::kKeyboard) {
    DrawKeyboardPrompt(level, button, menu_mode);
  } else {
    DrawPlayStationPrompt(level, button);
  }
  PromptTexture tex;
  tex.width = kPromptSize;
  tex.height = kPromptSize;
  for (;;) {
    tex.mips.push_back(EncodeRgba8(level));
    if (level.w == 1 && level.h == 1) break;
    level = Downsample(level);
  }
  return tex;
}

// ---------------------------------------------------------------------------
// Mode parsing, live generation tracking & cache
// ---------------------------------------------------------------------------

enum class Mode : u8 { kAuto = 0, kKeyboard = 1, kXbox = 2, kPlayStation = 3, kOriginal = 4 };

Mode ParseMode(std::string_view s) {
  if (s == "teclado" || s == "keyboard" || s == "kbm" || s == "pc") return Mode::kKeyboard;
  if (s == "xbox" || s == "360" || s == "xbox360") return Mode::kXbox;
  if (s == "playstation" || s == "ps" || s == "ps3" || s == "ps4" || s == "ps5") return Mode::kPlayStation;
  if (s == "original" || s == "off" || s == "0") return Mode::kOriginal;
  return Mode::kAuto;
}

std::atomic<u8> g_mode{u8(Mode::kAuto)};
std::atomic<u32> g_config_gen{1};
std::atomic<int> g_file_override{-1};  // -1 none, 0 keyboard, 1 xbox, 2 playstation

u64 BindingsFingerprint(PromptStyle style, bool menu_mode) {
  u64 h = 0xcbf29ce484222325ull;
  auto mix_str = [&](const std::string& s) {
    for (unsigned char c : s) {
      h ^= c;
      h *= 0x100000001b3ull;
    }
    h ^= 0xFFu;
    h *= 0x100000001b3ull;
  };
  h ^= u8(style);
  h *= 0x100000001b3ull;
  if (style == PromptStyle::kKeyboard) {
    h ^= u8(menu_mode ? 1 : 0);
    h *= 0x100000001b3ull;
    static constexpr const char* kKeys[] = {
        "mnk_context_menu_keys", "mnk_mouse",
        "keybind_a", "keybind_b", "keybind_x", "keybind_y",
        "keybind_left_shoulder", "keybind_right_shoulder",
        "keybind_left_trigger", "keybind_right_trigger",
        "keybind_start", "keybind_back",
        "keybind_dpad_up", "keybind_dpad_down", "keybind_dpad_left", "keybind_dpad_right",
        "keybind_lstick_up", "keybind_lstick_down", "keybind_lstick_left", "keybind_lstick_right",
        "keybind_rstick_up", "keybind_rstick_down", "keybind_rstick_press",
    };
    for (const char* k : kKeys) mix_str(rex::cvar::GetFlagByName(k));
  } else if (style == PromptStyle::kPlayStation) {
    mix_str(rex::cvar::GetFlagByName("mando_mapa"));
  }
  return h;
}

struct CacheKey {
  PromptButton button;
  PromptStyle style;
  bool menu_mode;
  u64 bind_fp;
  bool operator<(const CacheKey& o) const {
    return std::tie(button, style, menu_mode, bind_fp) < std::tie(o.button, o.style, o.menu_mode, o.bind_fp);
  }
};

std::mutex g_cache_mutex;
std::map<CacheKey, PromptTexture> g_cache;

void PollFileOverride() {
  static const char* path = std::getenv("NFSMW_BUTTON_PROMPTS_FILE");
  if (!path || !*path) return;
  static auto last_check = std::chrono::steady_clock::time_point{};
  const auto now = std::chrono::steady_clock::now();
  if (now - last_check < std::chrono::milliseconds(250)) return;
  last_check = now;
  char word[32]{};
  if (FILE* f = std::fopen(path, "r")) {
    if (std::fscanf(f, "%31s", word) == 1) {
      const Mode m = ParseMode(word);
      int next = -1;
      if (m == Mode::kKeyboard) next = 0;
      else if (m == Mode::kXbox || m == Mode::kOriginal) next = 1;
      else if (m == Mode::kPlayStation) next = 2;
      if (g_file_override.exchange(next, std::memory_order_acq_rel) != next) {
        g_config_gen.fetch_add(1, std::memory_order_release);
      }
    }
    std::fclose(f);
  }
}

}  // namespace

void Initialize() {
  static std::once_flag once;
  std::call_once(once, [] {
    if (const char* env = std::getenv("NFSMW_BUTTON_PROMPTS"); env && *env) {
      g_mode.store(u8(ParseMode(env)), std::memory_order_release);
    } else {
      g_mode.store(u8(ParseMode(REXCVAR_GET(nfsmw_iconos_botones))), std::memory_order_release);
    }
    rex::cvar::RegisterChangeCallback("nfsmw_iconos_botones", [](std::string_view, std::string_view v) {
      g_mode.store(u8(ParseMode(v)), std::memory_order_release);
      g_config_gen.fetch_add(1, std::memory_order_release);
    });
    static constexpr const char* kWatched[] = {
        "mnk_context_menu_keys", "mnk_mouse", "mando_mapa",
        "keybind_a", "keybind_b", "keybind_x", "keybind_y",
        "keybind_left_shoulder", "keybind_right_shoulder",
        "keybind_left_trigger", "keybind_right_trigger",
        "keybind_start", "keybind_back",
        "keybind_dpad_up", "keybind_dpad_down", "keybind_dpad_left", "keybind_dpad_right",
        "keybind_lstick_up", "keybind_lstick_down", "keybind_lstick_left", "keybind_lstick_right",
        "keybind_rstick_up", "keybind_rstick_down", "keybind_rstick_press",
    };
    for (const char* name : kWatched) {
      rex::cvar::RegisterChangeCallback(name, [](std::string_view, std::string_view) {
        g_config_gen.fetch_add(1, std::memory_order_release);
      });
    }
  });
}

bool IsCandidate(uint32_t width, uint32_t height, bool is_dxt5) {
  if (!is_dxt5 || width != 32u || height != 32u) return false;
  return Mode(g_mode.load(std::memory_order_acquire)) != Mode::kOriginal;
}

uint64_t HashMip0(const uint8_t* data, size_t bytes) {
  u64 h = 0xcbf29ce484222325ull;
  if (!data) return h;
  for (size_t i = 0; i < bytes; ++i) {
    h ^= data[i];
    h *= 0x100000001b3ull;
  }
  return h;
}

PromptButton Match(uint64_t mip0_hash) {
  for (const auto& entry : kCatalog) {
    if (entry.hash == mip0_hash) return entry.button;
  }
  return PromptButton::kNone;
}

PromptStyle ActiveStyle() {
  const int file_ov = g_file_override.load(std::memory_order_acquire);
  if (file_ov == 0) return PromptStyle::kKeyboard;
  if (file_ov == 1) return PromptStyle::kXbox;
  if (file_ov == 2) return PromptStyle::kPlayStation;

  switch (Mode(g_mode.load(std::memory_order_acquire))) {
    case Mode::kKeyboard:
      return PromptStyle::kKeyboard;
    case Mode::kXbox:
    case Mode::kOriginal:
      return PromptStyle::kXbox;
    case Mode::kPlayStation:
      return PromptStyle::kPlayStation;
    case Mode::kAuto:
    default:
      break;
  }
  switch (rex::input::GetActivePromptDevice()) {
    case rex::input::PromptDevice::kKeyboard:
      return PromptStyle::kKeyboard;
    case rex::input::PromptDevice::kPlayStation:
      return PromptStyle::kPlayStation;
    case rex::input::PromptDevice::kXbox:
    default:
      return PromptStyle::kXbox;
  }
}

uint32_t Generation() {
  PollFileOverride();
  const u32 dev_gen = rex::input::GetPromptDeviceGeneration();
  const u32 cfg_gen = g_config_gen.load(std::memory_order_acquire);
  const u32 ctx_bit = (ActiveStyle() == PromptStyle::kKeyboard &&
                       rex::input::mnk::GetInputContext() == rex::input::mnk::InputContext::kDriving)
                          ? 1u
                          : 0u;
  return (dev_gen * 131u) ^ (cfg_gen * 17u) ^ (ctx_bit << 24);
}

const PromptTexture* GetReplacement(PromptButton button) {
  if (button == PromptButton::kNone) return nullptr;
  const PromptStyle style = ActiveStyle();
  if (style == PromptStyle::kXbox) return nullptr;

  const bool menu_mode = rex::input::mnk::GetInputContext() == rex::input::mnk::InputContext::kMenu;
  const u64 bind_fp = BindingsFingerprint(style, menu_mode);
  const CacheKey key{button, style, menu_mode, bind_fp};

  std::lock_guard lock(g_cache_mutex);
  if (auto it = g_cache.find(key); it != g_cache.end()) {
    return &it->second;
  }
  PromptTexture built = BuildTexture(button, style, menu_mode);
  static constexpr const char* kStyleNames[] = {"xbox", "keyboard", "playstation"};
  REXLOG_DEBUG("[prompts] built {} ({}x{} RGBA8, {} mips) as {}", ButtonName(button), built.width, built.height,
               built.mips.size(), kStyleNames[size_t(style)]);
  auto [it, _] = g_cache.emplace(key, std::move(built));
  return &it->second;
}

const char* ButtonName(PromptButton button) {
  switch (button) {
    case PromptButton::kA: return "A";
    case PromptButton::kB: return "B";
    case PromptButton::kX: return "X";
    case PromptButton::kY: return "Y";
    case PromptButton::kLB: return "LB";
    case PromptButton::kRB: return "RB";
    case PromptButton::kLT: return "LT";
    case PromptButton::kRT: return "RT";
    case PromptButton::kStart: return "START";
    case PromptButton::kBack: return "BACK";
    case PromptButton::kGuide: return "GUIDE";
    case PromptButton::kR3: return "R3";
    case PromptButton::kDpad: return "DPAD";
    case PromptButton::kDpadUp: return "DPAD_UP";
    case PromptButton::kDpadDown: return "DPAD_DOWN";
    case PromptButton::kDpadLeft: return "DPAD_LEFT";
    case PromptButton::kDpadRight: return "DPAD_RIGHT";
    case PromptButton::kDpadUpDown: return "DPAD_UPDOWN";
    case PromptButton::kDpadLeftRight: return "DPAD_LEFTRIGHT";
    case PromptButton::kLStick: return "LSTICK";
    case PromptButton::kLStickUp: return "LSTICK_UP";
    case PromptButton::kLStickDown: return "LSTICK_DOWN";
    case PromptButton::kLStickLeftRight: return "LSTICK_LR";
    case PromptButton::kRStick: return "RSTICK";
    case PromptButton::kRStickUp: return "RSTICK_UP";
    case PromptButton::kRStickDown: return "RSTICK_DOWN";
    case PromptButton::kNone:
    default: return "NONE";
  }
}

}  // namespace nfsmw::renderer::button_prompts
