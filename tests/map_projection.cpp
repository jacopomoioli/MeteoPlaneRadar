// c++ -std=c++11 -O2 -IMeteoPlaneRadar tests/map_projection.cpp -o build/host/map_projection
#include "MapProjection.h"

#include <cassert>
#include <cmath>
#include <initializer_list>
#include <limits>

namespace {
constexpr double Pi = 3.14159265358979323846;
constexpr double Rad = Pi / 180;
constexpr int Radius = 238;
constexpr int Center = 240;

struct Location {
  double lat, lon;
};

struct WorldPixel {
  int x, y;
};

WorldPixel mercator(Location location, int zoom) {
  const int width = 256 << zoom;
  const double latitude = location.lat * Rad;
  const double x = (location.lon + 180) * width / 360;
  const double y = (1 - std::asinh(std::tan(latitude)) / Pi) * width / 2;
  return {static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y))};
}

WorldPixel reference(Location center, float range, int bearing, int zoom, int x, int y) {
  const double screenAngle = std::atan2(x - Center, Center - y);
  const double compass = screenAngle + bearing * Rad;
  const double distance = std::hypot(x - Center, y - Center) * range / 230.0;
  return mercator({center.lat + std::cos(compass) * distance / 111,
                   center.lon + std::sin(compass) * distance / (111 * std::cos(center.lat * Rad))},
                  zoom);
}

int tile(int pixel) {
  return static_cast<int>(std::floor(pixel / 256.0));
}

int idealZoom(Location location, float range) {
  const double kmPerPixelAtZoomZero = 111 * 360 * std::cos(location.lat * Rad) / 256;
  return static_cast<int>(std::floor(std::log2(kmPerPixelAtZoomZero / (range / 230.0))));
}

void checkPixel(const MapProjection& view, Location center, float range, int bearing,
                int x, int y) {
  const WorldPixel expected = reference(center, range, bearing, view.zoom, x, y);
  int worldX, worldY;
  view.sample(x, y, worldX, worldY);
  assert(std::abs(worldX - expected.x) <= 1);
  assert(std::abs(worldY - expected.y) <= 1);
  assert(worldY >= 0 && worldY < (256 << view.zoom));
  assert(tile(worldX) >= view.left && tile(worldX) <= view.right);
  assert(tile(worldY) >= view.top && tile(worldY) <= view.bottom);
}

void checkBounds(const MapProjection& view, Location center, float range) {
  const double latitudeRadius = Radius * range / (230.0 * 111);
  const double longitudeRadius = latitudeRadius / std::cos(center.lat * Rad);
  const WorldPixel topLeft = mercator({center.lat + latitudeRadius, center.lon - longitudeRadius},
                                      view.zoom);
  const WorldPixel bottomRight = mercator({center.lat - latitudeRadius, center.lon + longitudeRadius},
                                          view.zoom);
  assert(view.left == tile(topLeft.x));
  assert(view.right == tile(bottomRight.x));
  assert(view.top == tile(topLeft.y));
  assert(view.bottom == tile(bottomRight.y));
  assert((view.right - view.left + 1) * (view.bottom - view.top + 1) <= 9);
}

void checkAllBearings() {
  const Location center{49.1951, 16.6068};
  MapProjection view;
  for (float range : {10.0f, 25.0f, 50.0f, 100.0f}) {
    for (int bearing = 0; bearing < 360; ++bearing) {
      assert(view.init(center.lat, center.lon, range, bearing));
      assert(view.zoom == idealZoom(center, range));
      checkBounds(view, center, range);
      for (int dy : {-Radius, -183, -51, 0, 51, 183, Radius}) {
        for (int dx : {-Radius, -151, -67, 0, 67, 151, Radius}) {
          if (dx * dx + dy * dy <= Radius * Radius) {
            checkPixel(view, center, range, bearing, Center + dx, Center + dy);
          }
        }
      }
    }
  }
}

void checkCircle(Location center, float range, int bearing) {
  MapProjection view;
  assert(view.init(center.lat, center.lon, range, bearing));
  checkBounds(view, center, range);
  for (int dy = -Radius; dy <= Radius; ++dy) {
    for (int dx = -Radius; dx <= Radius; ++dx) {
      if (dx * dx + dy * dy <= Radius * Radius) {
        checkPixel(view, center, range, bearing, Center + dx, Center + dy);
      }
    }
  }
}

void checkDateline() {
  MapProjection view;
  for (double lon : {-180.0, -179.999, 179.999, 180.0}) {
    assert(view.init(-33.5, lon, 25, 0));
    const int tilesPerSide = 1 << view.zoom;
    int west, east, ignoredY;
    view.sample(Center - Radius, Center, west, ignoredY);
    view.sample(Center + Radius, Center, east, ignoredY);
    if (lon < 0) {
      assert(west < 0 && east >= 0);
      assert(view.left < 0 && view.right >= 0);
    } else {
      assert(west < tilesPerSide * 256 && east >= tilesPerSide * 256);
      assert(view.left < tilesPerSide && view.right >= tilesPerSide);
    }
    checkCircle({-33.5, lon}, 25, 163);
  }
}

void checkLimits() {
  MapProjection view;
  assert(view.init(0, 20, 4400, 27));
  assert(view.zoom < idealZoom({0, 20}, 4400));
  checkBounds(view, {0, 20}, 4400);
  assert(view.init(47, 150, 0.01f, 121));
  assert(view.zoom == 19);
  checkPixel(view, {47, 150}, 0.01f, 121, Center, Center);
  checkPixel(view, {47, 150}, 0.01f, 121, Center + Radius, Center);

  const float infinity = std::numeric_limits<float>::infinity();
  const double nan = std::numeric_limits<double>::quiet_NaN();
  assert(!view.init(84.5, 0, 100, 8));
  assert(!view.init(-84.5, 0, 100, 8));
  assert(!view.init(90, 0, 10, 0));
  assert(!view.init(nan, 0, 25, 0));
  assert(!view.init(0, nan, 25, 0));
  assert(!view.init(0, 181, 25, 0));
  assert(!view.init(0, 0, infinity, 0));
  assert(!view.init(0, 0, 0, 0));
  assert(!view.init(0, 0, -25, 0));
}
}  // namespace

int main() {
  checkAllBearings();
  checkDateline();
  checkCircle({84.1, 32}, 100, 45);
  checkCircle({-84.1, -32}, 100, -90);
  checkCircle({49.1951, 16.6068}, 10, 744);
  checkLimits();
}
