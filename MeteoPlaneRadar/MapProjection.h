#pragma once

#include <cmath>

// Inverse of ScreenPlanes' local east/north projection, followed by Web Mercator.
struct MapProjection {
  int zoom, left, right, top, bottom;  // inclusive tile indices; X is unwrapped

  bool init(double lat, double lon, float rangeKm, int bearing) {
    if (!std::isfinite(lat) || !std::isfinite(lon) || !std::isfinite(rangeKm) ||
        rangeKm <= 0 || lon < -180 || lon > 180) return false;

    const double degreesPerPixel = rangeKm / (111.0 * RadarRadius);
    const double latitudeRadius = BoundsRadius * degreesPerPixel;
    if (lat - latitudeRadius < -MercatorLimit ||
        lat + latitudeRadius > MercatorLimit) return false;

    const double lonPerPixel = degreesPerPixel / std::cos(lat * Radians);
    const double angle = (bearing % 360) * Radians;
    const float cosBearing = static_cast<float>(std::cos(angle));
    const float sinBearing = static_cast<float>(std::sin(angle));
    const int nativeZoom = static_cast<int>(std::floor(std::log2(360 / (TileSize * lonPerPixel))));
    zoom = nativeZoom < 0 ? 0 : (nativeZoom > MaxZoom ? MaxZoom : nativeZoom);

    for (;;) {
      const int worldSize = TileSize << zoom;
      const double centerX = (lon + 180) / 360 * worldSize;
      const double pixelsPerScreenPixel = lonPerPixel * worldSize / 360;
      const double xRadius = pixelsPerScreenPixel * BoundsRadius;

      // Keep subpixel precision at high zoom by working relative to a nearby
      // integer origin. Local X stays nonnegative across the display.
      xOrigin_ = static_cast<int>(centerX) -
                 static_cast<int>(LookupRadius * pixelsPerScreenPixel + 1);
      xCenter_ = static_cast<float>(centerX - xOrigin_);
      xStepX_ = static_cast<float>(pixelsPerScreenPixel * cosBearing);
      xStepY_ = static_cast<float>(-pixelsPerScreenPixel * sinBearing);
      northStepX_ = -sinBearing;
      northStepY_ = -cosBearing;

      yOrigin_ = static_cast<int>(mercatorY(lat + LookupRadius * degreesPerPixel, worldSize));
      for (int i = 0; i < LookupSize; ++i) {
        const double north = i * 0.5 - LookupRadius;
        mercatorY_[i] = static_cast<float>(
            mercatorY(lat + north * degreesPerPixel, worldSize) - yOrigin_);
      }

      // The extrema of a rotated circle still lie +/- BoundsRadius from
      // its center on either axis. Allow for float rounding in sample().
      constexpr float margin = 1.0f / 1024;
      left = tileForPixel(static_cast<int>(std::floor(centerX - xRadius - margin)));
      right = tileForPixel(static_cast<int>(std::floor(centerX + xRadius + margin)));
      top = tileForPixel(sampleY(BoundsRadius + margin));
      bottom = tileForPixel(sampleY(-BoundsRadius - margin));
      if ((right - left + 1) * (bottom - top + 1) <= MaxTiles) return true;
      if (zoom == 0) return false;
      --zoom;
    }
  }

  // Sample a screen pixel after successful init(). Bounds cover the circle
  // of radius 238; the caller wraps X only when addressing a tile server.
  void sample(int x, int y, int& worldX, int& worldY) const {
    const float dx = x - 240;
    const float dy = y - 240;
    worldX = xOrigin_ + static_cast<int>(xCenter_ + (dx * xStepX_ + dy * xStepY_));
    worldY = sampleY(dx * northStepX_ + dy * northStepY_);
  }

private:
  static constexpr double Radians = 0.017453292519943295;
  static constexpr double MercatorLimit = 85.0511287798066;
  static constexpr int RadarRadius = 230;
  static constexpr int BoundsRadius = 238;
  static constexpr int TileSize = 256;
  static constexpr int MaxZoom = 19;
  static constexpr int MaxTiles = 9;
  static constexpr int LookupRadius = 340;  // covers the 480x480 square at any bearing
  static constexpr int LookupSize = LookupRadius * 4 + 1;  // half-pixel spacing

  int xOrigin_, yOrigin_;
  float xCenter_, xStepX_, xStepY_, northStepX_, northStepY_;
  float mercatorY_[LookupSize];

  static double mercatorY(double lat, int worldSize) {
    if (lat >= MercatorLimit) return 0;
    if (lat <= -MercatorLimit) return worldSize - 1;
    const double mercator = std::log(std::tan((45 + lat * 0.5) * Radians));
    const double y = (1 - mercator / (180 * Radians)) * 0.5 * worldSize;
    return y > worldSize - 1 ? worldSize - 1 : y;
  }

  static int tileForPixel(int pixel) {
    return pixel >= 0 ? pixel / TileSize : (pixel + 1) / TileSize - 1;
  }

  int sampleY(float north) const {
    const float position = (north + LookupRadius) * 2;
    const int index = static_cast<int>(position);
    const float first = mercatorY_[index];
    return yOrigin_ + static_cast<int>(first + (position - index) * (mercatorY_[index + 1] - first));
  }
};

static_assert(sizeof(MapProjection) < 8192, "MapProjection must fit in less than 8 KB");
