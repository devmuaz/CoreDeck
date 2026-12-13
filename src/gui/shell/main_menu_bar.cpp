//
// Created by AbdulMuaz Aqeel on 15/04/2026.
//

#include "imgui.h"

#include <algorithm>

#include "gui/shell/main_menu_bar.h"
#include "gui/shell/devices_menu.h"
#include "gui/adb/adb_workspace.h"
#include "gui/apk/apk_analyzer_workspace.h"
#include "gui/apk/apk_signer_workspace.h"
#include "gui/apk/jar_signer_workspace.h"
#include "gui/apk/keytool_workspace.h"
#include "gui/sdk/health_check_dialog.h"
#include "gui/shell/application.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"
#include "platform/i18n.h"
#include "platform/mac_updater.h"

namespace CoreDeck::Gui {
    namespace {
        bool ToolWorkspaceOpen(const WorkspacePage page) {
            return page == WorkspacePage::Adb || page == WorkspacePage::ApkAnalyzer || page == WorkspacePage::ApkSigner ||
                   page == WorkspacePage::Keytool || page == WorkspacePage::JarSigner;
        }

        void CloseToolWorkspace(Context &context) {
            switch (context.Shell.Workspace) {
                case WorkspacePage::Adb:
                    CloseAdbWorkspace(context);
                    break;
                case WorkspacePage::ApkAnalyzer:
                    CloseApkAnalyzerWorkspace(context);
                    break;
                case WorkspacePage::ApkSigner:
                    CloseApkSignerWorkspace(context);
                    break;
                case WorkspacePage::Keytool:
                    CloseKeytoolWorkspace(context);
                    break;
                case WorkspacePage::JarSigner:
                    CloseJarSignerWorkspace(context);
                    break;
                default:
                    break;
            }
        }

        bool MenuBarAction(const char *label, const bool warning, float &right) {
            const float dpi = GetDpiScale();
            const ImVec2 text = ImGui::CalcTextSize(label);
            const ImVec2 windowPos = ImGui::GetWindowPos();
            const ImVec2 windowSize = ImGui::GetWindowSize();
            const float inset = 5.0F * dpi;
            const float buttonH = std::max(text.y, windowSize.y - (inset * 2.0F));
            const float padY = std::max(0.0F, (buttonH - text.y) * 0.5F);
            const float padX = std::max(12.0F * dpi, padY + (4.0F * dpi));
            const float buttonW = text.x + (padX * 2.0F);
            const ImVec2 savedCursor = ImGui::GetCursorScreenPos();
            const float gap = 8.0F * dpi;
            const float minX = savedCursor.x + gap;
            if (right < windowPos.x + windowSize.x - gap && right - buttonW < minX) {
                return false;
            }
            const float x = std::max(right - buttonW, minX);
            ImGui::SetCursorScreenPos(ImVec2(x, windowPos.y + ((windowSize.y - buttonH) * 0.5F)));
            bool clicked = false;
            {
                StyleVar sv;
                sv.Push(ImGuiStyleVar_FrameRounding, 999.0F);
                sv.Push(ImGuiStyleVar_FrameBorderSize, 0.0F);
                sv.Push(ImGuiStyleVar_FramePadding, ImVec2(padX, padY));
                clicked = warning ? WarningButton(label, true, ImVec2(buttonW, buttonH)) : PrimaryButton(label, true, ImVec2(buttonW, buttonH));
            }
            ImGui::SetCursorScreenPos(savedCursor);
            right = x - gap;
            return clicked;
        }
    }

