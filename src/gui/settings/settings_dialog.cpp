//
// Created by AbdulMuaz Aqeel on 18/04/2026.
//

#include <cstdint>

#include "imgui.h"

#include "gui/settings/settings_dialog.h"
#include "gui/settings/settings_android_sdk_section.h"
#include "gui/settings/settings_general_section.h"
#include "gui/settings/settings_java_section.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"
#include "platform/i18n.h"

namespace CoreDeck::Gui {
    namespace {
        enum class SettingsSection : uint8_t {
            General,
            AndroidSdk,
            Java,
        };
    }

    void SettingsDivider() {
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
    }

    void SettingsSectionHeader(const char *title, const char *subtitle) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.25F);
        ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_PRIMARY));
        ImGui::TextUnformatted(title);
        ImGui::PopStyleColor();
        ImGui::PopFont();
        if (subtitle != nullptr && subtitle[0] != '\0') {
            ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_SUBTLE));
            ImGui::TextWrapped("%s", subtitle);
            ImGui::PopStyleColor();
        }
        SettingsDivider();
    }

    void BuildSettingsDialog(Context &context) {
        PollSettingsJavaSection(context);
        PollSettingsAndroidSdkSection(context);

        static auto activeSection = SettingsSection::General;
        const auto previousSection = activeSection;
        if (context.Dialogs.Settings.OpenToJava) {
            activeSection = SettingsSection::Java;
            context.Dialogs.Settings.OpenToJava = false;
        }

        static char sdkPathBuffer[2048];
        static char jdkPathBuffer[2048];

        // The stable ID identifies this dialog's window state in imgui.ini.
        const std::string title = Platform::TrWindow("Settings", "CoreDeckPrefs");
        if (!context.Dialogs.Settings.Open && !ImGui::IsPopupOpen(title.c_str())) {
            return;
        }

        const float padding = 12.0F * GetDpiScale();
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padding, padding));
        const bool open = BeginCenteredModal(title.c_str(), &context.Dialogs.Settings.Open, EmV(100.0F, 32.0F), WINDOW_NO_RESIZE_FLAGS);
        ImGui::PopStyleVar();
        if (!open) {
            return;
        }

        if (ImGui::IsWindowAppearing()) {
            CopyToBuffer(sdkPathBuffer, sizeof(sdkPathBuffer), context.Host.Sdk.SdkPath);
            CopyToBuffer(jdkPathBuffer, sizeof(jdkPathBuffer), context.Host.Jdk.JavaHome);
            RequestSettingsJavaScan();
        }

        const char *const tabs[] = {
            Platform::Tr("General"),
            Platform::Tr("Android SDK"),
            Platform::Tr("Java (JDK)"),
        };
        static_assert(IM_ARRAYSIZE(tabs) == static_cast<int>(SettingsSection::Java) + 1);
        int tab = static_cast<int>(activeSection);
        if (CategoryChipRow(tabs, IM_ARRAYSIZE(tabs), tab)) {
            activeSection = static_cast<SettingsSection>(tab);
        }
        ImGui::Spacing();

        if (activeSection != previousSection) {
            ImGui::SetNextWindowScroll(ImVec2(0.0F, 0.0F));
        }
        if (ImGui::BeginChild("##SettingsContent", ImVec2(0.0F, 0.0F), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground)) {
            switch (activeSection) {
                case SettingsSection::General:
                    BuildSettingsGeneralSection(context);
                    break;
                case SettingsSection::AndroidSdk:
                    BuildSettingsAndroidSdkSection(context, sdkPathBuffer, sizeof(sdkPathBuffer));
                    break;
                case SettingsSection::Java:
                    BuildSettingsJavaSection(context, jdkPathBuffer, sizeof(jdkPathBuffer));
                    break;
            }
        }
        ImGui::EndChild();
        ImGui::EndPopup();
    }
}
