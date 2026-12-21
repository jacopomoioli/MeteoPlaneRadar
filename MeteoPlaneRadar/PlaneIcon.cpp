// =============================================================================
//  MeteoPlaneRadar
//  Aircraft icons by type - see PlaneIcon.h.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#include "PlaneIcon.h"
#include "UI.h"
#include "Canvas16.h"
#include "PlaneIconData.h"
#include <math.h>
#include <string.h>
#include <ctype.h>

// -----------------------------------------------------------------------------
//  Type lists
//
//  Space separated and space padded, so " A320 " cannot match inside "A3200".
//  Upper case; the lookup upper-cases the incoming code. Mostly the lists from
//  adsb-radar.com, plus the common types it does not name (Robinson helicopters,
//  Zlins, Cirrus, Diamonds, the Airbus/Boeing variants with newer designators).
// -----------------------------------------------------------------------------
static const char L_HELI[] =
  " EC20 F3 F03 EC25 EC30 EC35 EC35E EC135 EC135T2 EC145 EC145T EC145T2 EC145T2M EC155"
  " EC155B EC155B1 EC175 AS32 AS350 AS355 AS365 AS365N AS365N2 A129 A129D A139 BK117"
  " BK117A BK117B BK117C BK117D BK117C1 BK117C2 BK117C3 BK117C4 BK117C5 H60 H60M H145"
  " H145M H47 H64 H65 S76 MI8 MI17 MI24 MI28 MI35 MI26 KA27 KA32 KA50 KA52 EC45 B429"
  " A109 BK17 EC75 EC55 EXPL AS50 AS55 AS65 H160 R22 R44 R66 B06 B407 B412 B212 A169"
  " A189 S92 NH90 EH10 UH1 H500 ";
static const char L_TILT[] = " B609 AW609 V22 ";
static const char L_GLIDER[] =
  " A21C ARCP ARCUS ARCUSM ARCUST ASK13 ASK18 ASK21 ASK23 AS15 AS17 AS19 AS20 AS22 AS24"
  " AS27 AS28 AS29 AS30 ASTI TWINASTI B1 CALIFA21 DG1000 DG1000T DG300 DG40 DG400 DG505"
  " DG600 DG808 DISCUS DISCUS2 DISCUS3 DISC DUOD F01 F1 F02 F2 FOX GLID HPH304 HPH304E"
  " HPH304S JANM JANUSC JANC JANS JS1 JS3 JS5 JS7 JS8 KA6 KA6CR K6 LA12 LA17 LA19 L13 L23"
  " LIBE LS01 LS03 LS04 LS06 LS07 LS08 LS09 LS10 LS11 LS4 LS6 LS8 LS9 MINI-NIMBUS"
  " MISTRALC PERKOZ PHOE PHOEBUS PIK20 PIK20B PIK20D PIK20E SWIFT S1 SZ30 SZ36 SZ48 SZ50"
  " TAURUS ULTRALIGH VEN2 VENTUS2 VEN3 VENTUS3 VENB VENTUSB VENC VENTUSC VENT B4 F6 F7"
  " F06 F07 PARAGLIDE ULAC B4208 FOKA4 FOKA5 FOKA6 FOKA7 SZD56 DIANA2 SZD59 SZD54 SZD48"
  " SZD42 SZD41 ASW20 ASW22 ASW24 ASW27 ASW28 ASW29 ASW30 ";
static const char L_FIGHTER[] =
  " HAWK L39 L159 ALPH G4SUPER T50 YK130 M346 EUFI RALE RFAL SU57 SU27 MG29 F15 F16 F18H"
  " F18S F22 F35 F5 AJET T38 TOR GRIF MIR2 ";
static const char L_FREIGHT[] = " A124 A225 IL76 C5 C5M C17 AN22 ";
static const char L_MILTRANS[] = " C130 C130H C130J C130J30 C30J C27J C160 A400 AN12 ";
static const char L_QUAD[] =
  " A340 A342 A343 A345 A346 B741 B742 B743 B744 B747 B748 B74D B74S B74R BLCF"
  " BSCA C135 K35R B703 E3TF E3CF IL96 ";
static const char L_WIDE[] =
  " A300 A306 A30B A310 A3ST B762 B763 B764 B767"
  " B772 B773 B777 B778 B779 B77L B77W B787 B788 B789 B78X MD11 DC10 ";
