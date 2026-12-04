//
// Created by AbdulMuaz Aqeel on 15/04/2026.
//

#include <algorithm>
#include <chrono>
#include <future>
#include <vector>

#include "imgui.h"
#include "imgui_internal.h"

#include "gui/sdk/onboarding_screen.h"
#include "app/file_dialog.h"
#include "core/sdk/jdk.h"
#include "core/sdk/sdk.h"
#include "core/sdk/sdk_bootstrap.h"
#include "gui/shell/application.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"

#include "app/app_config.h"
#include "platform/build_info.h"
#include "platform/i18n.h"
#include "platform/desktop.h"
#include "platform/files.h"
#include "platform/strings.h"

namespace CoreDeck::Gui {
    namespace {
        enum class Step : uint8_t {
            Welcome,
            SdkChoice,
            SdkLocate,
            SdkJdkSelect,
            SdkInstallRoot,
            SdkInstallTools,
            SdkInstallJdk,
            SdkInstalling,
            SdkInstallFailed,
        };

        enum class InstallMode : uint8_t {
            Full,
            CommandLineTools,
            BuildTools,
            PlatformTools,
        };

        struct WizardState {
            Step CurrentStep = Step::Welcome;
            bool ReturnToMainOnCancel = false;
            InstallMode Mode = InstallMode::Full;
            char SdkPathBuffer[1024] = {};
            char InstallRootBuffer[1024] = {};
            char JdkPathBuffer[1024] = {};
            bool AcceptSdkLicense = false;
            bool Initialized = false;
            bool JdksLoaded = false;
            std::vector<Core::JdkInfo> InstalledJdks;
            std::future<std::vector<Core::JdkInfo>> JdkScan;
        };

        WizardState &Wizard() {
            static WizardState state;
            return state;
        }

        void ReturnToMain(Context &context);

        bool ExistingSdkInstall() {
            return Wizard().Mode != InstallMode::Full;
        }

        constexpr float WIZARD_COLUMN_PX = 560.0F;
        constexpr float WIZARD_PAD_PX = 12.0F;
        constexpr float WIZARD_ROUND_PX = 8.0F;

        ImVec4 WizardHeadingColor() {
            return IsLightColorScheme() ? HexColor(Colors::TEXT_PRIMARY) : HexColor(Colors::WHITE);
        }

        ImVec4 WizardLabelColor() {
            return IsLightColorScheme() ? HexColor(Colors::TEXT_MUTED) : HexColor("#8E8E93");
        }

        float g_WizardColumnWidth = -1.0F;
        float g_WizardInnerWidth = -1.0F;

        float WizardColumnWidth() {
            if (g_WizardColumnWidth > 0.0F) {
                return g_WizardColumnWidth;
            }
            const float maxWidth = WIZARD_COLUMN_PX * GetDpiScale();
            return std::min(maxWidth, std::max(1.0F, ImGui::GetContentRegionAvail().x));
        }

        float WizardContentWidth() {
            if (g_WizardInnerWidth > 0.0F) {
                return g_WizardInnerWidth;
            }
            return std::max(1.0F, ImGui::GetContentRegionAvail().x);
        }

        void PlaceWizardColumn(const float contentHeight) {
            const float offset = (ImGui::GetContentRegionAvail().y - contentHeight) * 0.5F;
            if (offset > 0.0F) {
                ImGui::Dummy(ImVec2(0.0F, offset));
            }
            const float width = WizardColumnWidth();
            ImGui::SetCursorPosX((ImGui::GetWindowWidth() - width) * 0.5F);
        }

        struct WizardPanel {
            ImVec2 Origin;
            float Width = 0.0F;
            float Pad = 0.0F;
            float Rounding = 0.0F;
            bool Framed = false;
        };

        void BeginWizardPanel(const char *id, WizardPanel &panel, const bool framed) {
            const float dpi = GetDpiScale();
            panel.Width = WizardColumnWidth();
            panel.Pad = framed ? WIZARD_PAD_PX * dpi : 0.0F;
            panel.Rounding = WIZARD_ROUND_PX * dpi;
            panel.Framed = framed;
            g_WizardInnerWidth = std::max(1.0F, panel.Width - (panel.Pad * 2.0F));

            ImGui::PushID(id);
            if (framed) {
                ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, panel.Rounding);
                ImDrawList *drawList = ImGui::GetWindowDrawList();
                drawList->ChannelsSplit(2);
                drawList->ChannelsSetCurrent(1);
            }

            ImGui::BeginGroup();
            ImGuiWindow *window = ImGui::GetCurrentWindow();
            panel.Origin = window->DC.CursorPos;
            window->DC.CursorPos.x += panel.Pad;
            window->DC.CursorPos.y += panel.Pad;
            window->DC.Indent.x += panel.Pad;
        }

        void EndWizardPanel(const WizardPanel &panel) {
            ImGuiWindow *window = ImGui::GetCurrentWindow();
            window->DC.Indent.x -= panel.Pad;
            window->DC.CursorMaxPos.x = ImMax(window->DC.CursorMaxPos.x, panel.Origin.x + panel.Width);
            window->DC.CursorMaxPos.y += panel.Pad;
            ImGui::EndGroup();

            if (panel.Framed) {
                const ImVec2 cardMin = panel.Origin;
                const ImVec2 cardMax(panel.Origin.x + panel.Width, ImGui::GetItemRectMax().y);
                ImDrawList *drawList = ImGui::GetWindowDrawList();
                drawList->ChannelsSetCurrent(0);
                drawList->AddRectFilled(cardMin, cardMax, ImGui::GetColorU32(HexColor(Colors::SURFACE1)), panel.Rounding);
                drawList->AddRect(
                    cardMin,
                    cardMax,
                    ImGui::GetColorU32(HexColor(Colors::BORDER_SUBTLE)),
                    panel.Rounding,
                    0,
                    1.0F
                );
                drawList->ChannelsMerge();
                ImGui::PopStyleVar();
            }

            g_WizardInnerWidth = -1.0F;
            ImGui::PopID();
        }

