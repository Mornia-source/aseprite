// Aseprite
// Copyright (C) 2020-2024  Igara Studio S.A.
// Copyright (C) 2001-2018  David Capello
//
// This program is distributed under the terms of
// the End-User License Agreement for Aseprite.

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif

#include "app/transformation.h"
#ifdef ENABLE_MODS
  #include "app/mods/ui/free_transform.h"
#endif

#include "gfx/point.h"
#include "gfx/size.h"

#include <algorithm>
#include <cmath>

namespace app {

using namespace gfx;

Transformation::Transformation()
{
}

Transformation::Transformation(const RectF& bounds, const float cornerThick)
  : m_bounds(bounds)
  , m_cornerThick(cornerThick)
{
  m_pivot.x = bounds.x + bounds.w / 2;
  m_pivot.y = bounds.y + bounds.h / 2;
}

Transformation::Corners Transformation::transformedCorners() const
{
  Corners corners(m_bounds);

  // TODO We could create a composed 4x4 matrix with all
  // transformation and apply the same matrix to avoid calling
  // rotatePoint/cos/sin functions 4 times, anyway, it's not
  // critical at this point.

  for (std::size_t c = 0; c < corners.size(); ++c) {
#ifdef ENABLE_MODS
    corners[c] += m_cornerOffsets[c];
#endif
    corners[c] = Transformation::rotatePoint(corners[c], m_pivot, m_angle, m_skew);
  }
  return corners;
}

void Transformation::displacePivotTo(const PointF& newPivot)
{
  // Reposition the affine origin, leaving the local corner offsets intact.
  gfx::PointF pt = rotatePoint(m_bounds.origin(), m_pivot, m_angle, m_skew);

  // Rotate-back the position of the rotated origin (corners[0]) using
  // the new pivot.
  pt = rotatePoint(pt, newPivot, -m_angle, 0.0);
  pt = rotatePoint(pt, newPivot, 0.0, -m_skew);

  // Change the new pivot.
  m_pivot = newPivot;
  m_bounds = RectF(pt, m_bounds.size());
}

#ifdef ENABLE_MODS
bool Transformation::hasCornerOffsets() const
{
  for (const auto& offset : m_cornerOffsets) {
    if (offset.x != 0 || offset.y != 0)
      return true;
  }
  return false;
}

mods::WarpGrid Transformation::warpGrid(const gfx::PointF& origin) const
{
  const auto corners = transformedCorners();
  return m_warpMesh.grid({ corners[0] - origin, corners[1] - origin,
                           corners[2] - origin, corners[3] - origin });
}

bool Transformation::insideWarp(const gfx::PointF& canvasPoint) const
{
  mods::UV uv;
  return warpGrid().toSource(canvasPoint, uv);
}

bool Transformation::addWarpSplit(const gfx::PointF& canvasPoint)
{
  mods::UV uv;
  if (!warpGrid().toSource(canvasPoint, uv))
    return false;
  auto candidate = m_warpMesh;
  if (!candidate.split(uv))
    return false;
  const auto c = transformedCorners();
  if (!candidate.grid({ c[0], c[1], c[2], c[3] }).valid())
    return false;
  m_warpMesh = std::move(candidate);
  return true;
}

static bool warp_bounds_allowed(const gfx::RectF& old, const gfx::RectF& bounds)
{
  // The preview also allocates an image and a selection mask.
  return double(bounds.w) * bounds.h <= std::max(16.0 * 1024 * 1024, double(old.w) * old.h);
}

bool Transformation::moveWarpAnchor(int anchor, const gfx::PointF& canvasDelta)
{
  if (canvasDelta == gfx::PointF())
    return true;
  const auto c = transformedCorners();
  const mods::Quad quad{ c[0], c[1], c[2], c[3] };
  const auto old = m_warpMesh.grid(quad);
  auto candidate = m_warpMesh;
  if (!candidate.moveAnchor(old, anchor, canvasDelta))
    return false;
  const auto grid = candidate.grid(quad);
  if (!grid.valid() || !warp_bounds_allowed(old.bounds(m_cornerThick), grid.bounds(m_cornerThick)))
    return false;
  m_warpMesh = std::move(candidate);
  return true;
}

bool Transformation::moveCorner(int corner, const gfx::PointF& canvasDelta)
{
  const auto previous = m_cornerOffsets[corner];
  auto delta = rotatePoint(canvasDelta, PointF(0, 0), -m_angle, 0);
  delta = rotatePoint(delta, PointF(0, 0), 0, -m_skew);
  const auto old = transformedBounds();
  m_cornerOffsets[corner] += delta;
  const auto grid = warpGrid();
  if (!grid.valid() || !warp_bounds_allowed(old, grid.bounds(m_cornerThick))) {
    m_cornerOffsets[corner] = previous;
    return false;
  }
  return true;
}
#endif

PointF Transformation::rotatePoint(const PointF& point,
                                   const PointF& pivot,
                                   const float angle,
                                   const float skew)
{
  const float cos = std::roundl(std::cos(-angle) * 100000.0f) / 100000.0f;
  const float sin = std::roundl(std::sin(-angle) * 100000.0f) / 100000.0f;
  const float tan = std::roundl(std::tan(skew) * 100000.0f) / 100000.0f;
  float dx = point.x - pivot.x;
  float dy = point.y - pivot.y;
  dx += dy * tan;
  return PointF(pivot.x + dx * cos - dy * sin, pivot.y + dx * sin + dy * cos);
}

RectF Transformation::transformedBounds() const
{
#ifdef ENABLE_MODS
  if (warped())
    return warpGrid().bounds(m_cornerThick);
#endif

  // Get transformed corners
  Corners corners = transformedCorners();

  // Create a union of all corners
  RectF bounds;
  for (int i = 0; i < Corners::NUM_OF_CORNERS; ++i)
    bounds = bounds.createUnion(RectF(corners[i].x, corners[i].y, m_cornerThick, m_cornerThick));

  return bounds.floor();
}

} // namespace app
