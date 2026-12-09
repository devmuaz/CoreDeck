//
// Created by AbdulMuaz Aqeel on 28/09/2026.
//

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <future>
#include <optional>
#include <string>
#include <vector>

#include "imgui.h"

#include "gui/settings/settings_java_section.h"
#include "gui/settings/settings_dialog.h"
#include "gui/sdk/jdk_download_section.h"
#include "gui/shell/application.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"

#include "app/app_config.h"
#include "core/sdk/jdk.h"
#include "core/sdk/sdk.h"
#include "platform/i18n.h"
#include "platform/paths.h"
#include "platform/strings.h"

namespace CoreDeck::Gui {
    namespace {
        struct InstalledJdkCatalog {
            std::future<std::vector<Core::JdkInfo>> Scan;
            std::vector<Core::JdkInfo> Items;
            bool Loaded = false;
        };

        InstalledJdkCatalog &InstalledJdks() {
            static InstalledJdkCatalog catalog;
            return catalog;
        }

        void PollInstalledJdkScan() {
            InstalledJdkCatalog &catalog = InstalledJdks();
            if (!catalog.Scan.valid()) {
                return;
            }
            if (catalog.Scan.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
                return;
            }
            catalog.Items = catalog.Scan.get();
            catalog.Loaded = true;
        }

        enum class JdkPathAction : uint8_t {
            Apply,
            Discover,
        };

        struct JdkPathResult {
            Core::JdkInfo Jdk;
            Core::SdkInfo Sdk;
            AvdCatalogSnapshot Catalog;
        };

        struct JdkPathJob {
            std::future<JdkPathResult> Future;
            JdkPathAction Action = JdkPathAction::Apply;
        };

        JdkPathJob &PathJob() {
            static JdkPathJob job;
            return job;
        }

        std::optional<std::string> &PendingJdkPath() {
            static std::optional<std::string> path;
            return path;
        }

        void StartJdkPathJob(const JdkPathAction action, const Core::SdkInfo &sdk) {
            SupersedeAvdListRefresh();
            JdkPathJob &job = PathJob();
            job.Action = action;
            job.Future = std::async(std::launch::async, [sdk] {
                JdkPathResult result;
                result.Jdk = Core::DetectJdk(App::LoadAppConfig().Environment->JdkPath.value());
                result.Sdk = sdk;
                Core::ApplyJdkToSdk(result.Sdk, result.Jdk);
                result.Catalog = LoadAvdCatalog(result.Sdk);
                return result;
            });
        }

        void PollJdkPathJob(Context &context) {
            JdkPathJob &job = PathJob();
            if (!job.Future.valid()) {
                return;
            }
            if (job.Future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
                return;
            }

            JdkPathResult result = job.Future.get();
            SupersedeAvdListRefresh();
            context.Host.Jdk = std::move(result.Jdk);
            context.Host.Sdk = std::move(result.Sdk);
            context.Host.SyncSdk();
            ApplyAvdCatalog(context, std::move(result.Catalog));
            context.Shell.HideHealthCheckBanner = false;
            PendingJdkPath() = context.Host.Jdk.JavaHome;
        }

        void UseListedJdk(Context &context, const Core::JdkInfo &jdk, char *jdkPathBuffer, const size_t bufferSize) {
            if (jdk.JavaHome.empty() || jdkPathBuffer == nullptr || bufferSize == 0) {
                return;
            }
            const bool alreadyApplied =
                context.Host.Jdk.Source == Core::JdkSource::Override && Core::SameJdkHome(jdk.JavaHome, context.Host.Jdk.JavaHome);
            CopyToBuffer(jdkPathBuffer, bufferSize, jdk.JavaHome);
            if (alreadyApplied) {
                return;
            }

            App::UpdateAppConfig([&](App::AppConfig &config) { config.Environment->JdkPath = jdk.JavaHome; });
            context.Host.Jdk = jdk;
            context.Host.Jdk.Source = Core::JdkSource::Override;
            Core::ApplyJdkToSdk(context.Host.Sdk, context.Host.Jdk);
            context.Host.SyncSdk();
            SupersedeAvdListRefresh();
            RequestAvdListRefresh(context);
            context.Shell.HideHealthCheckBanner = false;
        }

        const Core::JdkInfo *JdkPickerCards(
            const std::vector<Core::JdkInfo> &items,
            const std::string &activeHome,
            const std::string &search
        ) {
            const auto &style = ImGui::GetStyle();
            const float footerHeight = ImGui::GetFrameHeight() + (4.0F * style.ItemSpacing.y) + std::max(1.0F, style.SeparatorSize);
            const float padding = 2.0F * GetDpiScale();
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padding, padding));
            const bool visible = ImGui::BeginChild(
                "##InstalledJdkCards",
                ImVec2(0.0F, -footerHeight),
                ImGuiChildFlags_AlwaysUseWindowPadding,
                ImGuiWindowFlags_NoBackground
            );
            ImGui::PopStyleVar();