static const char L_NARROW[] =
  " BCS1 BCS3 C919 B727 B752 B753 B757 ";
static const char L_REGIONAL[] =
  " CRJX CRJ CRJ1 CRJ2 CRJ7 CRJ9 CRJ100 CRJ200 CRJ440 CRJ700 CRJ705 CRJ900 CRJ900ER"
  " CRJ1000 CRJ1000ER E170 E175 E75S E75L E190 E195 E290 E295 ERJ ERJ135 ERJ140 ERJ145"
  " E135 E145 E35L F70 F100 MD81 MD82 MD83 MD87 MD88 MD90 MD95 B712 BA46 B461 B462 B463"
  " AT146 AVRO RJ RJ70 RJ85 RJ1H AVRORJ70 AVRORJ85 AVRORJ100 SU95 A148 J328 ";
static const char L_BIZJET[] =
  " FA7X FA8X FA10 FA20 FA50 FA900 FA2000 FA2000LX FA2000S FA2000EX F900 F2TH G650 GLF3"
  " GLF4 GLF4E GLF5 GLF6 GLF7 GL7T GL5T GLEX G450 BE40 E50P E55P E500 E550 CL60 CL65 CL35"
  " CL30 C25A C25B C25C C525 C525A C525B C525C C510 C510A C510B C56X C560 C560XL C56"
  " C680 C680A C68A C650 C650ER C750 C750ER LJ35 LJ35A LJ35A3 LJ45 LJ45EA LJ45XR LJ60"
  " LJ60XR LJ75 PHENOM100 PHENOM300 HAWK100 HAWK125 H25B H25C PRM1 HDJT SF50 PC24 EA50 ";
static const char L_TWINPROP[] =
  " DH8A DH8B DH8C DH8D AT43 AT45 AT46 AT72 AT75 AT76 DA42 DA62 BE20 B350 BE30 BE9L"
  " BE9T BE10 SW4 SF34 C408 B190 BE58 E120 PA44 L410 P06T PAY1 BE76 D28D D228 D328 JS31"
  " JS32 JS41 SB20 F50 C212 CN35 BN2P DHC6 CL2P CL2T CL4T CL215 CL415 CANSO PBY ";
static const char L_LIGHT[] =
  " B209 C150 C152 C172 C172R C172S C182 C206 C210 C340 CRUZ M20 M20J M20K M20P M20T"
  " C208 PC12 BE33 BE35 BE36 SIRA JFOX P46T FK9 F260 PC6T DR40 SLG2 SLG4 SLGP SLG5 VL3"
  " BR23 BR24 CT2K CTSW CTLS FK14 ICP2 ICP3 EV97 EVSS WT9 WT91 RANS TL20 TL22 TL200 TL300"
  " P96G TEC2 TEC4 STIN SKYR CH60 CH70 CH80 CH200 CH650 P68 P68T VTOR FDCT PA11 PA12 PA14"
  " PA15 PA16 PA17 PA18 PA20 PA22 PA24 PA25 P28A P28B P28R P28S P28T P28U PA32 PA38 TWEN"
  " SR20 SR22 DA20 DA40 C42 Z42 Z43 Z142 Z242 Z26 Z37 DHC2 DHC3 ";

struct KindList { const char* list; uint8_t kind; };
// Order matters only for the few codes on two lists; the more specific kind
// comes first.
static const KindList LISTS[] = {
  { " A318 A319 A19N ", PI_A319 },
  { " A320 A20N ", PI_A320 },
  { " A321 A21N ", PI_A321 },
  { " B731 B732 B733 B735 B736 B737 B37M ", PI_B737 },
  { " B734 B738 B38M ", PI_B738 },
  { " B739 B39M B3XM ", PI_B739 },
  { " A330 A332 A333 A338 A339 ", PI_A330 },
  { " A350 A359 A35K ", PI_A350 },
  { " A380 A388 ", PI_A380 },
  { L_HELI, PI_HELI }, { L_TILT, PI_TILTROTOR }, { L_GLIDER, PI_GLIDER },
  { L_FIGHTER, PI_FIGHTER }, { L_FREIGHT, PI_FREIGHTER }, { L_MILTRANS, PI_MILTRANS },
  { L_QUAD, PI_QUAD }, { L_WIDE, PI_WIDE }, { L_NARROW, PI_NARROW },
  { L_REGIONAL, PI_REGIONAL }, { L_BIZJET, PI_BIZJET }, { L_TWINPROP, PI_TWINPROP },
  { L_LIGHT, PI_LIGHT },
};

