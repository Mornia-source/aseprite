// Aseprite - private fork modification
// Distributed under the terms of the End-User License Agreement for Aseprite.

#include "app/mods/ui/warp_mesh.h"

#include <algorithm>
#include <cmath>

namespace app::mods {

namespace {

double cross(const UV& a, const UV& b)
{
  return a.x * b.y - a.y * b.x;
}

enum { kMaxSplits = 16 };
constexpr double kMinSpacing = 1.0 / 1024.0;

bool segments_intersect(const UV& a, const UV& b, const UV& c, const UV& d)
{
  if (std::max(a.x, b.x) < std::min(c.x, d.x) || std::max(c.x, d.x) < std::min(a.x, b.x) ||
      std::max(a.y, b.y) < std::min(c.y, d.y) || std::max(c.y, d.y) < std::min(a.y, b.y))
    return false;
  return cross(b - a, c - a) * cross(b - a, d - a) <= 0 &&
         cross(d - c, a - c) * cross(d - c, b - c) <= 0;
}

} // namespace

WarpGrid WarpMesh::grid(const Quad& quad) const
{
  WarpGrid grid{ QuadMap(quad) };
  if (!grid.projection.valid())
    return grid;

  grid.columns.push_back(0);
  grid.rows.push_back(0);
  for (const auto& split : m_columns)
    grid.columns.push_back(split.position);
  for (const auto& split : m_rows)
    grid.rows.push_back(split.position);
  grid.columns.push_back(1);
  grid.rows.push_back(1);

  for (int y = 0; y < grid.height(); ++y) {
    const double v = grid.rows[y];
    for (int x = 0; x < grid.width(); ++x) {
      const double u = grid.columns[x];
      UV p(u, v);
      if (x > 0 && x + 1 < grid.width()) {
        const auto& col = m_columns[x - 1];
        p += col.first * (1 - v) + col.second * v;
      }
      if (y > 0 && y + 1 < grid.height()) {
        const auto& row = m_rows[y - 1];
        p += row.first * (1 - u) + row.second * u;
      }
      grid.warped.push_back(p);
      grid.canvas.push_back(grid.projection.project(p.x, p.y));
    }
  }

  // Preserve the four original corner handles, followed by top/bottom
  // pairs in column order and left/right pairs in row order.
  const int right = grid.width() - 1, bottom = grid.height() - 1;
  grid.anchors = { grid.index(0, 0), grid.index(right, 0),
                   grid.index(right, bottom), grid.index(0, bottom) };
  for (int x = 1; x < right; ++x) {
    grid.anchors.push_back(grid.index(x, 0));
    grid.anchors.push_back(grid.index(x, bottom));
  }
  for (int y = 1; y < bottom; ++y) {
    grid.anchors.push_back(grid.index(0, y));
    grid.anchors.push_back(grid.index(right, y));
  }
  return grid;
}

bool WarpMesh::deformed() const
{
  const auto displaced = [](const Split& s) { return s.first != UV() || s.second != UV(); };
  return std::any_of(m_columns.begin(), m_columns.end(), displaced) ||
         std::any_of(m_rows.begin(), m_rows.end(), displaced);
}

void WarpMesh::insert(std::vector<Split>& axis, double t)
{
  if (axis.size() >= kMaxSplits || t <= kMinSpacing || t >= 1 - kMinSpacing)
    return;
  const auto next = std::lower_bound(axis.begin(), axis.end(), t,
                                     [](const Split& s, double x) { return s.position < x; });
  const Split before = next == axis.begin() ? Split{ 0, {}, {} } : *(next - 1);
  const Split after = next == axis.end() ? Split{ 1, {}, {} } : *next;
  if (t - before.position <= kMinSpacing || after.position - t <= kMinSpacing)
    return;

  // Refine the existing deformation rather than moving the artwork just
  // because a control line was added.
  const double f = (t - before.position) / (after.position - before.position);
  axis.insert(next, { t, before.first * (1 - f) + after.first * f,
                       before.second * (1 - f) + after.second * f });
}

bool WarpMesh::split(const UV& uv)
{
  const auto count = m_columns.size() + m_rows.size();
  insert(m_columns, uv.x);
  insert(m_rows, uv.y);
  return m_columns.size() + m_rows.size() != count;
}

bool WarpMesh::moveAnchor(const WarpGrid& grid, int anchor, const gfx::PointF& canvasDelta)
{
  if (anchor < 4 || anchor >= int(grid.anchors.size()))
    return false;
  const int index = grid.anchors[anchor];
  const auto destination = grid.canvas[index] + canvasDelta;
  UV p;
  if (!grid.projection.unproject(destination.x, destination.y, p.x, p.y))
    return false;
  const bool column = anchor - 4 < int(m_columns.size() * 2);
  const int slot = anchor - 4 - (column ? 0 : int(m_columns.size() * 2));
  auto& s = (column ? m_columns : m_rows)[slot / 2];
  (slot % 2 ? s.second : s.first) += p - grid.warped[index];
  return true;
}

gfx::RectF WarpGrid::bounds(float cornerThick) const
{
  gfx::RectF bounds;
  for (const auto& p : canvas)
    bounds |= gfx::RectF(p.x, p.y, cornerThick, cornerThick);
  // Round outwards before converting to integer image bounds; flooring
  // only the origin would lose pixels at the lower or right edge.
  const float x1 = std::floor(bounds.x), y1 = std::floor(bounds.y);
  return gfx::RectF(x1, y1, std::ceil(bounds.x2()) - x1, std::ceil(bounds.y2()) - y1);
}

bool WarpGrid::valid() const
{
  if (!projection.valid())
    return false;
  for (std::size_t i = 0; i < warped.size(); ++i) {
    if (projection.depth(warped[i].x, warped[i].y) <= 1e-8 ||
        !std::isfinite(canvas[i].x) || !std::isfinite(canvas[i].y))
      return false;
  }

  // Convex cells in consistent winding, plus a simple outer boundary,
  // keep the mesh injective so the rasterizer never blends overlapping cells.
  for (int y = 0; y + 1 < height(); ++y) {
    for (int x = 0; x + 1 < width(); ++x) {
      const UV q[] = { warped[index(x, y)], warped[index(x + 1, y)],
                       warped[index(x + 1, y + 1)], warped[index(x, y + 1)] };
      for (int i = 0; i < 4; ++i) {
        if (cross(q[(i + 1) % 4] - q[i], q[(i + 2) % 4] - q[(i + 1) % 4]) <= 1e-10)
          return false;
      }
    }
  }

  std::vector<int> border;
  const int right = width() - 1, bottom = height() - 1;
  for (int x = 0; x < right; ++x)
    border.push_back(index(x, 0));
  for (int y = 0; y < bottom; ++y)
    border.push_back(index(right, y));
  for (int x = right; x > 0; --x)
    border.push_back(index(x, bottom));
  for (int y = bottom; y > 0; --y)
    border.push_back(index(0, y));

  for (std::size_t i = 0; i < border.size(); ++i) {
    for (std::size_t j = i + 2; j < border.size(); ++j) {
      if (i == 0 && j + 1 == border.size())
        continue;
      if (segments_intersect(warped[border[i]], warped[border[i + 1]], warped[border[j]],
                             warped[border[(j + 1) % border.size()]]))
        return false;
    }
  }
  return true;
}

bool WarpGrid::sampleCell(int x, int y, const UV& p, UV& uv) const
{
  const UV q[] = { warped[index(x, y)], warped[index(x + 1, y)],
                   warped[index(x + 1, y + 1)], warped[index(x, y + 1)] };
  // Half-open coverage: exclude right/bottom edges so shared edges are
  // sampled only once (important for translucent pixels).
  for (int i = 0; i < 4; ++i) {
    const UV& a = q[i];
    const UV& b = q[(i + 1) % 4];
    // Canonical orientation makes the shared-edge sign identical on both cells.
    const bool reverse = b.x < a.x || (b.x == a.x && b.y < a.y);
    const double side = reverse ? -cross(a - b, p - b) : cross(b - a, p - a);
    if (side < 0 || (side == 0 && (i == 1 || i == 2)))
      return false;
  }

  // Invert p = q0 + a*s + b*t + c*s*t. Eliminating t gives a
  // quadratic in s; for convex cells only one root is in the cell.
  const UV a = q[1] - q[0], b = q[3] - q[0];
  const UV c = (q[2] - q[3]) - a, w = p - q[0];
  const double A = cross(a, c), B = cross(a, b) - cross(w, c), C = -cross(w, b);
  const auto solve = [&](double s) {
    constexpr double epsilon = 1e-8;
    if (!std::isfinite(s) || s < -epsilon || s > 1 + epsilon)
      return false;
    const UV d = b + c * s, e = w - a * s;
    const double t = std::abs(d.x) > std::abs(d.y) ? e.x / d.x : e.y / d.y;
    if (!std::isfinite(t) || t < -epsilon || t > 1 + epsilon)
      return false;
    uv = UV(columns[x] + (columns[x + 1] - columns[x]) * std::clamp(s, 0.0, 1.0),
            rows[y] + (rows[y + 1] - rows[y]) * std::clamp(t, 0.0, 1.0));
    return true;
  };
  if (std::abs(A) < 1e-15)
    return solve(-C / B);
  const double root = std::sqrt(std::max(0.0, B * B - 4 * A * C));
  const double numerator = -0.5 * (B + std::copysign(root, B));
  return solve(numerator / A) || (numerator != 0 && solve(C / numerator));
}

bool WarpGrid::toSource(const gfx::PointF& point, UV& uv) const
{
  UV mapped;
  if (!projection.unproject(point.x, point.y, mapped.x, mapped.y))
    return false;
  for (int y = 0; y + 1 < height(); ++y)
    for (int x = 0; x + 1 < width(); ++x)
      if (sampleCell(x, y, mapped, uv))
        return true;
  return false;
}

} // namespace app::mods
