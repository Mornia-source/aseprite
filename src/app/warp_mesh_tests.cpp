// Aseprite - private fork modification
// Distributed under the terms of the End-User License Agreement for Aseprite.

#include <gtest/gtest.h>

#ifdef ENABLE_MODS
  #include "app/mods/ui/warp_mesh.h"
  #include "app/transformation.h"
  #include "doc/image.h"

  #include <memory>

using namespace app;
using namespace app::mods;
using namespace doc;

namespace {
const Quad quad{ gfx::PointF(0, 0), gfx::PointF(16, 0),
                 gfx::PointF(14, 12), gfx::PointF(2, 12) };
}

TEST(WarpMesh, SplitAddsFourEdgeAnchors)
{
  Transformation t(gfx::RectF(0, 0, 16, 12), 1.0f);
  t.enableFreeTransform();
  ASSERT_TRUE(t.addWarpSplit(gfx::PointF(5, 8)));
  const auto g = t.warpGrid();
  ASSERT_EQ(g.anchors.size(), 8u);
  EXPECT_EQ(g.canvas[g.anchors[4]], gfx::PointF(5, 0));
  EXPECT_EQ(g.canvas[g.anchors[5]], gfx::PointF(5, 12));
  EXPECT_EQ(g.canvas[g.anchors[6]], gfx::PointF(0, 8));
  EXPECT_EQ(g.canvas[g.anchors[7]], gfx::PointF(16, 8));
  EXPECT_FALSE(t.warped());
  EXPECT_FALSE(t.addWarpSplit(gfx::PointF(5, 8)));
  EXPECT_FALSE(t.addWarpSplit(gfx::PointF(-1, 8)));
  EXPECT_TRUE(t.addWarpSplit(gfx::PointF(5, 4)));
  EXPECT_EQ(t.warpGrid().anchors.size(), 10u);
}

TEST(WarpMesh, OutwardDragExpandsBoundsAndRejectsAFold)
{
  Transformation t(gfx::RectF(0, 0, 16, 12), 1.0f);
  t.enableFreeTransform();
  ASSERT_TRUE(t.addWarpSplit(gfx::PointF(8, 6)));
  ASSERT_TRUE(t.moveWarpAnchor(4, gfx::PointF(0, -4)));
  EXPECT_EQ(t.warpGrid().canvas[t.warpGrid().anchors[4]], gfx::PointF(8, -4));
  EXPECT_EQ(t.transformedBounds().y, -4.0f);
  EXPECT_FALSE(t.moveWarpAnchor(4, gfx::PointF(0, 20)));
  EXPECT_EQ(t.transformedBounds().y, -4.0f);
}

TEST(WarpMesh, AddingASplitPreservesExistingPerspectiveAndDeformation)
{
  WarpMesh mesh;
  ASSERT_TRUE(mesh.split(UV(0.45, 0.35)));
  ASSERT_TRUE(mesh.moveAnchor(mesh.grid(quad), 4, gfx::PointF(0, -4)));
  const auto before = mesh.grid(quad);
  ASSERT_TRUE(before.valid());
  ASSERT_TRUE(mesh.split(UV(0.20, 0.75)));
  const auto after = mesh.grid(quad);
  ASSERT_TRUE(after.valid());
  for (int y = -4; y < 12; ++y) {
    for (int x = 0; x < 16; ++x) {
      const gfx::PointF p(x + 0.5, y + 0.5);
      UV a, b;
      const bool hit = before.toSource(p, a);
      ASSERT_EQ(hit, after.toSource(p, b));
      if (hit) {
        EXPECT_NEAR(a.x, b.x, 1e-10);
        EXPECT_NEAR(a.y, b.y, 1e-10);
      }
    }
  }
}

TEST(WarpMesh, SharedEdgesDoNotDoubleBlendAndMaskStillApplies)
{
  const Quad rect{ gfx::PointF(0, 0), gfx::PointF(9, 0),
                   gfx::PointF(9, 9), gfx::PointF(0, 9) };
  WarpMesh mesh;
  ASSERT_TRUE(mesh.split(UV(0.5, 0.5))); // Both grid lines pass through pixel centers.
  const auto grid = mesh.grid(rect);
  ASSERT_TRUE(grid.valid());
  std::unique_ptr<Image> src(Image::create(IMAGE_RGB, 9, 9));
  std::unique_ptr<Image> dst(Image::create(IMAGE_RGB, 9, 9));
  std::unique_ptr<Image> mask(Image::create(IMAGE_BITMAP, 9, 9));
  const auto color = rgba(80, 90, 100, 128);
  src->clear(color);
  dst->clear(0);
  mask->clear(1);
  mask->putPixel(2, 4, 0);
  draw_free_transform_mesh(dst.get(), src.get(), mask.get(), grid);
  EXPECT_EQ(dst->getPixel(2, 4), 0u);
  for (int y = 0; y < 9; ++y)
    for (int x = 0; x < 9; ++x)
      if (x != 2 || y != 4)
        EXPECT_EQ(dst->getPixel(x, y), color);
}
#endif

int app_main(int argc, char* argv[])
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