        void WizardSeparator(const float width) {
            const float thickness = ImMax(ImGui::GetStyle().SeparatorSize, 1.0F);
            const ImVec2 pos = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddLine(
                ImVec2(pos.x, pos.y + (thickness * 0.5F)),
                ImVec2(pos.x + width, pos.y + (thickness * 0.5F)),
                ImGui::GetColorU32(ImGuiCol_Separator),
                thickness
            );
            ImGui::Dummy(ImVec2(width, thickness));
        }

        // Auto-resize children take their height from the previous frame, so a step's first
        // appearance is placed with a guess and then snaps. Measure off-screen this frame instead.
        template<typename Draw>
        float MeasureWizardContent(const Draw &draw) {
            ImGuiWindow *window = ImGui::GetCurrentWindow();
            const ImVec2 cursorPos = window->DC.CursorPos;
            const ImVec2 cursorMax = window->DC.CursorMaxPos;
            const ImVec2 idealMax = window->DC.IdealMaxPos;
            const ImVec2 cursorPrev = window->DC.CursorPosPrevLine;
            const ImVec2 currLine = window->DC.CurrLineSize;
            const float currLineText = window->DC.CurrLineTextBaseOffset;
            const ImVec2 prevLine = window->DC.PrevLineSize;
            const float prevLineText = window->DC.PrevLineTextBaseOffset;
            const bool sameLine = window->DC.IsSameLine;
            const float indentX = window->DC.Indent.x;
            const bool setPos = window->DC.IsSetPos;

            window->DC.CursorPos.y = window->Pos.y - 100000.0F;

            ImGui::PushID("##wizard_measure");
            ImGui::BeginDisabled();
            ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.0F);
            draw();
            const float height = ImGui::GetItemRectSize().y;
            ImGui::PopStyleVar();
            ImGui::PopItemFlag();
            ImGui::EndDisabled();
            ImGui::PopID();

