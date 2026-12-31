"""Check the real HUD layout editor's reset and Escape against an unsaved draft."""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = r"""
#include "HudLayout.h"
#include <cassert>
#include <iostream>

using namespace peek;
using menu::HudLayout;
static Pointer center(menu::Rect r){return {r.x+r.w/2,r.y+r.h/2};}

static void checkPlacement(Layout const& l,Layout const& expected){
    assert(l.x==expected.x && l.y==expected.y && l.scale==expected.scale);
    assert(l.pivotX==expected.pivotX && l.pivotY==expected.pivotY);
    assert(l.dx==expected.dx && l.dy==expected.dy);
}

static void checkDraft(Layout const& l,Layout const& expected){
    assert(l.enabled==expected.enabled && l.showHeader==expected.showHeader && l.opacity==expected.opacity);
    assert(l.showProgress==expected.showProgress && l.adaptiveColors==expected.adaptiveColors);
    assert(l.pinKey==expected.pinKey && l.villageKey==expected.villageKey && l.actions==expected.actions);
    assert(l.focus==expected.focus && l.village==expected.village && l.villageLine==expected.villageLine);
    assert(l.appearance==expected.appearance && l.language==expected.language && l.tools==expected.tools);
    assert(l.cameraSeparate==expected.cameraSeparate && l.cameraX==expected.cameraX && l.cameraScale==expected.cameraScale);
    assert(l.filters.disabled==expected.filters.disabled && l.favorites==expected.favorites);
    assert(l.background==expected.background && l.backgrounds==expected.backgrounds);
}

int main(){
    Layout draft;
    draft.x=.35f;draft.y=.62f;draft.scale=.86f;
    draft.pivotX=.28f;draft.pivotY=.73f;draft.dx=12;draft.dy=8;
    draft.enabled=draft.showHeader=draft.showProgress=draft.adaptiveColors=false;
    draft.opacity=.58f;draft.pinKey=9;draft.villageKey='U';draft.actions.villagers[0]='V';
    draft.focus.aim=true;draft.village.bounds=true;draft.village.style=2;draft.villageLine=false;
    draft.appearance.theme=2;draft.appearance.font=115;draft.language=loc::Lang::English;
    draft.tools.flags=0;draft.cameraSeparate=true;draft.cameraX=.7f;draft.cameraScale=.44f;
    draft.filters.disabled.flip(0);draft.favorites.set(2);draft.background=12345;draft.backgrounds[4]=123456;
    HudLayout editor;editor.w=720;editor.h=450;editor.selected=true;
    auto reset=draft;
    assert(editor.press(reset,center(editor.parts(reset).reset)));
    assert(editor.selected && editor.dirty && !editor.moving());
    checkPlacement(reset,Layout{});
    checkDraft(reset,draft);
    editor.dirty=false; // simulate successful placement-only save
    assert(editor.key(reset,27,false) && !editor.selected && !editor.dirty);
    checkPlacement(reset,Layout{});
    checkDraft(reset,draft);
    for(bool resize:{false,true}){
        editor.selected=true;
        auto l=draft;
        auto pieces=editor.parts(l);
        auto at=center(resize?pieces.handle:pieces.box);
        assert(editor.press(l,at) && editor.grab==(resize?HudLayout::Resize:HudLayout::Move));
        Pointer end{at.x+42,at.y+25};
        editor.follow(l,end,false);
        assert(editor.changed && (resize?l.scale!=draft.scale:l.x!=draft.x));
        // An unrelated update after press must not be undone by Escape.
        l.pinKey='H';l.village.iron=true;l.appearance.font=95;
        auto expected=l;
        assert(editor.key(l,27,false) && editor.selected && !editor.moving());
        editor.release(l,end,false);
        assert(!editor.dirty && !editor.changed);
        checkPlacement(l,draft);
        checkDraft(l,expected);
    }
    std::cout<<"PASS: HUD reset, move/resize cancellation and late release preserve non-layout draft values\n";
}
"""


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(ROOT))
    import build

    build.toolchain()
    with tempfile.TemporaryDirectory(prefix="peek_hud_layout_") as temp:
        src = Path(temp) / "hud_layout.cpp"
        src.write_text(SOURCE, encoding="utf8")
        subprocess.run(["clang-cl.exe", "/nologo", "/std:c++20", "/EHsc", "/MD", "/utf-8",
                        f"/I{ROOT / 'src'}", src], cwd=temp, check=True)
        subprocess.run([src.with_suffix(".exe")], cwd=temp, check=True)
