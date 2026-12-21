// Aseprite - private fork modification
// Distributed under the terms of the End-User License Agreement for Aseprite.

#ifndef APP_MODS_UI_WARP_MESH_H_INCLUDED
#define APP_MODS_UI_WARP_MESH_H_INCLUDED
#pragma once

#include "app/mods/ui/free_transform.h"
#include "gfx/rect.h"

#include <vector>

namespace app::mods {

using UV = gfx::PointT<double>;

struct WarpGrid {
  QuadMap projection;
  std::vector<double> columns, rows;
  std::vector<UV> warped;
  std::vector<gfx::PointF> canvas;
  std::vector<int> anchors; // Corner order TL, TR, BR, BL, then other edge nodes.

  int width() const { return int(columns.size()); }
  int height() const { return int(rows.size()); }
  int index(int x, int y) const { return y * width() + x; }
  bool toSource(const gfx::PointF& point, UV& uv) const;
  bool sampleCell(int x, int y, const UV& mapped, UV& uv) const;
  gfx::RectF bounds(float cornerThick) const;
  bool valid() const;
};

// Splits live in source UV space. Each line stores displacements at its two
// boundary anchors; internal intersections are interpolated from all four edges.
class WarpMesh {
public:
  bool empty() const { return m_columns.empty() && m_rows.empty(); }
  bool deformed() const;
  WarpGrid grid(const Quad& quad) const;
  bool split(const UV& uv);
  bool moveAnchor(const WarpGrid& grid, int anchor, const gfx::PointF& canvasDelta);

private:
  struct Split {
    double position;
    UV first, second;
  };
  static void insert(std::vector<Split>& axis, double t);
  std::vector<Split> m_columns, m_rows;
};

} // namespace app::mods

#endif
