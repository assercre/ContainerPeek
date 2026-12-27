#pragma once
#include "LamiumMenu.h"
#include <mc/client/gui/oreui/interface/IView.h>
#include <mc/client/gui/oreui/Scene.h>

namespace peek::menu {
// Let Bedrock set up its own screen, clipping, text and solid-colour batches.
// The dialog is drawn exclusively by the regular BeforeUIRenderEvent.
// The pause launcher is a separate OreUI overlay rendered after that pass.
inline bool hidePauseLauncher(std::string_view url){
    return url=="ui://./hbui/lholo-pause-launcher.html" || url=="/hbui/lholo-pause-launcher.html";
}
LL_TYPE_INSTANCE_HOOK(
    PauseDialogLayer,ll::memory::HookPriority::Normal,OreUI::Scene,&OreUI::Scene::$render,
    void,ScreenContext& screen,FrameRenderObject const& renderFrame
){
    if(Integration::pauseOwner.load(std::memory_order_relaxed)){
        if(auto* view=mView.get().get();view && hidePauseLauncher(view->getUrl()))return;
    }
    origin(screen,renderFrame);
}
} // namespace peek::menu
