//
// Created by AbdulMuaz Aqeel on 28/09/2026.
//

#include "imgui.h"

#include "gui/settings/settings_general_section.h"

#include <algorithm>
#include "gui/settings/settings_dialog.h"
#include "gui/shell/application.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"
#include "platform/i18n.h"

namespace CoreDeck::Gui {
    namespace {
        float SettingLabel(const char *title, const char *subtitle, const float width) {
            const auto &style = ImGui::GetStyle();
            const float wrapX = ImGui::GetCursorPosX() + std::max(1.0F, width - style.ItemSpacing.x);

            ImGui::BeginGroup();
            ImGui::PushTextWrapPos(wrapX);
            ImGui::PushStyleVarY(ImGuiStyleVar_ItemSpacing, 4.0F * GetDpiScale());
            ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_PRIMARY));
            ImGui::TextUnformatted(title);
            ImGui::PopStyleColor();

            ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_SUBTLE));
            ImGui::TextUnformatted(subtitle);
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();
            ImGui::PopTextWrapPos();
            ImGui::EndGroup();
            return ImGui::GetItemRectSize().y;
        }

        bool SettingCombo(
            const char *id,
            const char *title,
            const char *subtitle,
            const char *const *labels,
            const int count,
            int &selectedIndex
        ) {
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            const float availableWidth = ImGui::GetContentRegionAvail().x;
            const float maxWidth = std::max(1.0F, availableWidth * 0.5F);
            const char *preview = labels[selectedIndex];
            const float width = ComboWidth(&preview, 1, 1.0F, maxWidth);
            const float labelHeight = SettingLabel(title, subtitle, availableWidth - width);
            const float offsetY = std::max(0.0F, (labelHeight - ImGui::GetFrameHeight()) * 0.5F);
            ImGui::SameLine();
            ImGui::SetCursorScreenPos(ImVec2(origin.x + availableWidth - width, origin.y + offsetY));
            return RoundedCombo(id, preview, labels, count, selectedIndex, width);
        }

        void SettingToggle(Context &context, const char *id, bool &value, const char *title, const char *subtitle) {
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            const float availableWidth = ImGui::GetContentRegionAvail().x;
            const float scale = GetDpiScale();
            const float width = 36.0F * scale;
            const float height = 20.0F * scale;
            const float labelHeight = SettingLabel(title, subtitle, availableWidth - width);
            const float rowHeight = std::max(labelHeight, height);

            // The label and switch share a single click target.
            ImGui::SameLine();
            ImGui::SetCursorScreenPos(origin);
            if (ImGui::InvisibleButton(id, ImVec2(availableWidth, rowHeight), ImGuiButtonFlags_EnableNav)) {
                value = !value;
                ImGui::MarkItemEdited(ImGui::GetItemID());
                PersistAppConfig(context);
            }

            const bool hovered = ImGui::IsItemHovered();
            if (hovered) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
            const bool enabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) == 0;
            const bool on = value && enabled;
            const ImU32 fill = ImGui::GetColorU32(HexColor(on ? Colors::WHITE : Colors::SURFACE3));
            const ImU32 border = ImGui::GetColorU32(HexColor(on || hovered ? Colors::TEXT_MUTED : Colors::BORDER_STRONG));
            const ImU32 knob = ImGui::GetColorU32(HexColor(on ? Colors::SHADOW : Colors::TEXT_SUBTLE));
            const float radius = height * 0.5F;
            const ImVec2 end(origin.x + availableWidth, origin.y + ((rowHeight + height) * 0.5F));
            const ImVec2 start(end.x - width, end.y - height);
            const ImVec2 center(value ? end.x - radius : start.x + radius, start.y + radius);
            ImDrawList *draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(start, end, fill, radius);
            draw->AddRect(start, end, border, radius, 0, scale);
            draw->AddCircleFilled(center, radius - (3.0F * scale), knob);
        }

        void AppearancePicker(Context &context) {
            const char *labels[] = {Platform::Tr("System"), Platform::Tr("Dark"), Platform::Tr("Light")};
            const int current = static_cast<int>(context.Prefs.Theme);
            int selectedIndex = current >= 0 && current < IM_ARRAYSIZE(labels) ? current : 0;

            if (SettingCombo(
                    "##Theme",
                    Platform::Tr("Appearance"),
                    Platform::Tr("Follow the system appearance, or keep CoreDeck dark or light."),
                    labels,
                    IM_ARRAYSIZE(labels),
                    selectedIndex
                )) {
                const auto mode = static_cast<App::ThemeMode>(selectedIndex);
                context.Prefs.Theme = mode;
                SetThemeMode(mode);
                RefreshThemeColors();
                ApplyWindowChrome(context.Shell.MainWindow);
                PersistAppConfig(context);
            }
        }

        void LanguagePicker(Context &context) {
            const std::vector<std::string> discovered = Platform::AvailableLanguages();
            std::vector<std::string> tags;
            std::vector<std::string> labels;
            tags.emplace_back();
            labels.emplace_back(Platform::Tr("System"));
            tags.emplace_back("en");
            labels.emplace_back(Platform::LanguageEndonym("en"));
            for (const std::string &tag: discovered) {
                if (tag == "en") {
                    continue;
                }
                tags.push_back(tag);
                labels.push_back(Platform::LanguageEndonym(tag));
            }

            const std::string &current = context.Prefs.Language;
            const auto currentTag = std::ranges::find(tags, current);
            int selectedIndex = static_cast<int>(currentTag - tags.begin());
            if (currentTag == tags.end()) {
                tags.push_back(current);
                labels.push_back(Platform::LanguageEndonym(current));
            }

            std::vector<const char *> labelPtrs;
            labelPtrs.reserve(labels.size());
            for (const std::string &label: labels) {
                labelPtrs.push_back(label.c_str());
            }

            if (SettingCombo(
                    "##Language",
                    Platform::Tr("Language"),
                    Platform::Tr("Follow the system language, or choose one for CoreDeck."),
                    labelPtrs.data(),
                    static_cast<int>(labelPtrs.size()),
                    selectedIndex
                )) {
                context.Prefs.Language = tags.at(static_cast<std::size_t>(selectedIndex));
                Platform::SetLanguage(context.Prefs.Language);
                PersistAppConfig(context);
            }
        }

        void CloseBehaviorPicker(Context &context) {
            struct Option {
                App::CloseBehavior Behavior;
                const char *Label;
                const char *Subtitle;
            };

            constexpr const Option OPTIONS[] = {
                {
                    .Behavior = App::CloseBehavior::ExitImmediately,
                    .Label = Platform::TrNoop("Exit Immediately"),
                    .Subtitle = Platform::TrNoop("Close the window to quit CoreDeck and stop its running AVDs."),
                },
                {
                    .Behavior = App::CloseBehavior::ConfirmBeforeClosing,
                    .Label = Platform::TrNoop("Confirm Before Closing"),
                    .Subtitle = Platform::TrNoop("Ask before quitting when CoreDeck has running AVDs."),
                },
                {
                    .Behavior = App::CloseBehavior::CloseToTray,
                    .Label = Platform::TrNoop("Close to Tray"),
                    .Subtitle = Platform::TrNoop("Keep AVDs running when CoreDeck moves to the tray. If the tray is unavailable, minimize the window."),
                },
            };

            const char *labels[IM_ARRAYSIZE(OPTIONS)];
            int selectedIndex = 0;
            for (int i = 0; i < IM_ARRAYSIZE(OPTIONS); ++i) {
                labels[i] = Platform::Tr(OPTIONS[i].Label);
                if (OPTIONS[i].Behavior == context.Prefs.CloseBehavior) {
                    selectedIndex = i;
                }
            }

            if (SettingCombo(
                    "##CloseBehavior",
                    Platform::Tr("When Closing the Window"),
                    Platform::Tr(OPTIONS[selectedIndex].Subtitle),
                    labels,
                    IM_ARRAYSIZE(labels),
                    selectedIndex
                )) {
                context.Prefs.CloseBehavior = OPTIONS[selectedIndex].Behavior;
                PersistAppConfig(context);
            }
        }
    }

    void BuildSettingsGeneralSection(Context &context) {
        if (ImGui::GetCurrentWindow()->SkipItems) {
            return;
        }
        SettingsSectionHeader(
            Platform::Tr("General"),
            Platform::Tr("Customize CoreDeck's appearance and behavior.")
        );

        AppearancePicker(context);
        SettingsDivider();

        LanguagePicker(context);
        SettingsDivider();

        CloseBehaviorPicker(context);
        SettingsDivider();

        SettingToggle(
            context,
            "AutoScrollLogs",
            context.Prefs.AutoScroll,
            Platform::Tr("Enable Auto-Scrolling"),
            Platform::Tr("Keep the log view pinned to the most recent line as new output arrives.")
        );
        SettingsDivider();

        SettingToggle(
            context,
            "CrashReporting",
            context.Prefs.CrashReportingEnabled,
            Platform::Tr("Opt-In to Crash Reporting"),
            Platform::Tr("Share anonymous crash reports and error diagnostics (Restart Required).")
        );
        SettingsDivider();

        SettingToggle(
            context,
            "CheckForUpdatesOnLaunch",
            context.Prefs.CheckForUpdatesOnLaunch,
            Platform::Tr("Check for Updates on Launch"),
            Platform::Tr("Look for a new CoreDeck release when the app starts.")
        );
        SettingsDivider();

        SettingToggle(
            context,
            "IncludeBetaReleases",
            context.Prefs.IncludeBetaReleases,
            Platform::Tr("Include Beta Releases"),
            Platform::Tr("Also look for newer beta releases when checking for updates.")
        );
    }
}
