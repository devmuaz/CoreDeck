//
// Created by AbdulMuaz Aqeel on 28/09/2026.
//

#include <future>
#include <optional>
#include <string>

#include "imgui.h"

#include "gui/settings/settings_android_sdk_section.h"
#include "app/app_config.h"
#include "core/sdk/jdk.h"
#include "core/sdk/sdk.h"
#include "gui/settings/settings_dialog.h"
#include "gui/shell/application.h"
#include "gui/widgets/widgets.h"
#include "platform/i18n.h"

namespace CoreDeck::Gui {
    namespace {
        enum class SdkPathAction : uint8_t {
            Apply,
            Discover,
        };

        struct SdkPathResult {
            Core::SdkInfo Sdk;
            AvdCatalogSnapshot Catalog;
            bool UpdateBuffer = false;
        };

        struct SdkPathJob {
            std::future<SdkPathResult> Future;
            SdkPathAction Action = SdkPathAction::Apply;
        };

        SdkPathJob &PathJob() {
            static SdkPathJob job;
            return job;
        }

        std::optional<std::string> &PendingSdkPath() {
            static std::optional<std::string> path;
            return path;
        }

        void StartSdkPathJob(const SdkPathAction action, const Core::JdkInfo &jdk) {
            SupersedeAvdListRefresh();
            SdkPathJob &job = PathJob();
            job.Action = action;
            const bool updateBuffer = action == SdkPathAction::Discover;
            job.Future = std::async(std::launch::async, [jdk, updateBuffer] {
                SdkPathResult result;
                result.Sdk = Core::DetectAndroidSdk(App::LoadAppConfig().Environment->SdkPath.value());
                Core::ApplyJdkToSdk(result.Sdk, jdk);
                result.Catalog = LoadAvdCatalog(result.Sdk);
                result.UpdateBuffer = updateBuffer;
                return result;
            });
        }
    }

    void PollSettingsAndroidSdkSection(Context &context) {
        SdkPathJob &job = PathJob();
        if (!job.Future.valid()) {
            return;
        }
        if (job.Future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            return;
        }

        SdkPathResult result = job.Future.get();
        SupersedeAvdListRefresh();
        context.Host.Sdk = std::move(result.Sdk);
        context.Host.SyncSdk();
        ApplyAvdCatalog(context, std::move(result.Catalog));
        context.Shell.HideHealthCheckBanner = false;
        if (result.UpdateBuffer) {
            PendingSdkPath() = context.Host.Sdk.SdkPath;
        }
        PersistAppConfig(context);
    }

    void BuildSettingsAndroidSdkSection(const Context &context, char *sdkPathBuffer, const size_t bufferSize) {
        if (const std::optional<std::string> &pending = PendingSdkPath()) {
            CopyToBuffer(sdkPathBuffer, bufferSize, *pending);
            PendingSdkPath().reset();
        }

        SettingsSectionHeader(
            Platform::Tr("Android SDK"),
            Platform::Tr("Choose where CoreDeck looks for Android tools.")
        );

        const std::string pathStr = PathPicker(
            "##SdkSettings",
            Platform::Tr("SDK root"),
            Platform::Tr("Path to Android SDK"),
            Platform::Tr("Select Android SDK directory"),
            sdkPathBuffer,
            bufferSize
        );
        const bool pathOk = Core::ValidateSdkPath(pathStr);

        if (!pathStr.empty()) {
            if (pathOk) {
                StatusMessage(Tone::Positive, Platform::Tr("Valid Android SDK path."));
            } else {
                StatusMessage(
                    Tone::Negative,
                    Platform::Tr("Not a valid SDK (need emulator and cmdline-tools with avdmanager).")
                );
            }
        } else {
            StatusMessage(
                Tone::Info,
                Platform::Tr("Leave empty to auto-detect from ANDROID_HOME or default install paths.")
            );
        }

        ImGui::Spacing();
        ImGui::Spacing();

        const SdkPathJob &pathJob = PathJob();
        const bool pathBusy = pathJob.Future.valid();
        const bool applyingPath = pathBusy && pathJob.Action == SdkPathAction::Apply;
        const bool discoveringPath = pathBusy && pathJob.Action == SdkPathAction::Discover;

        if (PrimaryButton(Platform::Tr("Apply SDK Path"), (!pathBusy && pathOk) || applyingPath, ImVec2(0, 0), applyingPath)) {
            App::UpdateAppConfig([&](App::AppConfig &config) { config.Environment->SdkPath = pathStr; });
            StartSdkPathJob(SdkPathAction::Apply, context.Host.Jdk);
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && !pathOk) {
            ImGui::SetTooltip("%s", Platform::Tr("Fix the path or validation errors before applying."));
        }

        ImGui::SameLine();
        if (PrimaryButton(Platform::Tr("Use Default Discovery"), !pathBusy || discoveringPath, ImVec2(0, 0), discoveringPath)) {
            App::UpdateAppConfig([](App::AppConfig &config) { config.Environment->SdkPath.value().clear(); });
            StartSdkPathJob(SdkPathAction::Discover, context.Host.Jdk);
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", Platform::Tr("Forget the saved override and detect the SDK from ANDROID_HOME / default paths."));
        }
    }
}
