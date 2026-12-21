// Aseprite - private fork modification
// Distributed under the terms of the End-User License Agreement for Aseprite.

#include "app/app.h"
#include "app/commands/command.h"
#include "app/context_access.h"
#include "app/tools/tool_box.h"
#include "app/ui/editor/editor.h"
#include "app/ui/toolbar.h"

namespace app {

class FreeTransformCommand : public Command {
public:
  FreeTransformCommand() : Command(CommandId::FreeTransform()) {}

protected:
  bool onEnabled(Context* ctx) override
  {
    return ctx->isUIAvailable() &&
           ctx->checkFlags(ContextFlags::ActiveDocumentIsWritable |
                           ContextFlags::ActiveLayerIsImage |
                           ContextFlags::ActiveLayerIsEditable |
                           ContextFlags::ActiveLayerIsVisible |
                           ContextFlags::HasVisibleMask |
                           ContextFlags::HasActiveCel) &&
           !ctx->checkFlags(ContextFlags::ActiveLayerIsReference) &&
           !ctx->checkFlags(ContextFlags::ActiveLayerIsTilemap);
  }

  void onExecute(Context*) override
  {
    if (auto editor = Editor::activeEditor()) {
      if (!editor->isMovingPixels()) {
        if (auto tool = App::instance()->toolBox()->getToolById(
              tools::WellKnownTools::RectangularMarquee))
          ToolBar::instance()->selectTool(tool);
        editor->startSelectionTransformation(gfx::Point(0, 0), 0.0);
      }
      editor->enableFreeTransform();
    }
  }
};

Command* CommandFactory::createFreeTransformCommand()
{
  return new FreeTransformCommand;
}

} // namespace app