    void BuildMainMenuBar(Context &context) {
        const MenuStyle ms;

        if (ImGui::BeginMainMenuBar()) {
            if (RoundedBeginMenu(Platform::Tr("File"))) {
                if (RoundedMenuItem(IconWithLabel(Icons::GEAR, Platform::Tr("Settings...")).c_str())) {
                    OpenSettingsDialog(context);
                }
                ImGui::Separator();
                if (RoundedMenuItem(IconWithLabel(Icons::POWER_OFF, Platform::Tr("Quit")).c_str())) {
                    context.Shell.QuitRequested = true;
                }
                ImGui::EndMenu();
            }

            if (RoundedBeginMenu(Platform::Tr("View"))) {
                if (RoundedMenuItem(IconWithLabel(Icons::LIST, context.Shell.AvdListPanel ? Platform::Tr("Hide AVD List") : Platform::Tr("Show AVD List")).c_str())) {
                    context.Shell.AvdListPanel = !context.Shell.AvdListPanel;
                    PersistAppConfig(context);
                }
                if (RoundedMenuItem(IconWithLabel(Icons::SLIDERS, context.Shell.OptionsPanel ? Platform::Tr("Hide Options") : Platform::Tr("Show Options")).c_str())) {
                    context.Shell.OptionsPanel = !context.Shell.OptionsPanel;
                    PersistAppConfig(context);
                }
                if (RoundedMenuItem(IconWithLabel(Icons::FILE_LINES, context.Shell.DetailsPanel ? Platform::Tr("Hide Details") : Platform::Tr("Show Details")).c_str())) {
                    context.Shell.DetailsPanel = !context.Shell.DetailsPanel;
                    PersistAppConfig(context);
                }
                if (RoundedMenuItem(IconWithLabel(Icons::TERMINAL, context.Shell.LogPanel ? Platform::Tr("Hide Output Log") : Platform::Tr("Show Output Log")).c_str())) {
                    context.Shell.LogPanel = !context.Shell.LogPanel;
                    PersistAppConfig(context);
                }
                ImGui::EndMenu();
            }

            if (RoundedBeginMenu(Platform::Tr("Tools"))) {
                if (RoundedMenuItem(IconWithLabel(Icons::HEART_PULSE, Platform::Tr("Health Check...")).c_str())) {
                    OpenHealthCheckDialog(context);
                }
                ImGui::Separator();
                if (RoundedMenuItem(IconWithLabel(Icons::FILE_LINES, Platform::Tr("APK Analyzer")).c_str())) {
                    context.Shell.Workspace = WorkspacePage::ApkAnalyzer;
                }
                if (RoundedMenuItem(IconWithLabel(Icons::TERMINAL, Platform::Tr("Android Debug Bridge (ADB)")).c_str())) {
                    context.Shell.Workspace = WorkspacePage::Adb;
                }
                if (RoundedMenuItem(IconWithLabel(Icons::SIGNATURE, Platform::Tr("APK Signer")).c_str())) {
                    context.Shell.Workspace = WorkspacePage::ApkSigner;
                }
                ImGui::Separator();
                if (RoundedMenuItem(IconWithLabel(Icons::KEY, Platform::Tr("Java Keytool")).c_str())) {
                    context.Shell.Workspace = WorkspacePage::Keytool;
                }
                if (RoundedMenuItem(IconWithLabel(Icons::SIGNATURE, Platform::Tr("Java Jar Signer")).c_str())) {
                    context.Shell.Workspace = WorkspacePage::JarSigner;
                }
                ImGui::Separator();
                if (RoundedMenuItem(IconWithLabel(Icons::HARD_DRIVE, Platform::Tr("Storage Overview")).c_str())) {
                    OpenStorageDialog(context);
                }
                ImGui::EndMenu();
            }

            BuildDevicesMenu(context);

            if (RoundedBeginMenu(Platform::Tr("Help"))) {
                if (RoundedMenuItem(IconWithLabel(Icons::INFO, Platform::Tr("About CoreDeck")).c_str())) {
                    OpenAboutDialog(context);
                }
                const bool canCheckForUpdates = context.Prefs.AppUpdatesEnabled && !context.Dialogs.Update.UpdateCheckInFlight &&
                                                !Platform::MacUpdater::IsBusy();
                if (RoundedMenuItem(IconWithLabel(Icons::REFRESH, Platform::Tr("Check for Updates...")).c_str(), nullptr, false, canCheckForUpdates)) {
                    context.Dialogs.Update.RequestManualUpdateCheck = true;
                }
                ImGui::EndMenu();
            }

            float right = ImGui::GetWindowPos().x + ImGui::GetWindowSize().x - (8.0F * GetDpiScale());
            if (Platform::MacUpdater::IsReadyToRestart() && MenuBarAction(Platform::Tr("Restart to Update"), true, right)) {
                context.Dialogs.Update.RestartRequested = true;
            }
            if (ToolWorkspaceOpen(context.Shell.Workspace) && MenuBarAction(Platform::Tr("Close Workspace"), false, right)) {
                CloseToolWorkspace(context);
            }
            ImGui::EndMainMenuBar();
        }
    }
}
