// Aseprite - private fork modification
// Distributed under the terms of the End-User License Agreement for Aseprite.

#include "app/mods/ui/free_transform.h"
#include "app/mods/ui/warp_mesh.h"

#include "doc/blend_funcs.h"
#include "doc/image.h"

#include <algorithm>
#include <cmath>

namespace app::mods {

QuadMap::QuadMap(const Quad& q)
{
  // Strict convexity in either winding (the existing transform can be
  // flipped). Reject a corner crossing or collapsing onto another edge.
  double first = 0;
  for (int i = 0; i < 4; ++i) {
    const auto a = q[(i + 1) % 4] - q[i];
    const auto b = q[(i + 2) % 4] - q[(i + 1) % 4];
    const double cross = double(a.x) * b.y - double(a.y) * b.x;
    if (!std::isfinite(cross) || std::abs(cross) < 1e-6 ||
        (i && (cross > 0) != (first > 0)))
      return;
    if (!i)
      first = cross;
  }

  m_x = q[0].x;
  m_y = q[0].y;
  const double x1 = q[1].x - m_x, y1 = q[1].y - m_y;
  const double x2 = q[2].x - m_x, y2 = q[2].y - m_y;
  const double x3 = q[3].x - m_x, y3 = q[3].y - m_y;
  const double dx1 = x1 - x2, dx2 = x3 - x2, dx3 = x2 - x1 - x3;
  const double dy1 = y1 - y2, dy2 = y3 - y2, dy3 = y2 - y1 - y3;
  const double det = dx1 * dy2 - dx2 * dy1;
  m_g = (dx3 * dy2 - dx2 * dy3) / det;
  m_h = (dx1 * dy3 - dx3 * dy1) / det;
  // Require a finite projection over the entire source rectangle.
  if (std::min({ 1 + m_g, 1 + m_h, 1 + m_g + m_h }) <= 1e-8)
    return;

  m_a = x1 * (1 + m_g);
  m_b = x3 * (1 + m_h);
  m_c = y1 * (1 + m_g);
  m_d = y3 * (1 + m_h);
  m_valid = true;
}

gfx::PointF QuadMap::project(double u, double v) const
{
  const double d = depth(u, v);
  return gfx::PointF(m_x + (m_a * u + m_b * v) / d,
                    m_y + (m_c * u + m_d * v) / d);
}

bool QuadMap::unproject(double x, double y, double& u, double& v) const
{
  if (!valid())
    return false;
  // Invert x = (a*u+b*v)/(1+g*u+h*v), and likewise for y.
  x -= m_x;
  y -= m_y;
  const double a = m_a - x * m_g, b = m_b - x * m_h;
  const double c = m_c - y * m_g, d = m_d - y * m_h;
  const double det = a * d - b * c;
  if (std::abs(det) < 1e-12)
    return false;
  u = (x * d - b * y) / det;
  v = (a * y - x * c) / det;
  return std::isfinite(u) && std::isfinite(v);
}

bool QuadMap::sample(double x, double y, double& u, double& v) const
{
  return unproject(x, y, u, v) && u >= 0 && u < 1 && v >= 0 && v < 1;
}

template<typename Sample>
void rasterize(doc::Image* dst, const doc::Image* src,
               const doc::Image* mask, const Quad& quad, Sample sample)
{
  float x1 = quad[0].x, x2 = x1, y1 = quad[0].y, y2 = y1;
  for (const auto& p : quad) {
    x1 = std::min(x1, p.x);
    y1 = std::min(y1, p.y);
    x2 = std::max(x2, p.x);
    y2 = std::max(y2, p.y);
  }

  const int left = std::max(0, int(std::floor(x1)));
  const int top = std::max(0, int(std::floor(y1)));
  const int right = std::min(dst->width(), int(std::ceil(x2)));
  const int bottom = std::min(dst->height(), int(std::ceil(y2)));
  const auto maskColor = src->maskColor();
  const auto format = src->pixelFormat();
  for (int y = top; y < bottom; ++y) {
    for (int x = left; x < right; ++x) {
      double u, v;
      if (!sample(x + 0.5, y + 0.5, u, v))
        continue;
      const int sx = std::min(src->width() - 1, int(u * src->width()));
      const int sy = std::min(src->height() - 1, int(v * src->height()));
      if (mask && (sx >= mask->width() || sy >= mask->height() || !mask->getPixel(sx, sy)))
        continue;

      // Match the existing Fast transform's color-key and alpha rules.
      const auto color = src->getPixel(sx, sy);
      switch (format) {
        case doc::IMAGE_RGB:
          if (doc::rgba_geta(maskColor) == 0 ||
              (color & doc::rgba_rgb_mask) != (maskColor & doc::rgba_rgb_mask))
            dst->putPixel(x, y, doc::rgba_blender_normal(dst->getPixel(x, y), color));
          break;
        case doc::IMAGE_GRAYSCALE:
          if (doc::graya_geta(maskColor) == 0 ||
              (color & doc::graya_v_mask) != (maskColor & doc::graya_v_mask))
            dst->putPixel(x, y, doc::graya_blender_normal(dst->getPixel(x, y), color, 255));
          break;
        case doc::IMAGE_INDEXED:
          if (color != maskColor)
            dst->putPixel(x, y, color);
          break;
        case doc::IMAGE_BITMAP:
          if (color)
            dst->putPixel(x, y, color);
          break;
        default: break;
      }
    }
  }
}

void draw_free_transform(doc::Image* dst, const doc::Image* src,
                         const doc::Image* mask, const Quad& quad)
{
  const QuadMap map(quad);
  if (map.valid())
    rasterize(dst, src, mask, quad, [&](double x, double y, double& u, double& v) {
      return map.sample(x, y, u, v);
    });
}

void draw_free_transform_mesh(doc::Image* dst, const doc::Image* src,
                              const doc::Image* mask, const WarpGrid& grid)
{
  for (int y = 0; y + 1 < grid.height(); ++y) {
    for (int x = 0; x + 1 < grid.width(); ++x) {
      const Quad quad = { grid.canvas[grid.index(x, y)], grid.canvas[grid.index(x + 1, y)],
                          grid.canvas[grid.index(x + 1, y + 1)],
                          grid.canvas[grid.index(x, y + 1)] };
      rasterize(dst, src, mask, quad, [&](double px, double py, double& u, double& v) {
        UV mapped, uv;
        if (!grid.projection.unproject(px, py, mapped.x, mapped.y) ||
            !grid.sampleCell(x, y, mapped, uv))
          return false;
        u = uv.x;
        v = uv.y;
        return true;
      });
    }
  }
}

} // namespace app::mods
