//
// Created by AbdulMuaz Aqeel on 28/09/2026.
//

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <future>
#include <optional>
#include <string>
#include <vector>

#include "imgui.h"

#include "gui/preferences/preferences_java_section.h"
#include "gui/preferences/preferences_dialog.h"
#include "gui/shell/application.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"

#include "app/app_config.h"
#include "core/sdk/jdk.h"
#include "core/sdk/sdk.h"
#include "platform/desktop.h"
#include "platform/i18n.h"
#include "platform/paths.h"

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

        bool JdkChoiceCard(
            const char *id,
            const char *title,
            const char *body,
            const float width,
            const bool selected,
            const bool enabled
        ) {
            const float dpi = GetDpiScale();
            const float pad = 12.0F * dpi;
            const float rounding = 8.0F * dpi;
            const float textWidth = std::max(1.0F, width - (pad * 2.0F));
            const ImVec2 titleSize = ImGui::CalcTextSize(title, nullptr, false, textWidth);
            const ImVec2 bodySize = ImGui::CalcTextSize(body, nullptr, false, textWidth);
            const float gap = 4.0F * dpi;
            const float height = pad + titleSize.y + gap + bodySize.y + pad;

            const ImVec2 origin = ImGui::GetCursorScreenPos();
            if (!enabled) {
                ImGui::BeginDisabled();
            }
            const bool pressed = ImGui::InvisibleButton(id, ImVec2(width, height));
            const bool hovered = enabled && ImGui::IsItemHovered();
            if (!enabled) {
                ImGui::EndDisabled();
            }
            if (hovered) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }

            const ImVec2 cardMax(origin.x + width, origin.y + height);
            ImDrawList *drawList = ImGui::GetWindowDrawList();
            const ImU32 fill = ImGui::GetColorU32(HexColor(hovered ? Colors::SURFACE2 : Colors::SURFACE1));
            ImU32 border = ImGui::GetColorU32(HexColor(Colors::BORDER));
            float borderPx = 1.0F * dpi;
            if (!enabled) {
                border = ImGui::GetColorU32(HexColor(Colors::BORDER_SUBTLE, 0.7F));
            } else if (selected) {
                border = ImGui::GetColorU32(HexColor(Colors::POSITIVE));
                borderPx = 1.5F * dpi;
            } else if (hovered) {
                border = ImGui::GetColorU32(HexColor(Colors::BORDER_HOVER));
            }
            drawList->AddRectFilled(origin, cardMax, fill, rounding);
            drawList->AddRect(origin, cardMax, border, rounding, 0, borderPx);

            const float textAlpha = enabled ? 1.0F : 0.45F;
            ImVec4 titleColor = HexColor(Colors::TEXT_PRIMARY);
            ImVec4 bodyColor = HexColor(Colors::TEXT_SUBTLE);
            titleColor.w *= textAlpha;
            bodyColor.w *= textAlpha;
            ImFont *font = ImGui::GetFont();
            const float fontSize = ImGui::GetFontSize();
            drawList->AddText(
                font,
                fontSize,
                ImVec2(origin.x + pad, origin.y + pad),
                ImGui::GetColorU32(titleColor),
                title,
                nullptr,
                textWidth
            );
            drawList->AddText(
                font,
                fontSize,
                ImVec2(origin.x + pad, origin.y + pad + titleSize.y + gap),
                ImGui::GetColorU32(bodyColor),
                body,
                nullptr,
                textWidth
            );
            return enabled && pressed;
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
            RequestAvdListRefresh(context);
            context.Shell.HideHealthCheckBanner = false;
        }

        void InstalledJdkList(Context &context, char *jdkPathBuffer, const size_t bufferSize) {
            ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_PRIMARY));
#ifdef _WIN32
            ImGui::TextUnformatted(Platform::Tr("Installed on this Windows"));
#elif defined(__APPLE__)
            ImGui::TextUnformatted(Platform::Tr("Installed on this macOS"));
