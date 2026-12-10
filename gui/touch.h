/* MiniSharpNX Studio - scrolling with a finger (the Switch touch screen; the mouse on the PC works the same way).
 * Call touch_scroll() right after ImGui::BeginChild of a scrolling area: a drag that starts in the area moves its
 * content (and cancels the button / list item it started on, so scrolling does not click), and after the finger is
 * lifted the content glides on and slows down. horizontal = the area scrolls sideways (the top bar). */
#ifndef MS_TOUCH_H
#define MS_TOUCH_H

#include "imgui.h"
#include "imgui_internal.h"
#include <cmath>

inline void touch_scroll(bool horizontal = false) {
    ImGuiIO& io = ImGui::GetIO();
    ImGuiStorage* st = ImGui::GetStateStorage();
    ImGuiID idOwn = ImGui::GetID("##touch_own"), idVel = ImGui::GetID("##touch_vel"), idOn = ImGui::GetID("##touch_on");
    /* NoPopupHierarchy: a drop-down list (popup) opened from this window is not its child – a drag in the list
       scrolls only the list, not the window under it */
    bool hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_NoPopupHierarchy |
                                          ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    if (ImGui::IsMouseClicked(0)) { st->SetBool(idOwn, hovered); st->SetBool(idOn, false); st->SetFloat(idVel, 0); }
    float vel = st->GetFloat(idVel, 0);
    float dt = io.DeltaTime > 0 ? io.DeltaTime : 1.0f / 60;
    auto get = [&]() { return horizontal ? ImGui::GetScrollX() : ImGui::GetScrollY(); };
    auto set = [&](float v) { if (horizontal) ImGui::SetScrollX(v); else ImGui::SetScrollY(v); };
    if (io.MouseDown[0] && st->GetBool(idOwn)) {
        float d = horizontal ? io.MouseDelta.x : io.MouseDelta.y;
        /* a scroll only after a clear move along the area's own direction: a finger always wobbles a little while
           tapping, and that must stay a tap (a sideways wobble on the bar, a small one in a list) */
        ImVec2 dd = ImGui::GetMouseDragDelta(0, 0.0f);
        float along = std::fabs(horizontal ? dd.x : dd.y), across = std::fabs(horizontal ? dd.y : dd.x);
        if (!st->GetBool(idOn) && along > 22.0f && along > across) {   /* past the threshold: this is a scroll */
            st->SetBool(idOn, true);
            if (ImGui::IsAnyItemActive()) ImGui::ClearActiveID();
        }
        if (st->GetBool(idOn)) {
            set(get() - d);
            vel = vel * 0.6f + (-d / dt) * 0.4f;
        }
    } else if (vel != 0) {                                            /* gliding after the finger is lifted */
        set(get() + vel * dt);
        vel *= std::exp(-4.0f * dt);
        if (std::fabs(vel) < 30) vel = 0;
        float mx = horizontal ? ImGui::GetScrollMaxX() : ImGui::GetScrollMaxY();
        if (get() <= 0 || get() >= mx) vel = 0;
    }
    if (!io.MouseDown[0]) st->SetBool(idOwn, false);
    st->SetFloat(idVel, vel);
}

/* After touch_scroll() in the same window: true from the moment a drag there became a scroll until (and in) the
   frame the finger is lifted. On the Switch the button under a scrolling finger was pressed too when it was lifted:
   put the area's items between touch_block_begin() and touch_block_end() (disabled then, without fading). */
inline bool touch_scrolling() {
    if (!ImGui::GetStateStorage()->GetBool(ImGui::GetID("##touch_on"))) return false;
    return ImGui::GetIO().MouseDown[0] || ImGui::IsMouseReleased(0);
}
inline void touch_block_begin() {
    bool on = touch_scrolling();
    ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 1.0f);
    ImGui::BeginDisabled(on);
}
inline void touch_block_end() {
    ImGui::EndDisabled();
    ImGui::PopStyleVar();
}

#endif
