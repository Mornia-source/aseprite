// Aseprite - private fork modification
// Distributed under the terms of the End-User License Agreement for Aseprite.

#ifndef APP_MODS_UI_FREE_TRANSFORM_H_INCLUDED
#define APP_MODS_UI_FREE_TRANSFORM_H_INCLUDED
#pragma once

#include "gfx/point.h"

#include <array>

namespace doc {
class Image;
}

namespace app::mods {

using Quad = std::array<gfx::PointF, 4>; // TL, TR, BR, BL

// Projective map from the unit square to a non-degenerate convex quad.
class QuadMap {
public:
  explicit QuadMap(const Quad& corners);
  bool valid() const { return m_valid; }
  double depth(double u, double v) const { return 1 + m_g * u + m_h * v; }
  gfx::PointF project(double u, double v) const;
  bool unproject(double x, double y, double& u, double& v) const;
  bool sample(double x, double y, double& u, double& v) const;

private:
  double m_x = 0, m_y = 0;
  double m_a = 0, m_b = 0, m_c = 0, m_d = 0, m_g = 0, m_h = 0;
  bool m_valid = false;
};

void draw_free_transform(doc::Image* dst, const doc::Image* src,
                         const doc::Image* mask, const Quad& quad);

struct WarpGrid;
void draw_free_transform_mesh(doc::Image* dst, const doc::Image* src,
                              const doc::Image* mask, const WarpGrid& grid);

} // namespace app::mods

#endif