struct Prefix { const char* p; uint8_t kind; };
static const Prefix PREFIXES[] = {
  { "B73", PI_NARROW }, { "B75", PI_NARROW }, { "B74", PI_QUAD },
  { "B76", PI_WIDE }, { "B77", PI_WIDE }, { "B78", PI_WIDE },
  { "A31", PI_NARROW }, { "A32", PI_NARROW }, { "A2", PI_NARROW },
  { "A33", PI_WIDE }, { "A35", PI_WIDE }, { "A34", PI_QUAD }, { "A38", PI_QUAD },
  { "CRJ", PI_REGIONAL }, { "ERJ", PI_REGIONAL }, { "E17", PI_REGIONAL },
  { "E19", PI_REGIONAL }, { "E29", PI_REGIONAL },
  { "DH8", PI_TWINPROP }, { "AT4", PI_TWINPROP }, { "AT7", PI_TWINPROP },
  { "LJ", PI_BIZJET }, { "GLF", PI_BIZJET }, { "FA", PI_BIZJET }, { "C25", PI_BIZJET },
  { "C5", PI_BIZJET }, { "C6", PI_BIZJET }, { "C7", PI_BIZJET },
  { "EC", PI_HELI }, { "MI", PI_HELI }, { "KA", PI_HELI }, { "R4", PI_HELI },
  { "R6", PI_HELI }, { "H1", PI_HELI }, { "H6", PI_HELI },
  { "C1", PI_LIGHT }, { "C2", PI_LIGHT }, { "PA", PI_LIGHT }, { "P28", PI_LIGHT },
  { "SR2", PI_LIGHT }, { "DA4", PI_LIGHT }, { "DA2", PI_LIGHT }, { "Z", PI_LIGHT },
};

static bool inList(const char* list, const char* code) {
  char key[16];
  const size_t n = strlen(code);
  if (n == 0 || n > sizeof(key) - 3) return false;
  key[0] = ' ';
  memcpy(key + 1, code, n);
  key[n + 1] = ' ';
  key[n + 2] = '\0';
  return strstr(list, key) != nullptr;
}

uint8_t PlaneIcon_Classify(const char* type, const char* cat) {
  char code[12] = "";
  if (type) {
    size_t i = 0;
    for (; type[i] && i < sizeof(code) - 1; i++) code[i] = (char)toupper((unsigned char)type[i]);
    code[i] = '\0';
  }
  if (code[0]) {
    for (const KindList& k : LISTS) if (inList(k.list, code)) return k.kind;
    for (const Prefix& p : PREFIXES)
      if (strncmp(code, p.p, strlen(p.p)) == 0) return p.kind;
  }
  if (cat && cat[0] && cat[1]) {
    const char c0 = (char)toupper((unsigned char)cat[0]), c1 = cat[1];
    if (c0 == 'A') {
      switch (c1) {
        case '1': return PI_LIGHT;      // light, < 15 500 lb
        case '2': return PI_BIZJET;     // small, < 75 000 lb
        case '3': return PI_NARROW;     // large
        case '4': return PI_NARROW;     // high vortex large (B757)
        case '5': return PI_WIDE;       // heavy
        case '6': return PI_FIGHTER;    // high performance
        case '7': return PI_HELI;       // rotorcraft
      }
    } else if (c0 == 'B') {
      switch (c1) {
        case '1': return PI_GLIDER;
        case '2': return PI_BALLOON;
        case '4': return PI_LIGHT;      // ultralight / hang glider
        case '6': return PI_DRONE;
      }
    }
  }
  return PI_GENERIC;
}

static const PlaneIconMask& displayedMask(uint8_t kind, bool hasTrack) {
  if (kind >= PI_UNKNOWN_TRACK) kind = PI_GENERIC;
  if (!hasTrack && kind != PI_BALLOON && kind != PI_DRONE) kind = PI_UNKNOWN_TRACK;
  return PLANE_ICON_MASKS[kind];
}

float PlaneIcon_Radius(uint8_t kind, bool hasTrack) {
  return displayedMask(kind, hasTrack).radius;
}

