// Aseprite
// Copyright (C) 2020-2025  Igara Studio S.A.
// Copyright (C) 2001-2017  David Capello
//
// This program is distributed under the terms of
// the End-User License Agreement for Aseprite.

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif

#include "app/ui/editor/transform_handles.h"

#include "app/pref/preferences.h"
#include "app/ui/editor/editor.h"
#include "app/ui/skin/skin_theme.h"
#include "base/pi.h"
#include "gfx/color.h"
#include "os/surface.h"

#include <algorithm>

namespace app {

using namespace app::skin;
using namespace ui;

static const int HANDLES = 8;

static struct HandlesInfo {
  // These indices are used to calculate the position of each handle.
  //
  //   handle.x = (corners[i1].x + corners[i2].x) / 2
  //   handle.y = (corners[i1].y + corners[i2].y) / 2
  //
  // Corners reference (i1, i2):
  //
  //   0,0  0,1  1,1
  //   0,3       1,2
  //   3,3  3,2  2,2
  //
  int i1, i2;
  // The angle bias of this specific handle.
  double angle;
  // The exact handle type ([0] for scaling, [1] for rotating).
  HandleType handle[2];
} handles_info[HANDLES] = {
  { 1, 2, (PI * 0.0 / 180.0),   { ScaleEHandle, SkewEHandle }     },
  { 1, 1, (PI * 45.0 / 180.0),  { ScaleNEHandle, RotateNEHandle } },
  { 0, 1, (PI * 90.0 / 180.0),  { ScaleNHandle, SkewNHandle }     },
  { 0, 0, (PI * 135.0 / 180.0), { ScaleNWHandle, RotateNWHandle } },
  { 0, 3, (PI * 180.0 / 180.0), { ScaleWHandle, SkewWHandle }     },
  { 3, 3, (PI * 225.0 / 180.0), { ScaleSWHandle, RotateSWHandle } },
  { 3, 2, (PI * 270.0 / 180.0), { ScaleSHandle, SkewSHandle }     },
  { 2, 2, (PI * 315.0 / 180.0), { ScaleSEHandle, RotateSEHandle } },
};

HandleType TransformHandles::getHandleAtPoint(Editor* editor,
                                              const gfx::Point& pt,
                                              const Transformation& transform,
                                              int* warpAnchor)
{
  auto theme = SkinTheme::get(editor);
  os::Surface* gfx = theme->parts.transformationHandle()->bitmap(0);
  double angle = transform.angle();

  auto corners = transform.transformedCorners();

  std::vector<gfx::Point> screenPoints;
  getScreenPoints(editor, corners, screenPoints);

#ifdef ENABLE_MODS
  if (transform.freeTransform()) {
    // Pick the closest anchor when handles overlap at low zoom.
    const auto grid = transform.warpGrid();
    const gfx::PointF tile(editor->mainTilePosition());
    HandleType result = NoHandle;
    int best = (gfx->width() + 1) * (gfx->width() + 1);
    for (int i = 0; i < int(grid.anchors.size()); ++i) {
      const auto delta = pt - gfx::Point(editor->editorToScreenF(grid.canvas[grid.anchors[i]] + tile));
      if (std::abs(delta.x) > gfx->width() || std::abs(delta.y) > gfx->width())
        continue;
      const int dist = delta.x * delta.x + delta.y * delta.y;
      if (dist < best) {
        best = dist;
        if (warpAnchor)
          *warpAnchor = i;
        result = (i < 4 ? HandleType(FreeTransformNWHandle + i) : FreeTransformAnchorHandle);
      }
    }
    return result;
  }
#endif
  int handle_rs[2] = { gfx->width() * 2, gfx->width() * 3 };
  for (int i = 0; i < 2; ++i) {
    int handle_r = handle_rs[i];
    for (size_t c = 0; c < HANDLES; ++c) {
      if (inHandle(pt,
                   (screenPoints[handles_info[c].i1].x + screenPoints[handles_info[c].i2].x) / 2,
                   (screenPoints[handles_info[c].i1].y + screenPoints[handles_info[c].i2].y) / 2,
                   handle_r,
                   handle_r,
                   angle + handles_info[c].angle)) {
        return handles_info[c].handle[i];
      }
    }
  }

  // Check if the cursor is in the pivot
  if (visiblePivot(angle) && getPivotHandleBounds(editor, transform, corners).contains(pt))
    return PivotHandle;

  return NoHandle;
}

void TransformHandles::drawHandles(Editor* editor, ui::Graphics* g, const Transformation& transform)
{
  double angle = transform.angle();

  auto corners = transform.transformedCorners();

  std::vector<gfx::Point> screenPoints;
  getScreenPoints(editor, corners, screenPoints);

  const gfx::Point origin = editor->bounds().origin();

#ifdef ENABLE_MODS
  if (transform.freeTransform()) {
    auto part = SkinTheme::get(editor)->parts.transformationHandle()->bitmap(0);
    const auto color = gfx::rgba(65, 153, 242);
    const auto grid = transform.warpGrid();
    const gfx::PointF tile(editor->mainTilePosition());
    screenPoints.clear();
    for (const auto& p : grid.canvas)
      screenPoints.emplace_back(editor->editorToScreenF(p + tile) - origin);
    for (int y = 0; y < grid.height(); ++y) {
      for (int x = 0; x < grid.width(); ++x) {
        const auto& p = screenPoints[grid.index(x, y)];
        if (x + 1 < grid.width())
          g->drawLine(color, p, screenPoints[grid.index(x + 1, y)]);
        if (y + 1 < grid.height())
          g->drawLine(color, p, screenPoints[grid.index(x, y + 1)]);
      }
    }
    for (const int index : grid.anchors) {
      const auto& pt = screenPoints[index];
      g->drawRgbaSurface(part, pt.x - part->width() / 2, pt.y - part->height() / 2);
    }
    return;
  }
#endif

#if 0 // Uncomment this if you want to see the bounds in red (only for debugging purposes)
  {   // Bounds
    gfx::Point
      a(transform.bounds().origin()),
      b(transform.bounds().point2());
    a = editor->editorToScreen(a) - origin;
    b = editor->editorToScreen(b) - origin;
    g->drawRect(gfx::rgba(255, 0, 0), gfx::Rect(a, b));

    a = transform.pivot();
    a = editor->editorToScreen(a) - origin;
    g->drawRect(gfx::rgba(255, 0, 0), gfx::Rect(a.x-2, a.y-2, 5, 5));
  }
  {   // Rotated bounds
    const gfx::Point& a = screenPoints[0] - origin;
    const gfx::Point& b = screenPoints[1] - origin;
    const gfx::Point& c = screenPoints[2] - origin;
    const gfx::Point& d = screenPoints[3] - origin;

    ui::Paint paint;
    paint.style(ui::Paint::Stroke);
    paint.antialias(true);
    paint.color(gfx::rgba(255, 0, 0));

    gfx::Path p;
    p.moveTo(a.x, a.y);
    p.lineTo(b.x, b.y);
    p.lineTo(c.x, c.y);
    p.lineTo(d.x, d.y);
    p.close();

    g->drawPath(p, paint);
  }
  // Mouse active areas
  {
    auto theme = SkinTheme::get(editor);
    auto gfx = theme->parts.transformationHandle()->bitmap(0);

    int handle_rs[2] = { gfx->width()*2, gfx->width()*3 };
    for (int i=0; i<2; ++i) {
      int handle_r = handle_rs[i];
      for (size_t c=0; c<HANDLES; ++c) {
        int x = (screenPoints[handles_info[c].i1].x+screenPoints[handles_info[c].i2].x)/2 - origin.x;
        int y = (screenPoints[handles_info[c].i1].y+screenPoints[handles_info[c].i2].y)/2 - origin.y;
        adjustHandle(x, y, handle_r, handle_r, angle + handles_info[c].angle);
        g->drawRect(
          gfx::rgba(255, 0, 0),
          gfx::Rect(x, y, handle_r, handle_r));
      }
    }
  }
#endif

  // Draw corner handle
  for (size_t c = 0; c < HANDLES; ++c) {
    drawHandle(
      editor,
      g,
      (screenPoints[handles_info[c].i1].x + screenPoints[handles_info[c].i2].x) / 2 - origin.x,
      (screenPoints[handles_info[c].i1].y + screenPoints[handles_info[c].i2].y) / 2 - origin.y,
      angle + handles_info[c].angle);
  }

  // Draw the pivot
  if (visiblePivot(angle)) {
    gfx::Rect pivotBounds = getPivotHandleBounds(editor, transform, corners);
    auto theme = SkinTheme::get(editor);
    os::Surface* part = theme->parts.pivotHandle()->bitmap(0);

    g->drawRgbaSurface(part, pivotBounds.x - origin.x, pivotBounds.y - origin.y);
  }
}

void TransformHandles::invalidateHandles(Editor* editor, const Transformation& transform)
{
  auto theme = SkinTheme::get(editor);
  double angle = transform.angle();

  auto corners = transform.transformedCorners();

  std::vector<gfx::Point> screenPoints;
  getScreenPoints(editor, corners, screenPoints);

#ifdef ENABLE_MODS
  if (transform.freeTransform()) {
    auto part = theme->parts.transformationHandle()->bitmap(0);
    const auto grid = transform.warpGrid();
    const gfx::PointF tile(editor->mainTilePosition());
    gfx::Rect outline;
    for (const auto& node : grid.canvas) {
      const gfx::Point p(editor->editorToScreenF(node + tile));
      outline |= gfx::Rect(p.x - part->width() / 2, p.y - part->height() / 2,
                           part->width(), part->height());
    }
    editor->invalidateRect(outline);
    return;
  }
#endif

  // Invalidate each corner handle.
  for (size_t c = 0; c < HANDLES; ++c) {
    os::Surface* part = theme->parts.transformationHandle()->bitmap(0);
    int u = (screenPoints[handles_info[c].i1].x + screenPoints[handles_info[c].i2].x) / 2;
    int v = (screenPoints[handles_info[c].i1].y + screenPoints[handles_info[c].i2].y) / 2;

    adjustHandle(u, v, part->width(), part->height(), angle + handles_info[c].angle);

    editor->invalidateRect(gfx::Rect(u, v, part->width(), part->height()));
  }

  // Invalidate area where the pivot is.
  if (visiblePivot(angle)) {
    gfx::Rect pivotBounds = getPivotHandleBounds(editor, transform, corners);
    os::Surface* part = theme->parts.pivotHandle()->bitmap(0);

    editor->invalidateRect(gfx::Rect(pivotBounds.x, pivotBounds.y, part->width(), part->height()));
  }
}

gfx::Rect TransformHandles::getPivotHandleBounds(Editor* editor,
                                                 const Transformation& transform,
                                                 const Transformation::Corners& corners)
{
  auto theme = SkinTheme::get(editor);
  gfx::Size partSize = theme->parts.pivotHandle()->size();
  gfx::Point pivotPos = gfx::Point(transform.pivot()) + editor->mainTilePosition();
  gfx::Point screenPivotPos = editor->editorToScreen(pivotPos);

  screenPivotPos.x += editor->projection().applyX(1) / 2;
  screenPivotPos.y += editor->projection().applyY(1) / 2;

  return gfx::Rect(screenPivotPos.x - partSize.w / 2,
                   screenPivotPos.y - partSize.h / 2,
                   partSize.w,
                   partSize.h);
}

bool TransformHandles::inHandle(const gfx::Point& pt,
                                int x,
                                int y,
                                int gfx_w,
                                int gfx_h,
                                double angle)
{
  adjustHandle(x, y, gfx_w, gfx_h, angle);

  return (pt.x >= x && pt.x < x + gfx_w && pt.y >= y && pt.y < y + gfx_h);
}

void TransformHandles::drawHandle(Editor* editor, Graphics* g, int x, int y, double angle)
{
  auto theme = SkinTheme::get(editor);
  os::Surface* part = theme->parts.transformationHandle()->bitmap(0);

  adjustHandle(x, y, part->width(), part->height(), angle);

  g->drawRgbaSurface(part, x, y);
}

void TransformHandles::adjustHandle(int& x, int& y, int handle_w, int handle_h, double angle)
{
  angle = base::fmod_radians(angle + PI) + PI;
  const int angleInt = std::clamp<int>(std::floor(8.0 * angle / (2.0 * PI) + 0.5), 0, 8) % 8;

  // Adjust x,y position depending the angle of the handle
  switch (angleInt) {
    case 0: y = y - handle_h / 2; break;

    case 1: y = y - handle_h; break;

    case 2:
      x = x - handle_w / 2;
      y = y - handle_h;
      break;

    case 3:
      x = x - handle_w;
      y = y - handle_h;
      break;

    case 4:
      x = x - handle_w;
      y = y - handle_h / 2;
      break;

    case 5: x = x - handle_w; break;

    case 6: x = x - handle_w / 2; break;

    case 7:
      // x and y are correct
      break;
  }
}

bool TransformHandles::visiblePivot(double angle) const
{
  return (Preferences::instance().selection.pivotVisibility() || angle != 0);
}

void TransformHandles::getScreenPoints(Editor* editor,
                                       const Transformation::Corners& corners,
                                       std::vector<gfx::Point>& screenPoints) const
{
  gfx::Point main = editor->mainTilePosition();

  screenPoints.resize(corners.size());
  for (size_t c = 0; c < corners.size(); ++c)
    screenPoints[c] = editor->editorToScreenF(
      gfx::PointF(corners[c].x + main.x, corners[c].y + main.y));
}

} // namespace app
