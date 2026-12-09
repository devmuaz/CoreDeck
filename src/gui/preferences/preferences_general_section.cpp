//
// Created by AbdulMuaz Aqeel on 28/09/2026.
//

#include "imgui.h"

#include "gui/preferences/preferences_general_section.h"

#include <algorithm>
#include <utility>
#include "gui/preferences/preferences_dialog.h"
#include "gui/shell/application.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"
#include "platform/i18n.h"

namespace CoreDeck::Gui {
    namespace {
        bool PreferenceCombo(
            const char *id,
            const char *title,
            const char *subtitle,
            const char *const *labels,
            const int count,
            int &selectedIndex
        ) {
            ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_PRIMARY));
            ImGui::TextUnformatted(title);
            ImGui::PopStyleColor();

            const float startX = ImGui::GetCursorPosX();
            const float availableWidth = ImGui::GetContentRegionAvail().x;
            const float maxWidth = std::max(1.0F, availableWidth * 0.5F);
            const float width = ComboWidth(labels, count, std::min(Em(18.0F), maxWidth), maxWidth);
            const float comboX = startX + availableWidth - width;
            const float gap = ImGui::GetStyle().ItemSpacing.x;

            ImGui::AlignTextToFramePadding();
            ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_SUBTLE));
            ImGui::PushTextWrapPos(std::max(startX + 1.0F, comboX - gap));
            ImGui::TextUnformatted(subtitle);
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
            ImGui::SameLine();
            ImGui::SetCursorPosX(comboX);
            return RoundedCombo(id, labels[selectedIndex], labels, count, selectedIndex, width);
        }

        void AppearancePicker(Context &context) {
            const char *labels[] = {Platform::Tr("System"), Platform::Tr("Dark"), Platform::Tr("Light")};
            const int current = static_cast<int>(context.Prefs.Theme);
            int selectedIndex = current >= 0 && current < IM_ARRAYSIZE(labels) ? current : 0;

            if (PreferenceCombo(
                    "##Theme",
                    Platform::Tr("Appearance"),
                    Platform::Tr("Follow the system appearance, or keep CoreDeck dark or light."),
                    labels,
                    IM_ARRAYSIZE(labels),
                    selectedIndex
                )) {
                const auto preference = static_cast<App::ThemePreference>(selectedIndex);
                context.Prefs.Theme = preference;
                SetThemePreference(preference);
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
            int selectedIndex = 0;
            bool found = false;
            for (int i = 0; std::cmp_less(i, tags.size()); ++i) {
                if (tags.at(static_cast<std::size_t>(i)) == current) {
                    selectedIndex = i;
                    found = true;
                    break;
                }
            }
            if (!found && !current.empty()) {
                tags.push_back(current);
                labels.push_back(Platform::LanguageEndonym(current));
                selectedIndex = static_cast<int>(tags.size()) - 1;
            }

            std::vector<const char *> labelPtrs;
            labelPtrs.reserve(labels.size());
            for (const std::string &label: labels) {
                labelPtrs.push_back(label.c_str());
            }

            if (PreferenceCombo(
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

            if (PreferenceCombo(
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

    void BuildPreferencesGeneralSection(Context &context) {
        PreferencesSectionHeader(Platform::Tr("General"), Platform::Tr("Appearance, language, and behavior while you work with AVDs."));

        AppearancePicker(context);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        LanguagePicker(context);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        CloseBehaviorPicker(context);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (SubtitledCheckbox(
                "AutoScrollLogs",
                &context.Prefs.AutoScroll,
                Platform::Tr("Enable Auto-Scrolling"),
                Platform::Tr("Keep the log view pinned to the most recent line as new output arrives.")
            )) {
            PersistAppConfig(context);
        }

        ImGui::Dummy(ImVec2(0, 4));

        if (SubtitledCheckbox(
                "CrashReporting",
                &context.Prefs.CrashReportingEnabled,
                Platform::Tr("Opt-In to Crash Reporting"),
                Platform::Tr("Share anonymous crash reports and error diagnostics (Restart Required).")
            )) {
            PersistAppConfig(context);
        }

        ImGui::Dummy(ImVec2(0, 4));

        if (SubtitledCheckbox(
                "CheckForUpdatesOnLaunch",
                &context.Prefs.CheckForUpdatesOnLaunch,
                Platform::Tr("Check for Updates on Launch"),
                Platform::Tr("Look for a new CoreDeck release when the app starts.")
            )) {
            PersistAppConfig(context);
        }

        ImGui::Dummy(ImVec2(0, 4));

        if (SubtitledCheckbox(
                "IncludeBetaReleases",
                &context.Prefs.IncludeBetaReleases,
                Platform::Tr("Include Beta Releases"),
                Platform::Tr("Also look for newer beta releases when checking for updates.")
            )) {
            PersistAppConfig(context);
        }
    }
}
