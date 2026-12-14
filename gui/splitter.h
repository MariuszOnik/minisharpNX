/* MiniSharpNX Studio - a bar between two columns that the mouse (or a finger) drags to change a column's width.
 * Put it between the EndChild of one column and the BeginChild of the next, instead of ImGui::SameLine(). */
#ifndef MS_SPLITTER_H
#define MS_SPLITTER_H

#include "imgui.h"
#include <algorithm>

/* *w = the column's width; sign +1 = the column left of the bar, -1 = right of it; h = the bar's height.
   The bar is ItemSpacing.x wide, as the gap it replaces. */
inline void ui_splitter(const char* id, float* w, float sign, float h, float minW, float maxW) {
    float bw = ImGui::GetStyle().ItemSpacing.x;
    ImGui::SameLine(0, 0);
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(id, ImVec2(bw, h));
    bool on = ImGui::IsItemHovered() || ImGui::IsItemActive();
    if (on) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    if (ImGui::IsItemActive()) *w += sign * ImGui::GetIO().MouseDelta.x;
    *w = std::max(minW, std::min(*w, std::max(minW, maxW)));
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x + bw / 2 - 1, p.y + 4), ImVec2(p.x + bw / 2 + 1, p.y + h - 4),
                                              on ? IM_COL32(255, 200, 80, 255) : IM_COL32(255, 255, 255, 35));
    ImGui::SameLine(0, 0);
}

#endif
