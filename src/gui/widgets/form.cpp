//
// Created by AbdulMuaz Aqeel on 04/04/2026.
//

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_internal.h"

#include "app/file_dialog.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"
#include "platform/i18n.h"
#include "platform/strings.h"

namespace CoreDeck::Gui {
    namespace {
        ImVec2 ToggleTrackSize() {
            const float scale = GetDpiScale();
            return {36.0F * scale, 20.0F * scale};
        }

        float InlineToggleLabelOffset() {
            return ToggleTrackSize().x + ImGui::GetStyle().ItemSpacing.x;
        }

        bool ToggleItem(const char *id, bool &value, const ImVec2 &size, const bool alignRight) {
            const bool changed = ImGui::InvisibleButton(id, size, ImGuiButtonFlags_EnableNav);
            if (changed) {
                value = !value;
                ImGui::MarkItemEdited(ImGui::GetItemID());
            }
            if (!ImGui::IsItemVisible()) {
                return changed;
            }

            const bool hovered = ImGui::IsItemHovered();
            if (hovered) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
            const bool enabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) == 0;
            const bool on = value && enabled;
            const bool light = IsLightColorScheme();
            const auto &activeFill = light ? Colors::TEXT_PRIMARY : Colors::WHITE;
            const auto &activeKnob = light ? Colors::WHITE : Colors::SHADOW;
            const ImU32 fill = ImGui::GetColorU32(HexColor(on ? activeFill : Colors::SURFACE3));
            const ImU32 border = ImGui::GetColorU32(HexColor(on || hovered ? Colors::TEXT_MUTED : Colors::BORDER_STRONG));
            const ImU32 knob = ImGui::GetColorU32(HexColor(on ? activeKnob : Colors::TEXT_SUBTLE));