#elif defined(__linux__)
            ImGui::TextUnformatted(Platform::Tr("Installed on this Linux"));
#else
            ImGui::TextUnformatted(Platform::Tr("Installed on this Unix-like system"));
#endif
            ImGui::PopStyleColor();
            ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_SUBTLE));
            ImGui::TextWrapped("%s", Platform::TrFormat("Select a JDK {0} or newer.", std::to_string(Core::JDK_MINIMUM_MAJOR)).c_str());
            ImGui::PopStyleColor();
            ImGui::Spacing();

            const InstalledJdkCatalog &catalog = InstalledJdks();
            if (catalog.Items.empty()) {
                if (!catalog.Loaded) {
                    ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_SUBTLE));
                    ImGui::TextUnformatted(Platform::Tr("Looking for installed JDKs..."));
                    ImGui::PopStyleColor();
                } else {
                    const std::string message = Platform::TrFormat(
                        "No JDK was found. Install JDK {0} separately, or choose a folder below.",
                        std::to_string(Core::JDK_RECOMMENDED_MAJOR)
                    );
                    StatusMessage(Tone::Negative, message.c_str());
                    if (ImGui::TextLink(Platform::Tr("Download Java..."))) {
                        Platform::OpenUrl(Core::JAVA_JDK21_DOWNLOAD_URL);
                    }
                }
                return;
            }

            const float width = std::max(1.0F, ImGui::GetContentRegionAvail().x);
            const float gap = 4.0F * GetDpiScale();
            for (size_t index = 0; index < catalog.Items.size(); ++index) {
                const Core::JdkInfo &jdk = catalog.Items.at(index);
                if (index > 0) {
                    ImGui::Dummy(ImVec2(0.0F, gap));
                }
                const bool selected = jdk.IsValid && Core::SameJdkHome(jdk.JavaHome, context.Host.Jdk.JavaHome);
                const std::string title = Core::JavaRuntimeLabel(jdk);
                const Core::JdkSecurityGuidance guidance = Core::JdkSecurityUpdateGuidance(jdk);
                std::string body = jdk.JavaHome;
                if (!jdk.IsValid) {
                    body = Platform::TrFormat("Older than JDK {0}. {1}", std::to_string(Core::JDK_MINIMUM_MAJOR), jdk.JavaHome);
                } else if (!guidance.UpdateName.empty()) {
                    body = Platform::TrFormat("Missing the {0}. {1}", guidance.UpdateName, jdk.JavaHome);
                }
                const std::string id = Platform::StrConcat("##prefs_jdk_", std::to_string(index));
                if (JdkChoiceCard(id.c_str(), title.c_str(), body.c_str(), width, selected, jdk.IsValid)) {
                    UseListedJdk(context, jdk, jdkPathBuffer, bufferSize);
                }
            }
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
            if (!jdk.IsFound) {
                StatusMessage(Tone::Negative, Platform::Tr("No JDK found at this location."));
                return;
            }

            const char *version = jdk.VersionString.empty() ? Platform::Tr("Java") : jdk.VersionString.c_str();
            if (const Core::JdkSecurityGuidance guidance = Core::JdkSecurityUpdateGuidance(jdk); !guidance.Message.empty()) {
                StatusMessage(Tone::Warning, guidance.Message.c_str());
                if (ImGui::TextLink(Platform::Tr("Download Java..."))) {
                    Platform::OpenUrl(Core::JAVA_JDK21_DOWNLOAD_URL);
                }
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

    void RequestPreferencesJavaScan() {
        InstalledJdkCatalog &catalog = InstalledJdks();
        if (catalog.Scan.valid()) {
            return;
        }
        catalog.Loaded = false;
        catalog.Scan = std::async(std::launch::async, [] {
            return Core::ListInstalledJdks(App::LoadAppConfig().Environment->JdkPath.value());
        });
    }

    void PollPreferencesJavaSection(Context &context) {
        PollInstalledJdkScan();
        PollJdkPathJob(context);
    }

    void BuildPreferencesJavaSection(Context &context, char *jdkPathBuffer, const size_t bufferSize) {
        if (const std::optional<std::string> &pending = PendingJdkPath()) {
            CopyToBuffer(jdkPathBuffer, bufferSize, *pending);
            PendingJdkPath().reset();
        }

        PreferencesSectionHeader(
            Platform::Tr("Java (JDK)"),
            Platform::Tr("The Android command-line tools (avdmanager, sdkmanager) run on Java and require JDK 17 or newer. Point CoreDeck at a compatible JDK if your system default is older.")
        );

        ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_PRIMARY));
        ImGui::TextUnformatted(Platform::Tr("Currently used"));
        ImGui::PopStyleColor();
        if (context.Host.Jdk.IsFound) {
            JdkStatus(context.Host.Jdk);
            ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_SUBTLE));
            ImGui::TextWrapped("%s", context.Host.Jdk.JavaHome.c_str());
            ImGui::PopStyleColor();
        } else {
            StatusMessage(
                Tone::Warning,
                Platform::Tr("No JDK detected. The command-line tools will use whatever 'java' is on your PATH.")
            );
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        InstalledJdkList(context, jdkPathBuffer, bufferSize);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const std::string pathStr = PathPicker(
            "##JdkPrefs",
            Platform::Tr("JDK home"),
            Platform::Tr("Path to a JDK home directory"),
            Platform::Tr("Select JDK home directory"),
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

        const bool matchesActive =
            context.Host.Jdk.IsFound && Core::SameJdkHome(pathStr, context.Host.Jdk.JavaHome);
        if (pathStr.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_SUBTLE));
            ImGui::TextUnformatted(Platform::Tr("Leave empty to auto-detect from JAVA_HOME or standard install paths."));
            ImGui::PopStyleColor();
        } else if (!binExists) {
            StatusMessage(Tone::Negative, Platform::Tr("No 'bin/java' found in this directory."));
        } else if (matchesActive) {
            ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_SUBTLE));
            ImGui::TextUnformatted(Platform::Tr("This is the JDK CoreDeck is using."));
            ImGui::PopStyleColor();
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, HexColor(Colors::TEXT_SUBTLE));
            ImGui::TextUnformatted(Platform::Tr("Click Apply to validate the Java version and use this JDK."));
            ImGui::PopStyleColor();
        }

        ImGui::Spacing();
        ImGui::Spacing();

        const JdkPathJob &pathJob = PathJob();
        const bool pathBusy = pathJob.Future.valid();
        const bool applyingPath = pathBusy && pathJob.Action == JdkPathAction::Apply;
        const bool discoveringPath = pathBusy && pathJob.Action == JdkPathAction::Discover;

        if (PrimaryButton(Platform::Tr("Apply JDK Path"), (!pathBusy && binExists) || applyingPath, ImVec2(0, 0), applyingPath)) {
            App::UpdateAppConfig([&](App::AppConfig &config) { config.Environment->JdkPath = pathStr; });
            StartJdkPathJob(JdkPathAction::Apply, context.Host.Sdk);
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && !binExists) {
            ImGui::SetTooltip("%s", Platform::Tr("Choose a directory that contains bin/java before applying."));
        }

        ImGui::SameLine();
        if (PrimaryButton(Platform::Tr("Use Default Discovery"), !pathBusy || discoveringPath, ImVec2(0, 0), discoveringPath)) {
            App::UpdateAppConfig([](App::AppConfig &config) { config.Environment->JdkPath.value().clear(); });
            StartJdkPathJob(JdkPathAction::Discover, context.Host.Sdk);
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", Platform::Tr("Forget the saved JDK and detect it from JAVA_HOME / standard paths."));
        }
    }
}