            const Core::JdkInfo *picked = nullptr;
            if (visible) {
                StyleColor colors;
                colors.Push(ImGuiCol_TextDisabled, HexColor(Colors::TEXT_SUBTLE));
                const float width = std::max(1.0F, ImGui::GetContentRegionAvail().x);
                bool hasMatches = false;
                for (const auto &jdk: items) {
                    std::string title = Core::JavaRuntimeLabel(jdk);
                    if (!search.empty() &&
                        !Platform::ContainsIgnoreCase(title, search) &&
                        !Platform::ContainsIgnoreCase(jdk.VersionString, search) &&
                        !Platform::ContainsIgnoreCase(jdk.JavaHome, search)) {
                        continue;
                    }

                    hasMatches = true;
                    const bool active = !activeHome.empty() && Core::SameJdkHome(jdk.JavaHome, activeHome);
                    const Core::JdkSecurityGuidance guidance = Core::JdkSecurityUpdateGuidance(jdk);
                    const std::string &details = guidance.Message.empty() ? jdk.VersionString : guidance.Message;
                    if (!details.empty() && details != title) {
                        title = Platform::TrFormat("{0} ({1})", title, details);
                    }
                    const std::string body =
                        jdk.IsValid
                            ? jdk.JavaHome
                            : Platform::TrFormat("Older than JDK {0}. {1}", std::to_string(Core::JDK_MINIMUM_MAJOR), jdk.JavaHome);

                    ImGui::PushID(jdk.JavaHome.c_str());
                    if (ChoiceCard("##jdk", title.c_str(), body.c_str(), width, active, jdk.IsValid)) {
                        picked = &jdk;
                    }
                    if (active && jdk.IsValid) {
                        ImGui::SetItemDefaultFocus();
                    }
                    ImGui::PopID();
                }
                if (!hasMatches) {
                    ImGui::TextDisabled("%s", Platform::Tr("No JDKs match the search."));
                }
            }
            ImGui::EndChild();
            return picked;
        }

        const Core::JdkInfo *BuildInstalledJdkPicker(
            const char *title,
            const std::vector<Core::JdkInfo> &items,
            const std::string &activeHome
        ) {
            if (!ImGui::IsPopupOpen(title)) {
                return nullptr;
            }

            bool open = true;
            const ImVec2 work = ImGui::GetMainViewport()->WorkSize;
            const auto cardCount = static_cast<float>(std::clamp<std::size_t>(items.size(), 1, 5));
            const ImVec2 size(
                std::min(Em(88.0F), work.x * 0.9F),
                std::min(Eh(7.0F + (3.0F * cardCount)), work.y * 0.9F)
            );
            ImGui::SetNextWindowSizeConstraints(size, size);
            if (!BeginCenteredModal(title, &open, size, WINDOW_NO_RESIZE_FLAGS)) {
                return nullptr;
            }
            if (!open) {
                ImGui::EndPopup();
                return nullptr;
            }

            static char search[256]{};
            const bool appearing = ImGui::IsWindowAppearing();
            if (appearing) {
                search[0] = '\0';
            }
            const std::string previousSearch = search;
            SearchField("##InstalledJdkSearch", Platform::Tr("Search installed JDKs..."), search, sizeof(search));
            ImGui::Spacing();
            if (appearing || previousSearch != search) {
                ImGui::SetNextWindowScroll(ImVec2(0.0F, 0.0F));
            }

            const Core::JdkInfo *picked = JdkPickerCards(items, activeHome, search);
            SettingsDivider();
            if (PrimaryButton(Platform::Tr("Close"), true, ImVec2(-1.0F, 0.0F)) || picked != nullptr) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
            return picked;
        }

        const char *JdkSourceLabel(const Core::JdkSource source) {
            switch (source) {
                case Core::JdkSource::Override:
                    return Platform::Tr("Custom Path");
                case Core::JdkSource::JavaHomeEnv:
                    return Core::ENV_JAVA_HOME;
                case Core::JdkSource::Detected:
                    return Platform::Tr("Auto-Detected");
                case Core::JdkSource::None:
                default:
                    return Platform::Tr("None");
            }
        }

        void JdkStatus(const Core::JdkInfo &jdk) {
            const char *version = jdk.VersionString.empty() ? Platform::Tr("Java") : jdk.VersionString.c_str();
            if (const Core::JdkSecurityGuidance guidance = Core::JdkSecurityUpdateGuidance(jdk); !guidance.Message.empty()) {
                StatusMessage(Tone::Warning, guidance.Message.c_str());
                BuildJdkDownloadSection(ImGui::GetContentRegionAvail().x);
            } else if (jdk.IsValid) {
                const std::string message = Platform::TrFormat("{0} ({1})", version, JdkSourceLabel(jdk.Source));
                StatusMessage(Tone::Positive, message.c_str());
            } else {
                const std::string message = Platform::TrFormat(
                    "{0} ({1}) - requires JDK {2} or newer.",
                    version,
                    JdkSourceLabel(jdk.Source),
                    std::to_string(Core::JDK_MINIMUM_MAJOR)
                );
                StatusMessage(Tone::Negative, message.c_str());
            }
        }
    }

    void RequestSettingsJavaScan() {
        InstalledJdkCatalog &catalog = InstalledJdks();
        if (catalog.Scan.valid()) {
            return;
        }
        catalog.Loaded = false;
        catalog.Scan = std::async(std::launch::async, [] {
            return Core::ListInstalledJdks(App::LoadAppConfig().Environment->JdkPath.value());
        });
    }

    void PollSettingsJavaSection(Context &context) {
        PollInstalledJdkScan();
        PollJdkPathJob(context);
    }

    void BuildSettingsJavaSection(Context &context, char *jdkPathBuffer, const size_t bufferSize) {
        if (const std::optional<std::string> &pending = PendingJdkPath()) {
            CopyToBuffer(jdkPathBuffer, bufferSize, *pending);
            PendingJdkPath().reset();
        }

        SettingsSectionHeader(
            Platform::Tr("Java (JDK)"),
            Platform::TrFormat("Choose a JDK for Android tools ({0} or newer).", std::to_string(Core::JDK_MINIMUM_MAJOR)).c_str()
        );

        const JdkPathJob &pathJob = PathJob();
        const bool pathBusy = pathJob.Future.valid();
        const InstalledJdkCatalog &catalog = InstalledJdks();

        const std::string pathStr = PathPicker(
            "##JdkSettings",
            Platform::Tr("JDK installation directory"),
            Platform::Tr("Path to a JDK installation"),
            Platform::Tr("Select JDK installation directory"),
            jdkPathBuffer,
            bufferSize
        );
        const bool binExists = !pathStr.empty() &&
                               (std::filesystem::exists(
                                    Platform::JoinPaths({pathStr, "bin", Platform::WithExecutableExtension("java")})
                                ) ||
                                std::filesystem::exists(
                                    Platform::JoinPaths({pathStr, "Contents", "Home", "bin", Platform::WithExecutableExtension("java")})
                                ));

        const auto &jdk = context.Host.Jdk;
        if (pathStr.empty()) {
            const char *message = jdk.IsFound
                                      ? Platform::Tr("Leave empty to auto-detect from JAVA_HOME or standard install paths.")
                                      : Platform::Tr("No JDK detected. The command-line tools will use whatever 'java' is on your PATH.");
            StatusMessage(jdk.IsFound ? Tone::Info : Tone::Warning, message);
        } else if (!binExists) {
            StatusMessage(Tone::Negative, Platform::Tr("No 'bin/java' found in this directory."));
        } else if (jdk.IsFound && Core::SameJdkHome(pathStr, jdk.JavaHome)) {
            JdkStatus(jdk);
        } else {
            StatusMessage(Tone::Info, Platform::Tr("Click Apply to validate the Java version and use this JDK."));
        }

        if (!catalog.Loaded) {
            ImGui::TextDisabled("%s", Platform::Tr("Looking for installed JDKs..."));
        } else if (catalog.Items.empty() && !jdk.IsValid) {
            BuildJdkDownloadSection(ImGui::GetContentRegionAvail().x);
        }

        ImGui::Spacing();
        ImGui::Spacing();

        const bool applyingPath = pathBusy && pathJob.Action == JdkPathAction::Apply;
        const bool discoveringPath = pathBusy && pathJob.Action == JdkPathAction::Discover;
        const ImVec2 buttonSize(EqualButtonWidth(3), 0.0F);

        if (PrimaryButton(Platform::Tr("Apply JDK Path"), (!pathBusy && binExists) || applyingPath, buttonSize, applyingPath)) {
            App::UpdateAppConfig([&](App::AppConfig &config) { config.Environment->JdkPath = pathStr; });
            StartJdkPathJob(JdkPathAction::Apply, context.Host.Sdk);
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && !binExists) {
            ImGui::SetTooltip("%s", Platform::Tr("Choose a directory that contains bin/java before applying."));
        }

        ImGui::SameLine();
        if (PrimaryButton(Platform::Tr("Use Default Discovery"), !pathBusy || discoveringPath, buttonSize, discoveringPath)) {
            App::UpdateAppConfig([](App::AppConfig &config) { config.Environment->JdkPath.value().clear(); });
            StartJdkPathJob(JdkPathAction::Discover, context.Host.Sdk);
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", Platform::Tr("Forget the saved JDK and detect it from JAVA_HOME / standard paths."));
        }

        ImGui::SameLine();
        const std::string pickerTitle = Platform::TrWindow("Installed JDKs", "InstalledJdkPicker");
        const bool canPickJdk = catalog.Loaded && !catalog.Items.empty() && !pathBusy;
        if (PrimaryButton(Platform::Tr("Choose Installed JDK..."), canPickJdk, buttonSize)) {
            ImGui::OpenPopup(pickerTitle.c_str());
        }
        if (const auto *picked = BuildInstalledJdkPicker(pickerTitle.c_str(), catalog.Items, jdk.JavaHome)) {
            UseListedJdk(context, *picked, jdkPathBuffer, bufferSize);
        }
    }
}