            window->DC.CursorPos = cursorPos;
            window->DC.CursorMaxPos = cursorMax;
            window->DC.IdealMaxPos = idealMax;
            window->DC.CursorPosPrevLine = cursorPrev;
            window->DC.CurrLineSize = currLine;
            window->DC.CurrLineTextBaseOffset = currLineText;
            window->DC.PrevLineSize = prevLine;
            window->DC.PrevLineTextBaseOffset = prevLineText;
            window->DC.IsSameLine = sameLine;
            window->DC.Indent.x = indentX;
            window->DC.IsSetPos = setPos;
            return height;
        }

        template<typename Draw>
        void PresentWizardStep(const Draw &draw) {
            const float maxWidth = WIZARD_COLUMN_PX * GetDpiScale();
            g_WizardColumnWidth = std::min(maxWidth, std::max(1.0F, ImGui::GetContentRegionAvail().x));
            const float contentHeight = MeasureWizardContent(draw);
            PlaceWizardColumn(contentHeight);
            draw();
            g_WizardColumnWidth = -1.0F;
        }

        void WizardHeading(const char *title, const char *subtitle, const float width) {
            ImGui::SetWindowFontScale(1.15F);
            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + width);
            ImGui::TextColored(WizardHeadingColor(), "%s", title);
            ImGui::SetWindowFontScale(1.0F);
            if (subtitle != nullptr && subtitle[0] != '\0') {
                ImGui::Spacing();
                ImGui::TextColored(WizardLabelColor(), "%s", subtitle);
            }
            ImGui::PopTextWrapPos();
        }

        bool SetupOptionCard(
            const char *id,
            const char *title,
            const char *body,
            const float width,
            const bool accent,
            const bool enabled
        ) {
            const float dpi = GetDpiScale();
            const float pad = WIZARD_PAD_PX * dpi;
            const float rounding = WIZARD_ROUND_PX * dpi;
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
            } else if (accent) {
                border = ImGui::GetColorU32(HexColor(Colors::POSITIVE));
                borderPx = 1.5F * dpi;
            } else if (hovered) {
                border = ImGui::GetColorU32(HexColor(Colors::BORDER_HOVER));
            }
            drawList->AddRectFilled(origin, cardMax, fill, rounding);
            drawList->AddRect(origin, cardMax, border, rounding, 0, borderPx);

            const float textAlpha = enabled ? 1.0F : 0.45F;
            ImVec4 titleColor = WizardHeadingColor();
            ImVec4 bodyColor = WizardLabelColor();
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

        bool WizardPathField(
            const char *id,
            const char *label,
            const char *hint,
            const char *dialogTitle,
            char *buffer,
            const size_t bufferSize
        ) {
            ImGui::TextColored(WizardLabelColor(), "%s", label);
            ImGui::Spacing();

            const char *browseText = Platform::Tr("Browse...");
            const std::string browseLabel = Platform::StrConcat(browseText, "##", id);
            const float browseWidth = std::max(
                Em(11.0F),
                ImGui::CalcTextSize(browseText).x + (ImGui::GetStyle().FramePadding.x * 2.0F)
            );
            const float spacing = ImGui::GetStyle().ItemSpacing.x;
            const float totalWidth = WizardContentWidth();
            ImGui::SetNextItemWidth(std::max(1.0F, totalWidth - browseWidth - spacing));
            ImGui::InputTextWithHint(id, hint, buffer, bufferSize);
            ImGui::SameLine();
            if (PrimaryButton(browseLabel.c_str(), true, ImVec2(browseWidth, 0))) {
                if (const auto picked = App::FileDialog::PickDirectory(dialogTitle, buffer)) {
                    CopyToBuffer(buffer, bufferSize, *picked);
                }
            }
            return buffer[0] != '\0';
        }

        Core::JdkInfo InspectTypedJdk(const std::string &javaHome) {
            static std::string cachedPath;
            static Core::JdkInfo cached;
            if (javaHome == cachedPath) {
                return cached;
            }
            cachedPath = javaHome;
            cached = javaHome.empty() ? Core::JdkInfo{} : Core::InspectJdk(javaHome);
            return cached;
        }

        void BeginJdkScan() {
            auto &wizard = Wizard();
            if (wizard.JdksLoaded || wizard.JdkScan.valid()) {
                return;
            }
            wizard.JdkScan = std::async(std::launch::async, [] {
                return Core::ListInstalledJdks(App::LoadAppConfig().Environment->JdkPath.value());
            });
        }

        bool PollJdkScan() {
            auto &wizard = Wizard();
            if (wizard.JdksLoaded) {
                return true;
            }
            if (!wizard.JdkScan.valid()) {
                return false;
            }
            if (wizard.JdkScan.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
                return false;
            }
            wizard.InstalledJdks = wizard.JdkScan.get();
            wizard.JdksLoaded = true;
            return true;
        }

        void UseInstalledJdk(Context &context, const Core::JdkInfo &jdk) {
            App::UpdateAppConfig([&](App::AppConfig &config) { config.Environment->JdkPath = jdk.JavaHome; });
            context.Host.Jdk = jdk;
            context.Host.Jdk.Source = Core::JdkSource::Override;
            Core::ApplyJdkToSdk(context.Host.Sdk, context.Host.Jdk);
            context.Host.SyncSdk();
            CopyToBuffer(Wizard().JdkPathBuffer, sizeof(Wizard().JdkPathBuffer), context.Host.Jdk.JavaHome);
        }

        bool JavaChoices(Context &context) {
            if (!PollJdkScan()) {
                BeginJdkScan();
                const float width = WizardContentWidth();
                ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + width);
                ImGui::TextColored(WizardLabelColor(), "%s", Platform::Tr("Looking for installed JDKs..."));
                ImGui::PopTextWrapPos();
                ImGui::Dummy(ImVec2(0.0F, 8.0F * GetDpiScale()));
                return false;
            }

            const float width = WizardContentWidth();
            bool anyValid = false;
            for (const auto &jdk: Wizard().InstalledJdks) {
                anyValid = anyValid || jdk.IsValid;
                const bool selected = jdk.IsValid && Core::SameJdkHome(jdk.JavaHome, context.Host.Jdk.JavaHome);
                const std::string title = Core::JavaRuntimeLabel(jdk);
                const Core::JdkSecurityGuidance guidance = Core::JdkSecurityUpdateGuidance(jdk);
                std::string body = jdk.JavaHome;
                if (!jdk.IsValid) {
                    body = Platform::TrFormat("Older than JDK {0}. {1}", std::to_string(Core::JDK_MINIMUM_MAJOR), jdk.JavaHome);
                } else if (!guidance.UpdateName.empty()) {
                    body = Platform::TrFormat("Missing the {0}. {1}", guidance.UpdateName, jdk.JavaHome);
                }
                const std::string id = Platform::StrConcat("##jdk_", jdk.JavaHome);
                if (SetupOptionCard(id.c_str(), title.c_str(), body.c_str(), width, selected, jdk.IsValid)) {
                    UseInstalledJdk(context, jdk);
                }
                ImGui::Dummy(ImVec2(0.0F, 8.0F * GetDpiScale()));
            }

            if (!anyValid) {
                ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + width);
                const std::string message = Platform::TrFormat(
                    "No JDK was found. Install JDK {0} separately, then come back to this step.",
                    std::to_string(Core::JDK_RECOMMENDED_MAJOR)
                );
                StatusMessage(Tone::Negative, message.c_str());
                ImGui::PopTextWrapPos();
                if (ImGui::TextLink(Platform::Tr("Download Java..."))) {
                    Platform::OpenUrl(Core::JAVA_JDK21_DOWNLOAD_URL);
                }
                ImGui::Dummy(ImVec2(0.0F, 8.0F * GetDpiScale()));
            }

            return context.Host.Jdk.IsFound && context.Host.Jdk.IsValid;
        }

        void CommitSdkPath(Context &context, const std::string &sdkPath) {
            App::UpdateAppConfig([&](App::AppConfig &config) { config.Environment->SdkPath = sdkPath; });
            App::UpdateAppConfig([](App::AppConfig &config) { config.Preferences->OnboardingInitialized = true; });

            context.Host.Sdk = Core::DetectAndroidSdk(App::LoadAppConfig().Environment->SdkPath.value());
            context.Host.Jdk = Core::DetectJdk(App::LoadAppConfig().Environment->JdkPath.value());
            Core::ApplyJdkToSdk(context.Host.Sdk, context.Host.Jdk);
            context.Host.SyncSdk();

            RefreshAvds(context);
            context.Shell.CurrentScreen = Screen::Main;
            Wizard().CurrentStep = Step::Welcome;
            Wizard().ReturnToMainOnCancel = false;
        }

        void StartBootstrap(Context &context, const std::string &installRoot) {
            auto &work = context.Shell.SdkBootstrap;

            work.Plan = Core::BootstrapPlan{.InstallRoot = installRoot};
            switch (Wizard().Mode) {
                case InstallMode::BuildTools:
                    work.Plan.Packages = {Core::BOOTSTRAP_BUILD_TOOLS_PACKAGE};
                    work.Plan.UseExistingCmdlineTools = true;
                    break;
                case InstallMode::PlatformTools:
                    work.Plan.Packages = {"platform-tools"};
                    work.Plan.UseExistingCmdlineTools = true;
                    break;
                case InstallMode::CommandLineTools:
                    work.Plan.Packages.clear();
                    break;
                case InstallMode::Full:
                    break;
            }
            work.Progress = std::make_shared<Core::BootstrapProgressData>();
            work.LastError = Core::BootstrapError::None;
            work.LastErrorDetail.clear();
            work.Busy = true;

            work.Future = std::async(
                std::launch::async,
                [plan = work.Plan, jdk = context.Host.Jdk, progress = work.Progress] {
                    return Core::BootstrapAndroidSdk(plan, jdk, progress);
                }
            );
        }

        void WelcomeStep() {
            WizardPanel panel;
            BeginWizardPanel("##welcome", panel, true);

            const float dpi = GetDpiScale();
            const float innerWidth = WizardContentWidth();
            ImGui::TextColored(WizardLabelColor(), "%s", Platform::BuildInfo::TITLE);
            ImGui::Dummy(ImVec2(0.0F, 4.0F * dpi));
            WizardHeading(Platform::Tr("Welcome!"), Platform::Tr("Your Android emulator command center."), innerWidth);

            ImGui::Dummy(ImVec2(0.0F, 12.0F * dpi));
            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + innerWidth);
            ImGui::TextColored(
                WizardLabelColor(),
                "%s",
                Platform::Tr("CoreDeck helps you manage Android emulators faster and cleaner than the default tooling.")
            );
            ImGui::PopTextWrapPos();

            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
            WizardSeparator(innerWidth);
            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));

            const float startWidth = ImGui::CalcTextSize(Platform::Tr("Get Started")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (24.0F * dpi);
            const float rowStart = ImGui::GetCursorPosX();
            ImGui::SetCursorPosX(rowStart + innerWidth - startWidth);
            if (PositiveButton(Platform::Tr("Get Started"), true, ImVec2(startWidth, 0))) {
                Wizard().AcceptSdkLicense = false;
                Wizard().CurrentStep = Step::SdkChoice;
            }

            EndWizardPanel(panel);
        }

        void BuildWelcomeStep() {
            PresentWizardStep(WelcomeStep);
        }

        void SdkChoiceStep(Context &context) {
            WizardPanel panel;
            BeginWizardPanel("##sdk_choice", panel, false);

            const float width = WizardContentWidth();
            WizardHeading(
                Platform::Tr("Set up the Android SDK"),
                Platform::Tr("CoreDeck runs the official emulator, avdmanager, and sdkmanager tools."),
                width
            );

            ImGui::Dummy(ImVec2(0.0F, 8.0F * GetDpiScale()));

            const bool platformSupported = !Core::GetBundledCmdlineToolsRelease().DownloadUrl.empty();
            if (SetupOptionCard(
                    "##install_sdk",
                    Platform::Tr("Install Android SDK Automatically"),
                    platformSupported
                        ? Platform::Tr("Downloads Google's official command-line tools, platform-tools, build-tools, and emulator.")
                        : Platform::Tr("Google does not publish command-line tools for this platform."),
                    width,
                    platformSupported,
                    platformSupported
                )) {
                Wizard().Mode = InstallMode::Full;
                Wizard().CurrentStep = Step::SdkJdkSelect;
            }

            ImGui::Dummy(ImVec2(0.0F, 8.0F * GetDpiScale()));

            if (SetupOptionCard(
                    "##use_existing_sdk",
                    Platform::Tr("Use Existing Android SDK"),
                    Platform::Tr("Point CoreDeck to an existing SDK directory (e.g., Android Studio installation)."),
                    width,
                    false,
                    true
                )) {
                Wizard().CurrentStep = Step::SdkLocate;
            }

            ImGui::Dummy(ImVec2(0.0F, 16.0F * GetDpiScale()));

            {
                StyleVar rounding;
                rounding.Push(ImGuiStyleVar_FrameRounding, WIZARD_ROUND_PX * GetDpiScale());
                if (PrimaryButton(Platform::Tr("Back"), true, ImVec2(Em(10.0F), 0))) {
                    if (Wizard().ReturnToMainOnCancel) {
                        Wizard().ReturnToMainOnCancel = false;
                        Wizard().CurrentStep = Step::Welcome;
                        context.Shell.CurrentScreen = Screen::Main;
                    } else {
                        Wizard().CurrentStep = Step::Welcome;
                    }
                }
            }

            EndWizardPanel(panel);
        }

        void BuildSdkChoiceStep(Context &context) {
            BeginJdkScan();
            PresentWizardStep([&] { SdkChoiceStep(context); });
        }

        void SdkLocateStep(Context &context) {
            WizardPanel panel;
            BeginWizardPanel("##sdk_locate", panel, true);

            const float dpi = GetDpiScale();
            const float innerWidth = WizardContentWidth();
            WizardHeading(
                Platform::Tr("Locate your Android SDK"),
                Platform::Tr("Choose the folder that contains emulator, avdmanager, and your system images."),
                innerWidth
            );

            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
            WizardPathField(
                "##sdk_path",
                Platform::Tr("SDK location"),
                Platform::Tr("e.g. /Users/you/Library/Android/sdk"),
                Platform::Tr("Select your Android SDK folder"),
                Wizard().SdkPathBuffer,
                sizeof(Wizard().SdkPathBuffer)
            );

            const std::string currentPath = Wizard().SdkPathBuffer;
            const bool isValid = Core::ValidateSdkPath(currentPath);
            ImGui::Dummy(ImVec2(0.0F, 12.0F * dpi));
            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + innerWidth);
            if (currentPath.empty()) {
                StatusMessage(
                    Tone::Info,
                    Platform::Tr("Choose the folder containing your Android SDK (cmdline-tools, emulator, platform-tools, and so on).")
                );
            } else if (isValid) {
                StatusMessage(
                    Tone::Positive,
                    Platform::Tr("Looks good. Found the Android emulator at this location.")
                );
            } else {
                StatusMessage(
                    Tone::Negative,
                    Platform::Tr("Couldn't find the Android emulator here. Make sure this is your SDK root folder.")
                );
            }
            ImGui::PopTextWrapPos();

            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
            WizardSeparator(innerWidth);
            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));

            const float backWidth = ImGui::CalcTextSize(Platform::Tr("Back")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (24.0F * dpi);
            const float continueWidth = ImGui::CalcTextSize(Platform::Tr("Continue")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (24.0F * dpi);
            const float rowStart = ImGui::GetCursorPosX();
            if (PrimaryButton(Platform::Tr("Back"), true, ImVec2(backWidth, 0))) {
                Wizard().CurrentStep = Step::SdkChoice;
            }
            ImGui::SameLine();
            ImGui::SetCursorPosX(rowStart + innerWidth - continueWidth);
            if (PositiveButton(Platform::Tr("Continue"), isValid, ImVec2(continueWidth, 0))) {
                CommitSdkPath(context, currentPath);
            }

            EndWizardPanel(panel);
        }

        void BuildSdkLocateStep(Context &context) {
            PresentWizardStep([&] { SdkLocateStep(context); });
        }

        void SdkJdkSelectStep(Context &context) {
            WizardPanel panel;
            BeginWizardPanel("##sdk_jdk_select", panel, true);

            const float dpi = GetDpiScale();
            const float innerWidth = WizardContentWidth();
            const std::string jdkSubtitle = Platform::TrFormat(
                "The Android command-line tools run on Java. JDK {0} is recommended.",
                std::to_string(Core::JDK_RECOMMENDED_MAJOR)
            );
            WizardHeading(Platform::Tr("Select a JDK"), jdkSubtitle.c_str(), innerWidth);
            ImGui::Dummy(ImVec2(0.0F, 12.0F * dpi));

            const bool hasJdk = JavaChoices(context);

            WizardSeparator(innerWidth);
            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));

            const float backWidth = ImGui::CalcTextSize(Platform::Tr("Back")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (24.0F * dpi);
            const float continueWidth = ImGui::CalcTextSize(Platform::Tr("Continue")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (24.0F * dpi);
            const float rowStart = ImGui::GetCursorPosX();
            if (PrimaryButton(Platform::Tr("Back"), true, ImVec2(backWidth, 0))) {
                Wizard().CurrentStep = Step::SdkChoice;
            }
            ImGui::SameLine();
            ImGui::SetCursorPosX(rowStart + innerWidth - continueWidth);
            if (PositiveButton(Platform::Tr("Continue"), hasJdk, ImVec2(continueWidth, 0))) {
                Wizard().CurrentStep = Step::SdkInstallRoot;
            }

            EndWizardPanel(panel);
        }

        void BuildSdkJdkSelectStep(Context &context) {
            PresentWizardStep([&] { SdkJdkSelectStep(context); });
        }

        void DiskRequirement(const std::string &text, const float width) {
            const float dpi = GetDpiScale();
            const float pad = WIZARD_PAD_PX * dpi;
            const float rounding = WIZARD_ROUND_PX * dpi;
            const float textWidth = std::max(1.0F, width - (pad * 2.0F));
            const ImVec2 textSize = ImGui::CalcTextSize(text.c_str(), nullptr, false, textWidth);
            const float boxHeight = pad + textSize.y + pad;
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            const ImVec2 boxMax(origin.x + width, origin.y + boxHeight);

            ImDrawList *drawList = ImGui::GetWindowDrawList();
            drawList->AddRectFilled(
                origin,
                boxMax,
                ImGui::GetColorU32(HexColor(IsLightColorScheme() ? Colors::SURFACE2 : Colors::SURFACE0)),
                rounding
            );
            drawList->AddRect(origin, boxMax, ImGui::GetColorU32(HexColor(Colors::BORDER_SUBTLE)), rounding);
            drawList->AddText(
                ImGui::GetFont(),
                ImGui::GetFontSize(),
                ImVec2(origin.x + pad, origin.y + pad),
                ImGui::GetColorU32(WizardLabelColor()),
                text.c_str(),
                nullptr,
                textWidth
            );
            ImGui::Dummy(ImVec2(width, boxHeight));
        }

        void SdkInstallRootStep(Context &context) {
            WizardPanel panel;
            BeginWizardPanel("##sdk_install_card", panel, true);

            const Core::CmdlineToolsRelease release = Core::GetBundledCmdlineToolsRelease();
            const float dpi = GetDpiScale();
            const float innerWidth = WizardContentWidth();

            WizardHeading(Platform::Tr("Install Android SDK"), nullptr, innerWidth);

            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
            const bool hasRoot = WizardPathField(
                "##install_root",
                Platform::Tr("Install Location"),
                Platform::Tr("SDK install folder"),
                Platform::Tr("Select where the Android SDK should be installed"),
                Wizard().InstallRootBuffer,
                sizeof(Wizard().InstallRootBuffer)
            );

            ImGui::Dummy(ImVec2(0.0F, 12.0F * dpi));
            const std::string diskLine = Platform::StrConcat(
                Icons::HARD_DRIVE,
                "  ",
                Platform::TrFormat(
                    "Download: ~{0}  |  Free Space Recommended: {1}",
                    Platform::FormatFileSize(release.DownloadSize),
                    Platform::FormatFileSize(Core::BOOTSTRAP_REQUIRED_BYTES)
                )
            );
            DiskRequirement(diskLine, innerWidth);

            ImGui::Dummy(ImVec2(0.0F, 12.0F * dpi));
            SubtitledCheckbox(
                "##accept_sdk_license",
                &Wizard().AcceptSdkLicense,
                Platform::Tr("I accept the Android SDK Terms and Conditions")
            );
            if (ImGui::TextLink(Platform::Tr("View License Terms..."))) {
                Platform::OpenUrl(Core::SDK_LICENSE_URL);
            }

            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
            WizardSeparator(innerWidth);
            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));

            const float backWidth = ImGui::CalcTextSize(Platform::Tr("Back")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (24.0F * dpi);
            const float agreeWidth = ImGui::CalcTextSize(Platform::Tr("Agree & Install")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (8.0F * dpi);
            const float rowStart = ImGui::GetCursorPosX();
            if (PrimaryButton(Platform::Tr("Back"), true, ImVec2(backWidth, 0))) {
                Wizard().CurrentStep = Step::SdkJdkSelect;
            }
            ImGui::SameLine();
            ImGui::SetCursorPosX(rowStart + innerWidth - agreeWidth);
            const bool hasJdk = context.Host.Jdk.IsFound && context.Host.Jdk.IsValid;
            const bool canInstall = Wizard().AcceptSdkLicense && hasRoot && hasJdk && !release.DownloadUrl.empty();
            if (PositiveButton(Platform::Tr("Agree & Install"), canInstall, ImVec2(agreeWidth, 0))) {
                StartBootstrap(context, Wizard().InstallRootBuffer);
                Wizard().CurrentStep = Step::SdkInstalling;
            }

            EndWizardPanel(panel);
        }

        void BuildSdkInstallRootStep(Context &context) {
            PresentWizardStep([&] { SdkInstallRootStep(context); });
        }

        void SdkInstallJdkStep(Context &context) {
            WizardPanel panel;
            BeginWizardPanel("##sdk_install_jdk", panel, true);

            const float dpi = GetDpiScale();
            const float innerWidth = WizardContentWidth();
            const std::string jdkSubtitle = Platform::TrFormat(
                "Choose a JDK {0} or newer so CoreDeck can run sdkmanager and avdmanager.",
                std::to_string(Core::JDK_MINIMUM_MAJOR)
            );
            WizardHeading(Platform::Tr("Select a JDK folder"), jdkSubtitle.c_str(), innerWidth);

            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
            WizardPathField(
                "##jdk_home",
                Platform::Tr("JDK location"),
                Platform::Tr("Path to a JDK 17+ installation"),
                Platform::Tr("Select a JDK directory"),
                Wizard().JdkPathBuffer,
                sizeof(Wizard().JdkPathBuffer)
            );

            const std::string javaHome = Wizard().JdkPathBuffer;
            const Core::JdkInfo candidate = InspectTypedJdk(javaHome);
            ImGui::Dummy(ImVec2(0.0F, 12.0F * dpi));
            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + innerWidth);
            if (javaHome.empty()) {
                StatusMessage(
                    Tone::Info,
                    Platform::Tr("Pick the folder that contains bin/java. Android Studio ships one under its jbr folder.")
                );
            } else if (!candidate.IsFound) {
                StatusMessage(Tone::Negative, Platform::Tr("No Java runtime was found in this folder."));
            } else if (!candidate.IsValid) {
                const std::string message = Platform::TrFormat(
                    "Found {0}, which is older than JDK {1}.",
                    candidate.VersionString,
                    std::to_string(Core::JDK_MINIMUM_MAJOR)
                );
                StatusMessage(Tone::Negative, message.c_str());
            } else if (const Core::JdkSecurityGuidance guidance = Core::JdkSecurityUpdateGuidance(candidate); !guidance.Message.empty()) {
                StatusMessage(Tone::Warning, guidance.Message.c_str());
                if (ImGui::TextLink(Platform::Tr("Download Java..."))) {
                    Platform::OpenUrl(Core::JAVA_JDK21_DOWNLOAD_URL);
                }
            } else {
                const std::string message = Platform::TrFormat("Found {0}.", candidate.VersionString);
                StatusMessage(Tone::Positive, message.c_str());
            }
            ImGui::PopTextWrapPos();

            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
            WizardSeparator(innerWidth);
            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));

            const float backWidth = ImGui::CalcTextSize(Platform::Tr("Back")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (24.0F * dpi);
            const float useWidth = ImGui::CalcTextSize(Platform::Tr("Use this JDK")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (24.0F * dpi);
            const float rowStart = ImGui::GetCursorPosX();
            if (PrimaryButton(Platform::Tr("Back"), true, ImVec2(backWidth, 0))) {
                Wizard().CurrentStep = ExistingSdkInstall() ? Step::SdkInstallTools : Step::SdkInstallRoot;
            }
            ImGui::SameLine();
            ImGui::SetCursorPosX(rowStart + innerWidth - useWidth);
            if (PositiveButton(Platform::Tr("Use this JDK"), candidate.IsValid, ImVec2(useWidth, 0))) {
                App::UpdateAppConfig([&](App::AppConfig &config) { config.Environment->JdkPath = javaHome; });
                context.Host.Jdk = candidate;
                context.Host.Jdk.Source = Core::JdkSource::Override;
                Core::ApplyJdkToSdk(context.Host.Sdk, context.Host.Jdk);
                context.Host.SyncSdk();
                Wizard().CurrentStep = ExistingSdkInstall() ? Step::SdkInstallTools : Step::SdkInstallRoot;
            }

            EndWizardPanel(panel);
        }

        void BuildSdkInstallJdkStep(Context &context) {
            PresentWizardStep([&] { SdkInstallJdkStep(context); });
        }

        void BuildSdkInstallingStep(Context &context) {
            auto &work = context.Shell.SdkBootstrap;

            if (work.Future.valid() &&
                work.Future.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
                const bool succeeded = work.Future.get();
                work.Busy = false;

                if (work.Progress) {
                    const std::scoped_lock lock(work.Progress->Mutex);
                    work.LastError = work.Progress->Error;
                    work.LastErrorDetail = work.Progress->ErrorDetail;
                }

                if (succeeded) {
                    CommitSdkPath(context, work.Plan.InstallRoot);
                    return;
                }
                Wizard().CurrentStep = Step::SdkInstallFailed;
                return;
            }

            Core::BootstrapStage stage = Core::BootstrapStage::Preparing;
            float percent = 0.0F;
            std::string status;
            std::string detail;
            if (work.Progress) {
                const std::scoped_lock lock(work.Progress->Mutex);
                stage = work.Progress->Stage;
                percent = work.Progress->Percent;
                status = work.Progress->StatusText;
                detail = work.Progress->DetailText;
            }

            bool cancelRequested = false;
            if (work.Progress) {
                const std::scoped_lock lock(work.Progress->Mutex);
                cancelRequested = work.Progress->CancelRequested;
            }

            const char *installTitle = Platform::Tr("Installing the Android SDK");
            switch (Wizard().Mode) {
                case InstallMode::BuildTools:
                    installTitle = Platform::Tr("Installing build-tools");
                    break;
                case InstallMode::PlatformTools:
                    installTitle = Platform::Tr("Installing platform-tools");
                    break;
                case InstallMode::CommandLineTools:
                    installTitle = Platform::Tr("Installing command-line tools");
                    break;
                case InstallMode::Full:
                    break;
            }

            const TaskProgress task{
                .Title = installTitle,
                .Subtitle = cancelRequested ? Platform::Tr("Cancelling...") : Core::BootstrapStageLabel(stage),
                .Fraction = percent,
                .Status = status.empty() ? nullptr : status.c_str(),
                .Detail = detail.empty() ? nullptr : detail.c_str(),
                .CancelLabel = cancelRequested ? Platform::Tr("Cancelling...") : Platform::Tr("Cancel"),
                .CancelSizingLabel = Platform::Tr("Cancelling..."),
                .CancelEnabled = !cancelRequested,
                .CenterVertically = true,
            };
            if (TaskProgressPanel(task)) {
                if (work.Progress) {
                    const std::scoped_lock lock(work.Progress->Mutex);
                    work.Progress->CancelRequested = true;
                }
            }
        }

        void SdkInstallFailedStep(Context &context) {
            WizardPanel panel;
            BeginWizardPanel("##sdk_install_failed", panel, true);

            const auto &work = context.Shell.SdkBootstrap;
            const float dpi = GetDpiScale();
            const float innerWidth = WizardContentWidth();
            WizardHeading(Platform::Tr("The installation didn't finish"), nullptr, innerWidth);

            ImGui::Dummy(ImVec2(0.0F, 12.0F * dpi));
            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + innerWidth);
            StatusMessage(Tone::Negative, Core::BootstrapErrorMessage(work.LastError));
            if (!work.LastErrorDetail.empty()) {
                ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
                ImGui::TextColored(WizardLabelColor(), "%s", work.LastErrorDetail.c_str());
            }
            ImGui::PopTextWrapPos();

            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
            WizardSeparator(innerWidth);
            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));

            const char *leftLabel = ExistingSdkInstall() ? Platform::Tr("Close") : Platform::Tr("Locate an SDK instead");
            const float leftWidth = ImGui::CalcTextSize(leftLabel).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (24.0F * dpi);
            const float tryWidth = ImGui::CalcTextSize(Platform::Tr("Try again")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (24.0F * dpi);
            const float rowStart = ImGui::GetCursorPosX();
            if (PrimaryButton(leftLabel, true, ImVec2(leftWidth, 0))) {
                if (ExistingSdkInstall()) {
                    ReturnToMain(context);
                } else {
                    Wizard().CurrentStep = Step::SdkLocate;
                }
            }
            ImGui::SameLine();
            ImGui::SetCursorPosX(rowStart + innerWidth - tryWidth);
            if (PositiveButton(Platform::Tr("Try again"), true, ImVec2(tryWidth, 0))) {
                if (work.LastError == Core::BootstrapError::JdkRequired) {
                    if (ExistingSdkInstall()) {
                        Wizard().CurrentStep = Step::SdkInstallJdk;
                    } else {
                        Wizard().CurrentStep = Step::SdkJdkSelect;
                    }
                } else if (ExistingSdkInstall()) {
                    Wizard().CurrentStep = Step::SdkInstallTools;
                } else {
                    Wizard().CurrentStep = Step::SdkInstallRoot;
                }
            }

            EndWizardPanel(panel);
        }

        void BuildSdkInstallFailedStep(Context &context) {
            PresentWizardStep([&] { SdkInstallFailedStep(context); });
        }

        void ReturnToMain(Context &context) {
            Wizard().Mode = InstallMode::Full;
            Wizard().ReturnToMainOnCancel = false;
            Wizard().CurrentStep = Step::Welcome;
            context.Shell.CurrentScreen = Screen::Main;
        }

        void SdkInstallToolsStep(Context &context) {
            WizardPanel panel;
            BeginWizardPanel("##sdk_install_tools", panel, true);

            const bool buildToolsOnly = Wizard().Mode == InstallMode::BuildTools;
            const bool platformToolsOnly = Wizard().Mode == InstallMode::PlatformTools;
            const Core::CmdlineToolsRelease release = Core::GetBundledCmdlineToolsRelease();
            const bool usesSdkManager = buildToolsOnly || platformToolsOnly;
            const bool platformSupported = usesSdkManager
                                               ? !context.Host.Sdk.SdkManagerPath.empty()
                                               : !release.DownloadUrl.empty();
            const float dpi = GetDpiScale();
            const float innerWidth = WizardContentWidth();
            const Core::JdkInfo &jdk = context.Host.Jdk;

            const char *heading = Platform::Tr("Install command-line tools");
            const char *detail = Platform::Tr("avdmanager and sdkmanager are missing. CoreDeck will download Google's official tools into this SDK.");
            if (platformToolsOnly) {
                heading = Platform::Tr("Install platform-tools");
                detail = Platform::Tr("adb is missing or unusable. CoreDeck will install Google's official platform-tools into this SDK.");
            } else if (buildToolsOnly) {
                heading = Platform::Tr("Install build-tools");
                detail = Platform::Tr("aapt2, zipalign, or apksigner are missing. CoreDeck will install build-tools into this SDK so APK Analyzer and APK Signer can use them.");
            }
            WizardHeading(heading, detail, innerWidth);

            ImGui::Dummy(ImVec2(0.0F, 12.0F * dpi));
            ImGui::TextColored(WizardLabelColor(), "%s", Platform::Tr("SDK location"));
            ImGui::Dummy(ImVec2(0.0F, 4.0F * dpi));
            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + innerWidth);
            if (context.Host.Sdk.SdkPath.empty()) {
                StatusMessage(Tone::Negative, Platform::Tr("No SDK folder is selected."));
            } else {
                ImGui::TextColored(WizardHeadingColor(), "%s", context.Host.Sdk.SdkPath.c_str());
            }
            ImGui::PopTextWrapPos();

            if (!usesSdkManager) {
                ImGui::Dummy(ImVec2(0.0F, 12.0F * dpi));
                const std::string diskLine = Platform::StrConcat(
                    Icons::HARD_DRIVE,
                    "  ",
                    Platform::TrFormat("Download: ~{0}", Platform::FormatFileSize(release.DownloadSize))
                );
                DiskRequirement(diskLine, innerWidth);
            }

            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + innerWidth);
            ImGui::TextColored(
                WizardLabelColor(),
                "%s",
                Platform::Tr("The emulator and system images already in this folder are left in place.")
            );
            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
            if (jdk.IsFound && jdk.IsValid) {
                const std::string javaLine = Platform::TrFormat(
                    "Using {0}.",
                    jdk.VersionString.empty() ? jdk.JavaHome : jdk.VersionString
                );
                StatusMessage(Tone::Positive, javaLine.c_str());
            } else {
                const std::string message = Platform::TrFormat(
                    "A JDK {0} or newer is required. You'll be asked for one next.",
                    std::to_string(Core::JDK_MINIMUM_MAJOR)
                );
                StatusMessage(Tone::Negative, message.c_str());
            }
            if (!platformSupported) {
                ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
                StatusMessage(
                    Tone::Negative,
                    usesSdkManager
                        ? Platform::Tr("sdkmanager is not in this SDK. Install the command-line tools first.")
                        : Platform::Tr("Google does not publish command-line tools for this platform.")
                );
            }
            ImGui::PopTextWrapPos();

            ImGui::Dummy(ImVec2(0.0F, 12.0F * dpi));
            SubtitledCheckbox(
                "##accept_sdk_license",
                &Wizard().AcceptSdkLicense,
                Platform::Tr("I accept the Android SDK Terms and Conditions")
            );
            if (ImGui::TextLink(Platform::Tr("View License Terms..."))) {
                Platform::OpenUrl(Core::SDK_LICENSE_URL);
            }

            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));
            WizardSeparator(innerWidth);
            ImGui::Dummy(ImVec2(0.0F, 8.0F * dpi));

            const float cancelWidth = ImGui::CalcTextSize(Platform::Tr("Cancel")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (24.0F * dpi);
            const float agreeWidth = ImGui::CalcTextSize(Platform::Tr("Agree & Install")).x + (ImGui::GetStyle().FramePadding.x * 2.0F) + (8.0F * dpi);
            const float rowStart = ImGui::GetCursorPosX();
            if (PrimaryButton(Platform::Tr("Cancel"), true, ImVec2(cancelWidth, 0))) {
                ReturnToMain(context);
            }
            ImGui::SameLine();
            ImGui::SetCursorPosX(rowStart + innerWidth - agreeWidth);
            const bool canInstall = Wizard().AcceptSdkLicense && platformSupported && !context.Host.Sdk.SdkPath.empty();
            if (PositiveButton(Platform::Tr("Agree & Install"), canInstall, ImVec2(agreeWidth, 0))) {
                if (!jdk.IsFound || !jdk.IsValid) {
                    Wizard().CurrentStep = Step::SdkInstallJdk;
                } else {
                    StartBootstrap(context, context.Host.Sdk.SdkPath);
                    Wizard().CurrentStep = Step::SdkInstalling;
                }
            }

            EndWizardPanel(panel);
        }

        void BuildSdkInstallToolsStep(Context &context) {
            PresentWizardStep([&] { SdkInstallToolsStep(context); });
        }

        void EnsureInitialized(const Context &context) {
            if (Wizard().Initialized) {
                return;
            }

            if (!context.Host.Sdk.SdkPath.empty()) {
                CopyToBuffer(Wizard().SdkPathBuffer, sizeof(Wizard().SdkPathBuffer), context.Host.Sdk.SdkPath);
            }
            CopyToBuffer(
                Wizard().InstallRootBuffer,
                sizeof(Wizard().InstallRootBuffer),
                Core::GetAndroidSdkDefaultPath()
            );
            if (!context.Host.Jdk.JavaHome.empty()) {
                CopyToBuffer(Wizard().JdkPathBuffer, sizeof(Wizard().JdkPathBuffer), context.Host.Jdk.JavaHome);
            }
            Wizard().Initialized = true;
            BeginJdkScan();
        }
    }

    void OpenSdkSetupWizard(Context &context) {
        EnsureInitialized(context);
        Wizard().Mode = InstallMode::Full;
        Wizard().AcceptSdkLicense = false;
        Wizard().CurrentStep = Step::SdkChoice;
        Wizard().ReturnToMainOnCancel = true;
        context.Shell.CurrentScreen = Screen::Onboarding;
    }

    void OpenCmdlineToolsInstall(Context &context) {
        EnsureInitialized(context);
        Wizard().Mode = InstallMode::CommandLineTools;
        Wizard().AcceptSdkLicense = false;
        Wizard().ReturnToMainOnCancel = true;
        Wizard().CurrentStep = Step::SdkInstallTools;
        context.Shell.CurrentScreen = Screen::Onboarding;
    }

    void OpenBuildToolsInstall(Context &context) {
        EnsureInitialized(context);
        Wizard().Mode = InstallMode::BuildTools;
        Wizard().AcceptSdkLicense = false;
        Wizard().ReturnToMainOnCancel = true;
        Wizard().CurrentStep = Step::SdkInstallTools;
        context.Shell.CurrentScreen = Screen::Onboarding;
    }

    void OpenPlatformToolsInstall(Context &context) {
        EnsureInitialized(context);
        Wizard().Mode = InstallMode::PlatformTools;
        Wizard().AcceptSdkLicense = false;
        Wizard().ReturnToMainOnCancel = true;
        Wizard().CurrentStep = Step::SdkInstallTools;
        context.Shell.CurrentScreen = Screen::Onboarding;
    }

    void BuildOnboardingScreen(Context &context) {
        EnsureInitialized(context);

        const ImGuiViewport *viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);

        constexpr ImGuiWindowFlags FLAGS =
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoDocking |
            ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoNavFocus;

        ImGui::Begin("##Onboarding", nullptr, FLAGS);

        switch (Wizard().CurrentStep) {
            case Step::Welcome:
                BuildWelcomeStep();
                break;
            case Step::SdkChoice:
                BuildSdkChoiceStep(context);
                break;
            case Step::SdkLocate:
                BuildSdkLocateStep(context);
                break;
            case Step::SdkJdkSelect:
                BuildSdkJdkSelectStep(context);
                break;
            case Step::SdkInstallRoot:
                BuildSdkInstallRootStep(context);
                break;
            case Step::SdkInstallTools:
                BuildSdkInstallToolsStep(context);
                break;
            case Step::SdkInstallJdk:
                BuildSdkInstallJdkStep(context);
                break;
            case Step::SdkInstalling:
                BuildSdkInstallingStep(context);
                break;
            case Step::SdkInstallFailed:
                BuildSdkInstallFailedStep(context);
                break;
        }

        ImGui::End();
    }
}