const uint8_t* PlaneIcon_Legend(size_t& length) {
  length = sizeof(PLANE_ICON_LEGEND);
  return PLANE_ICON_LEGEND;
}

static inline uint16_t blend565(uint16_t bg, uint16_t fg, unsigned alpha) {
  if (alpha == 0) return bg;
  if (alpha == 15) return fg;
  const unsigned back = 15 - alpha;
  const unsigned r = ((bg >> 11) * back + (fg >> 11) * alpha + 7) / 15;
  const unsigned g = (((bg >> 5) & 63) * back + ((fg >> 5) & 63) * alpha + 7) / 15;
  const unsigned b = ((bg & 31) * back + (fg & 31) * alpha + 7) / 15;
  return (r << 11) | (g << 5) | b;
}

static inline unsigned interpolate(unsigned a, unsigned b, unsigned c, unsigned d,
                                   unsigned fx, unsigned fy) {
  const unsigned top = a * (16 - fx) + b * fx;
  const unsigned bottom = c * (16 - fx) + d * fx;
  return (top * (16 - fy) + bottom * fy + 128) >> 8;
}

void PlaneIcon_Draw(int x, int y, float trackDeg, bool hasTrack, uint8_t kind, uint16_t col,
                    float zoom) {
  if (!(zoom > 0.0f)) return;
  auto* pixels = static_cast<Canvas16*>(gfx)->getFramebuffer();
  if (!pixels) return;
  const int width = gfx->width(), height = gfx->height();
  const PlaneIconMask& icon = displayedMask(kind, hasTrack);
  const uint8_t* mask = PLANE_ICON_PIXELS + icon.offset;
  const bool rotates = hasTrack && kind != PI_BALLOON && kind != PI_DRONE;
  const float angle = rotates ? trackDeg * 0.0174532925f : 0.0f;
  const float cosA = cosf(angle), sinA = sinf(angle);
  const float halfW = (float)icon.width * zoom / (2 * PLANE_ICON_MASK_SCALE);
  const float halfH = (float)icon.height * zoom / (2 * PLANE_ICON_MASK_SCALE);
  const int boxX = (int)ceilf(fabsf(cosA) * halfW + fabsf(sinA) * halfH);
  const int boxY = (int)ceilf(fabsf(sinA) * halfW + fabsf(cosA) * halfH);
  const int left = max(0, x - boxX), right = min(width - 1, x + boxX);
  const int top = max(0, y - boxY), bottom = min(height - 1, y + boxY);

  // Inverse rotation in 8.8 fixed point. Each screen pixel reads from the
  // pre-rendered mask, so outline thickness and antialiasing survive rotation.
  const float sourceScale = (256.0f * PLANE_ICON_MASK_SCALE) / zoom;
  const int stepCos = (int)lroundf(cosA * sourceScale);
  const int stepSin = (int)lroundf(sinA * sourceScale);
  const int centerU = (icon.width - 1) * 128;
  const int centerV = (icon.height - 1) * 128;
  const unsigned limitU = (icon.width - 1) * 256;
  const unsigned limitV = (icon.height - 1) * 256;
  for (int sy = top; sy <= bottom; ++sy) {
    int u = centerU + (left - x) * stepCos + (sy - y) * stepSin;
    int v = centerV - (left - x) * stepSin + (sy - y) * stepCos;
    uint16_t* out = pixels + sy * width;
    for (int sx = left; sx <= right; ++sx, u += stepCos, v -= stepSin) {
      if ((unsigned)u >= limitU || (unsigned)v >= limitV) continue;
      const uint8_t* sample = mask + (v >> 8) * icon.width + (u >> 8);
      const uint8_t a = sample[0], b = sample[1], c = sample[icon.width], d = sample[icon.width + 1];
      if (!(a | b | c | d)) continue;
      const unsigned fx = (u >> 4) & 15, fy = (v >> 4) & 15;
      const unsigned fill = interpolate(a & 15, b & 15, c & 15, d & 15, fx, fy);
      if (fill == 15) {
        out[sx] = col;
      } else {
        const unsigned outline = interpolate(a >> 4, b >> 4, c >> 4, d >> 4, fx, fy);
        if (outline) out[sx] = blend565(blend565(out[sx], C_BLACK, outline), col, fill);
      }
    }
  }
}