            const ImVec2 origin = ImGui::GetItemRectMin();
            const ImVec2 track = ToggleTrackSize();
            const float radius = track.y * 0.5F;
            const ImVec2 start(
                origin.x + (alignRight ? size.x - track.x : 0.0F),
                origin.y + ((size.y - track.y) * 0.5F)
            );
            const ImVec2 end(start.x + track.x, start.y + track.y);
            const ImVec2 center(value ? end.x - radius : start.x + radius, start.y + radius);
            const float scale = GetDpiScale();
            ImDrawList *draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(start, end, fill, radius);
            draw->AddRect(start, end, border, radius, 0, scale);
            draw->AddCircleFilled(center, radius - (3.0F * scale), knob);
            return changed;
        }
    }

    void CopyToBuffer(char *buffer, const std::size_t size, const std::string &value) {
        if (buffer == nullptr || size == 0) {
            return;
        }
        std::strncpy(buffer, value.c_str(), size - 1);
        buffer[size - 1] = '\0';
    }

    void HoverTooltip(const char *text) {
        if (text == nullptr || text[0] == '\0' || !ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
            return;
        }
        ImGui::SetTooltip("%s", text);
    }

    std::string DirectoryOf(const std::string &path) {
        if (path.empty()) {
            return {};
        }
        return std::filesystem::path(path).parent_path().string();
    }

    std::string FileNameOf(const std::string &path) {
        if (path.empty()) {
            return {};
        }
        const std::string name = std::filesystem::path(path).filename().string();
        return name.empty() ? path : name;
    }

    SecretEdit SecretField(
        const char *id,
        char *buffer,
        const std::size_t size,
        bool &revealed,
        const char *hint,
        const float rowWidth,
        const char *tooltip
    ) {
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        const float buttonSide = ImGui::GetFrameHeight();
        const float avail = rowWidth > 0.0F ? rowWidth : ImGui::GetContentRegionAvail().x;
        const float fieldWidth = std::max(1.0F, avail - buttonSide - spacing);
        ImGuiInputTextFlags flags = ImGuiInputTextFlags_NoUndoRedo;
        if (!revealed) {
            flags |= ImGuiInputTextFlags_Password;
        }
        ImGui::SetNextItemWidth(fieldWidth);
        SecretEdit edit;
        edit.Edited = hint == nullptr
                          ? ImGui::InputText(id, buffer, size, flags)
                          : ImGui::InputTextWithHint(id, hint, buffer, size, flags);
        edit.Submitted = ImGui::IsItemDeactivated() && ImGui::IsKeyDown(ImGuiKey_Enter);
        HoverTooltip(tooltip != nullptr ? tooltip : hint);
        ImGui::SameLine(0.0F, spacing);
        ImGui::PushID(id);
        if (PrimaryButton(revealed ? Icons::EYE_SLASH : Icons::EYE, true, ImVec2(buttonSide, 0.0F))) {
            revealed = !revealed;
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
            ImGui::SetTooltip("%s", revealed ? Platform::Tr("Hide Password") : Platform::Tr("Show Password"));
        }
        ImGui::PopID();
        return edit;
    }

    bool BrowseRow(
        const char *fieldId,
        const std::string &path,
        const char *placeholder,
        const char *browseId,
        const char *browseLabel,
        const float rowWidth,
        const char *tooltip
    ) {
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        const float buttonWidth = std::max(
            Em(12.0F),
            ImGui::CalcTextSize(browseLabel).x + (ImGui::GetStyle().FramePadding.x * 2.0F)
        );
        const float avail = rowWidth > 0.0F ? rowWidth : ImGui::GetContentRegionAvail().x;
        const float fieldWidth = std::max(1.0F, avail - buttonWidth - spacing);
        std::vector<char> buffer(std::max<std::size_t>(path.size() + 1, 1));
        std::ranges::copy(path, buffer.begin());
        ImGui::SetNextItemWidth(fieldWidth);
        ImGui::InputTextWithHint(fieldId, placeholder, buffer.data(), buffer.size(), ImGuiInputTextFlags_ReadOnly);
        HoverTooltip(tooltip);
        ImGui::SameLine();
        const std::string button = Platform::StrConcat(browseLabel, "##", browseId);
        return PrimaryButton(button.c_str(), true, ImVec2(buttonWidth, 0.0F));
    }

    float ActionWidth(const char *label) {
        const char *text = label != nullptr ? label : "";
        return ImGui::CalcTextSize(text).x +
               (ImGui::GetStyle().FramePadding.x * 2.0F) +
               (24.0F * GetDpiScale());
    }

    float BusyActionWidth(const char *idleLabel, const char *busyLabel) {
        const ImGuiStyle &style = ImGui::GetStyle();
        const float textPad = style.FramePadding.x * 2.0F;
        const float idleW = ImGui::CalcTextSize(idleLabel).x + textPad;
        const float busyW = ImGui::GetTextLineHeight() + style.ItemInnerSpacing.x + ImGui::CalcTextSize(busyLabel).x + textPad;
        return std::max(idleW, busyW) + Em(2.0F);
    }

    bool BusyButton(
        const char *id,
        const char *idleLabel,
        const char *busyLabel,
        const bool busy,
        const bool enabled,
        const float width
    ) {
        const std::string label = Platform::StrConcat(busy ? busyLabel : idleLabel, id);
        if (busy) {
            PrimaryButton(label.c_str(), true, ImVec2(width, 0.0F), true);
            return false;
        }
        return PrimaryButton(label.c_str(), enabled, ImVec2(width, 0.0F));
    }

    namespace {
        struct ComboStyle {
            StyleVar Vars;

            ComboStyle() {
                const float s = GetDpiScale();
                Vars.Push(ImGuiStyleVar_PopupRounding, 6.0F * s);
                Vars.Push(ImGuiStyleVar_WindowPadding, ImVec2(14.0F * s, 12.0F * s));
                Vars.Push(ImGuiStyleVar_FramePadding, ImVec2(14.0F * s, 8.0F * s));
                Vars.Push(ImGuiStyleVar_ItemSpacing, ImVec2(16.0F * s, 12.0F * s));
            }
        };

        bool RoundedSelectable(const char *label, const bool isSelected, const ImGuiSelectableFlags flags = 0, const ImVec2 &size = ImVec2(0, 0)) {
            ImDrawList *drawList = ImGui::GetWindowDrawList();
            drawList->ChannelsSplit(2);
            drawList->ChannelsSetCurrent(1);

            StyleColor sc;
            const auto transparent = HexColor(Colors::SHADOW, 0.0F);
            sc.Push(ImGuiCol_Header, transparent);
            sc.Push(ImGuiCol_HeaderHovered, transparent);
            sc.Push(ImGuiCol_HeaderActive, transparent);

            const bool pressed = ImGui::Selectable(label, isSelected, flags, size);

            drawList->ChannelsSetCurrent(0);
            const bool hovered = ImGui::IsItemHovered();
            if (hovered || isSelected) {
                const ImVec2 pMin = ImGui::GetItemRectMin();
                const ImVec2 pMax = ImGui::GetItemRectMax();
                const ImVec4 fill = ImGui::IsItemActive() ? HexColor(Colors::SURFACE4) : HexColor(Colors::SURFACE3);
                drawList->AddRectFilled(pMin, pMax, ImGui::GetColorU32(fill), 4.0F * GetDpiScale());
            }
            drawList->ChannelsMerge();
            return pressed;
        }

        float DotRadius() {
            return std::max(4.0F * GetDpiScale(), ImGui::GetTextLineHeight() * 0.22F);
        }

        float DotSlotWidth() {
            return (DotRadius() * 2.0F) + ImGui::GetStyle().ItemInnerSpacing.x;
        }

        std::string DotPad(const char *label, const float slot) {
            std::string text;
            while (ImGui::CalcTextSize(text.c_str()).x < slot) {
                text.push_back(' ');
            }
            if (label != nullptr) {
                text += label;
            }
            return text;
        }

        void PaintDot(ImDrawList *draw, const ImVec2 &center, const ImVec4 &color) {
            draw->AddCircleFilled(center, DotRadius(), ImGui::GetColorU32(color));
        }
    }

    float ComboDotRadius() {
        return DotRadius();
    }

    float ComboDotSlot() {
        return DotSlotWidth();
    }

    bool RoundedCombo(
        const char *id,
        const char *preview,
        const char *const *labels,
        const int count,
        int &selected,
        const float width,
        const char *tooltip,
        const ImVec4 *previewDot,
        const ImVec4 *itemDots
    ) {
        const bool dotted = previewDot != nullptr || itemDots != nullptr;
        const float slot = dotted ? DotSlotWidth() : 0.0F;
        const float comboWidth = dotted && width > 0.0F ? width + slot : width;
        ImGui::SetNextItemWidth(comboWidth);
        bool changed = false;
        {
            const ComboStyle cs;
            const float radius = dotted ? DotRadius() : 0.0F;
            const ImVec2 comboPos = ImGui::GetCursorScreenPos();
            ImDrawList *draw = ImGui::GetWindowDrawList();
            const std::string shownPreview = previewDot != nullptr ? DotPad(preview, slot) : std::string(preview != nullptr ? preview : "");
            const ImGuiID previousItem = ImGui::GetItemID();
            const bool open = ImGui::BeginCombo(id, shownPreview.c_str());
            if (previewDot != nullptr && (open || ImGui::GetItemID() != previousItem)) {
                const float centerY = comboPos.y + (ImGui::GetFrameHeight() * 0.5F);
                PaintDot(
                    draw,
                    ImVec2(comboPos.x + ImGui::GetStyle().FramePadding.x + radius, centerY),
                    *previewDot
                );
            }
            if (open) {
                ImDrawList *draw = ImGui::GetWindowDrawList();
                for (int index = 0; index < count; ++index) {
                    const char *label = labels != nullptr && labels[index] != nullptr ? labels[index] : "";
                    const std::string shown = itemDots != nullptr ? DotPad(label, slot) : std::string(label);
                    ImGui::PushID(index);
                    const bool isSelected = index == selected;
                    if (RoundedSelectable(itemDots != nullptr ? shown.c_str() : label, isSelected)) {
                        selected = index;
                        changed = true;
                    }
                    if (itemDots != nullptr) {
                        const ImVec2 itemMin = ImGui::GetItemRectMin();
                        const ImVec2 itemMax = ImGui::GetItemRectMax();
                        const float textX = itemMin.x + (ImGui::GetStyle().ItemSpacing.x * 0.5F);
                        PaintDot(draw, ImVec2(textX + radius, (itemMin.y + itemMax.y) * 0.5F), itemDots[index]);
                    }
                    if (isSelected) {
                        ImGui::SetItemDefaultFocus();
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
        }
        HoverTooltip(tooltip);
        return changed;
    }

    float ComboWidth(const char *const *labels, const int count, const float minimum, const float maximum) {
        const ImGuiStyle &style = ImGui::GetStyle();
        float width = minimum;
        for (int index = 0; index < count; ++index) {
            const char *label = labels != nullptr && labels[index] != nullptr ? labels[index] : "";
            const float item = ImGui::CalcTextSize(label).x + ImGui::GetFrameHeight() + (style.FramePadding.x * 4.0F);
            width = std::max(width, item);
        }
        return std::clamp(width, minimum, std::max(minimum, maximum));
    }

    void DisabledCombo(const char *id, const char *label, const float width) {
        int selected = 0;
        ImGui::BeginDisabled();
        RoundedCombo(id, label, &label, 1, selected, width);
        ImGui::EndDisabled();
    }

    void SearchField(const char *id, const char *hint, char *buffer, const std::size_t bufferSize, const float width) {
        ImGui::SetNextItemWidth(width);
        const std::string searchHint = IconWithLabel(Icons::SEARCH, hint);
        ImGui::InputTextWithHint(id, searchHint.c_str(), buffer, bufferSize);
        HoverTooltip(hint);
    }

    std::string PathPicker(
        const char *id,
        const char *label,
        const char *hint,
        const char *dialogTitle,
        char *buffer,
        const std::size_t bufferSize,
        const float fieldWidth
    ) {
        const char *browseText = Platform::Tr("Browse...");
        const std::string browseLabel = Platform::StrConcat(browseText, "##", id);
        const float browseWidth = std::max(
            Em(11.0F),
            ImGui::CalcTextSize(browseText).x + (ImGui::GetStyle().FramePadding.x * 2.0F)
        );
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        ImGui::Text("%s", label);
        const float totalWidth = fieldWidth > 0.0F ? fieldWidth : ImGui::GetContentRegionAvail().x;
        ImGui::SetNextItemWidth(std::max(1.0F, totalWidth - browseWidth - spacing));
        ImGui::InputTextWithHint(id, hint, buffer, bufferSize);
        ImGui::SameLine();
        const bool interactive = (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) == 0;
        if (PrimaryButton(browseLabel.c_str(), interactive, ImVec2(browseWidth, 0)) && interactive) {
            if (const auto picked = App::FileDialog::PickDirectory(dialogTitle != nullptr ? dialogTitle : "", buffer)) {
                CopyToBuffer(buffer, bufferSize, *picked);
                ImGuiContext &context = *ImGui::GetCurrentContext();
                if (context.InputTextState.ID != 0) {
                    context.InputTextState.WantReloadUserBuf = true;
                }
                context.InputTextDeactivatedState.ID = 0;
            }
        }
        return buffer;
    }

    float SubtitledLabel(const char *title, const char *subtitle, const float width, const float subtitleAlpha) {
        const float gap = ImGui::GetStyle().ItemSpacing.x;
        const float wrapX = ImGui::GetCursorPosX() + std::max(1.0F, width - gap);

        ImGui::BeginGroup();
        ImGui::PushTextWrapPos(wrapX);
        {
            StyleVar sv;
            sv.Push(ImGuiStyleVar_ItemSpacing, ImVec2(gap, 4.0F * GetDpiScale()));
            StyleColor sc;
            sc.Push(ImGuiCol_Text, HexColor(Colors::TEXT_PRIMARY));
            ImGui::TextUnformatted(title);
            sc.Push(ImGuiCol_Text, HexColor(Colors::TEXT_SUBTLE, subtitleAlpha));
            ImGui::TextUnformatted(subtitle);
        }
        ImGui::PopTextWrapPos();
        ImGui::EndGroup();
        return ImGui::GetItemRectSize().y;
    }

    bool SubtitledToggle(const char *id, bool &value, const char *title, const char *subtitle, const float subtitleAlpha) {
        if (ImGui::GetCurrentWindow()->SkipItems) {
            return false;
        }

        const ImVec2 origin = ImGui::GetCursorScreenPos();
        const ImVec2 track = ToggleTrackSize();
        const float width = std::max(track.x, ImGui::GetContentRegionAvail().x);
        const float labelHeight = SubtitledLabel(title, subtitle, width - track.x, subtitleAlpha);

        ImGui::SameLine();
        ImGui::SetCursorScreenPos(origin);
        return ToggleItem(id, value, ImVec2(width, std::max(labelHeight, track.y)), true);
    }

    float InlineToggleWidth(const char *title) {
        return InlineToggleLabelOffset() + ImGui::CalcTextSize(title).x;
    }

    bool InlineToggle(const char *id, bool &value, const char *title, const char *tooltip) {
        if (ImGui::GetCurrentWindow()->SkipItems) {
            return false;
        }

        const float labelOffset = InlineToggleLabelOffset();
        const ImVec2 labelSize = ImGui::CalcTextSize(title);
        const float labelWidth = std::min(labelSize.x, std::max(1.0F, ImGui::GetContentRegionAvail().x - labelOffset));
        const ImVec2 size(labelOffset + labelWidth, std::max(ToggleTrackSize().y, labelSize.y));
        const bool changed = ToggleItem(id, value, size, false);
        if (ImGui::IsItemVisible()) {
            const ImVec2 origin = ImGui::GetItemRectMin();
            const ImVec2 textPos(origin.x + labelOffset, origin.y + ((size.y - labelSize.y) * 0.5F));
            const ImVec2 end = ImGui::GetItemRectMax();
            ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), textPos, end, end.x, title, nullptr, &labelSize);
        }
        if (tooltip != nullptr && tooltip[0] != '\0') {
            ImGui::SetItemTooltip("%s", tooltip);
        }
        return changed;
    }

    void InlineToggleRow(const std::span<const ToggleRowItem> items) {
        const float avail = std::max(1.0F, ImGui::GetContentRegionAvail().x);
        const float spacing = 2.0F * ImGui::GetStyle().ItemSpacing.x;
        float used = 0.0F;
        for (const ToggleRowItem &item: items) {
            const float itemWidth = InlineToggleWidth(item.Label);
            if (used > 0.0F && used + spacing + itemWidth > avail) {
                used = 0.0F;
            }
            if (used > 0.0F) {
                ImGui::SameLine(0.0F, spacing);
                used += spacing;
            }
            InlineToggle(item.Id, *item.Value, item.Label);
            used += itemWidth;
        }
    }

    bool SubtitledCheckbox(const char *id, bool *value, const char *label, const char *subtitle, const char *tooltip, float boxSize) {
        ImGuiWindow *window = ImGui::GetCurrentWindow();
        if (window->SkipItems) {
            return false;
        }

        const ImGuiStyle &style = ImGui::GetStyle();
        const ImGuiID itemId = window->GetID(id);
        const ImVec2 titleSize = ImGui::CalcTextSize(label, nullptr, true);
        const ImVec2 subSize = subtitle ? ImGui::CalcTextSize(subtitle, nullptr, true) : ImVec2(0, 0);

        const float textBlockH = subtitle ? titleSize.y + style.ItemInnerSpacing.y + subSize.y : titleSize.y;
        const float rowH = ImMax(boxSize, textBlockH);

        const ImVec2 pos = window->DC.CursorPos;
        const float textW = ImMax(titleSize.x, subSize.x);
        const ImVec2 size(boxSize + style.ItemInnerSpacing.x + textW, rowH);
        const ImRect bb(pos, ImVec2(pos.x + size.x, pos.y + size.y));

        ImGui::ItemSize(size, -1.0F);
        if (!ImGui::ItemAdd(bb, itemId)) {
            return false;
        }

        bool hovered = false;
        bool held = false;
        const bool pressed = ImGui::ButtonBehavior(bb, itemId, &hovered, &held);
        if (pressed) {
            *value = !*value;
            ImGui::MarkItemEdited(itemId);
        }

        const ImVec2 boxMin(pos.x, pos.y + ((rowH - boxSize) * 0.5F));
        const ImVec2 boxMax(boxMin.x + boxSize, boxMin.y + boxSize);
        ImU32 bg = 0;
        if (held && hovered) {
            bg = ImGui::GetColorU32(ImGuiCol_FrameBgActive);
        } else if (hovered) {
            bg = ImGui::GetColorU32(ImGuiCol_FrameBgHovered);
        } else {
            bg = ImGui::GetColorU32(ImGuiCol_FrameBg);
        }
        window->DrawList->AddRectFilled(boxMin, boxMax, bg, style.FrameRounding);
        if (style.FrameBorderSize > 0.0F) {
            window->DrawList->AddRect(
                boxMin,
                boxMax,
                ImGui::GetColorU32(ImGuiCol_Border),
                style.FrameRounding,
                0,
                style.FrameBorderSize
            );
        }
        if (*value) {
            const float pad = ImMax(1.0F, ImFloor(boxSize / 6.0F));
            ImGui::RenderCheckMark(
                window->DrawList,
                ImVec2(boxMin.x + pad, boxMin.y + pad),
                ImGui::GetColorU32(ImGuiCol_CheckMark),
                boxSize - (pad * 2.0F)
            );
        }

        const float textX = boxMax.x + style.ItemInnerSpacing.x;
        if (subtitle) {
            const float textY = pos.y + ((rowH - textBlockH) * 0.5F);
            window->DrawList->AddText(
                ImVec2(textX, textY),
                ImGui::GetColorU32(ImGuiCol_Text),
                label
            );
            window->DrawList->AddText(
                ImVec2(textX, textY + titleSize.y + style.ItemInnerSpacing.y),
                ImGui::GetColorU32(ImGuiCol_TextDisabled),
                subtitle
            );
        } else {
            const float textY = pos.y + ((rowH - titleSize.y) * 0.5F);
            window->DrawList->AddText(
                ImVec2(textX, textY),
                ImGui::GetColorU32(ImGuiCol_Text),
                label
            );
        }

        if (tooltip && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
            ImGui::SetTooltip("%s", tooltip);
        }

        return pressed;
    }
}
