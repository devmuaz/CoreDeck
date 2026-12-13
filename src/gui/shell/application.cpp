//
// Created by AbdulMuaz Aqeel on 04/04/2026.
//

#include "app/app_config_types.h"
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <dwmapi.h>
#endif

#ifdef __APPLE__
#define GLFW_EXPOSE_NATIVE_COCOA
#endif

#include <atomic>
#include <chrono>
#ifndef __APPLE__
#include <cmath>
#endif
#include <cstdio>
#include <filesystem>
#include <utility>
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>
#if defined(_WIN32) || (defined(__APPLE__) && defined(__clang__))
#include <GLFW/glfw3native.h>
#elif __APPLE__
// glfw3native.h pulls in Apple headers that use blocks, which GCC cannot parse.
#include <objc/objc.h>
extern "C" id glfwGetCocoaWindow(GLFWwindow *window);
#endif

#include "gui/shell/application.h"
#include "app/app_config.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"
#include "platform/build_info.h"
#include "platform/i18n.h"
#include "platform/log.h"
#include "platform/mac_updater.h"
#include "platform/paths.h"
#include "platform/png.h"
#include "app/app_paths.h"
#include "app/version_check.h"
#include "gui/adb/adb_workspace.h"
#include "gui/apk/apk_analyzer_workspace.h"
#include "gui/apk/apk_signer_workspace.h"
#include "gui/apk/jar_signer_workspace.h"
#include "gui/apk/keytool_workspace.h"
#include "gui/home/avd_details_panel.h"
#include "gui/home/avd_list_panel.h"
#include "gui/home/avd_logs_panel.h"
#include "gui/home/avd_options_panel.h"
#include "gui/home/create_avd_dialog.h"
#include "gui/home/install_image_dialog.h"
#include "gui/home/storage_dialog.h"
#include "gui/settings/settings_dialog.h"
#include "gui/sdk/health_check_banner.h"
#include "gui/sdk/health_check_dialog.h"
#include "gui/sdk/onboarding_screen.h"
#include "gui/shell/about_dialog.h"
#include "gui/shell/main_menu_bar.h"
#include "gui/shell/update_dialog.h"

namespace CoreDeck::Gui {
    namespace {
        void ClearFramebuffer() {
            const ImVec4 color = HexColor(Colors::SURFACE0);
            glClearColor(color.x, color.y, color.z, 1.0F);
            glClear(GL_COLOR_BUFFER_BIT);
        }

        void ShowFatalError(const char *title, const char *message) {
#ifdef _WIN32
            MessageBoxA(nullptr, message, title, MB_OK | MB_ICONERROR);
#else
            (void) title;
            (void) std::fprintf(stderr, "%s\n", message);
#endif
        }

        bool BuildQuitDialog(Context &context) {
            if (!context.Dialogs.Quit.Open) {
                return false;
            }

            return SimpleDialog({
                       .Id = "QuitCoreDeckDialog",
                       .IsOpen = context.Dialogs.Quit.Open,
                       .Title = Platform::Tr("Quit CoreDeck?"),
                       .Message = Platform::Tr("Quitting CoreDeck will stop the AVDs that are still running."),
                       .ConfirmButtonTitle = Platform::Tr("Stop AVDs and Quit"),
                       .CancelButtonTitle = Platform::Tr("Keep Open"),
                       .Tone = Tone::Negative,
                       .CloseOnConfirm = true,
                   }) == DialogResult::Confirmed;
        }
    }

    Application::Application() : m_Context(Core::DetectAndroidSdk(App::LoadAppConfig().Environment->SdkPath.value())) {
        App::EnsureOptionsConfigDirectoryExists();
        ApplyAppConfigToContext(m_Context, App::LoadAppConfig());
        Platform::SetLocalesDirectory(Platform::JoinPaths({App::GetAssetsDirectory(), "locales"}));
        Platform::SetLanguage(m_Context.Prefs.Language);

        m_Context.Host.Jdk = Core::DetectJdk(App::LoadAppConfig().Environment->JdkPath.value());
        Core::ApplyJdkToSdk(m_Context.Host.Sdk, m_Context.Host.Jdk);
        m_Context.Host.SyncSdk();

        if (!App::LoadAppConfig().Preferences->OnboardingInitialized.value() || !m_Context.Host.Sdk.IsFound) {
            m_Context.Shell.CurrentScreen = Screen::Onboarding;
        } else {
            m_Context.Shell.CurrentScreen = Screen::Main;
            RefreshAvds(m_Context);
        }
    }


    int Application::Run() {
        if (!m_InitPlatform()) {
            return 1;
        }
        if (!m_CreateMainWindow()) {
            return 1;
        }

        m_InitImGui();
        m_ApplyDpiScale();
        m_LoadFonts();

        ApplyCustomImGuiTheme(m_DpiScale);
        ApplyWindowChrome(m_Window);

        const char *glslVersion = "#version 330";
        ImGui_ImplGlfw_InitForOpenGL(m_Window, true);
        ImGui_ImplOpenGL3_Init(glslVersion);
        m_ImGuiBackendsInitialized = true;
        m_SetupCallbacks();
        m_Tray.emplace();
        m_RunLoop();
        m_Shutdown();
        m_Context.Host.Adb.StopTracking();
        m_Context.Host.Adb.StopAllLogcat(true);

        return 0;
    }

    Application::~Application() {
        m_Shutdown();
    }

    void Application::m_ApplyNativeWindowTitle() {
        if (m_AppliedWindowPage == m_Context.Shell.NativeWindowPage) {
            return;
        }
        m_AppliedWindowPage = m_Context.Shell.NativeWindowPage;
        const std::string title = m_AppliedWindowPage.empty()
                                      ? std::string(Platform::BuildInfo::TITLE)
                                      : std::string(Platform::BuildInfo::TITLE) + " - " + m_AppliedWindowPage;
        glfwSetWindowTitle(m_Window, title.c_str());
    }

    void Application::m_Build() {
        PollAvdListRefresh(m_Context);
        m_Context.Shell.NativeWindowPage.clear();

        if (m_Context.Shell.CurrentScreen == Screen::Onboarding) {
            BuildOnboardingScreen(m_Context);
            m_ApplyNativeWindowTitle();
            return;
        }

        if (m_Context.Host.Sdk.SdkPath.empty()) {
            const auto toolEnv = m_Context.Host.Sdk.ToolEnv;
            m_Context.Host.Sdk = Core::DetectAndroidSdk(App::LoadAppConfig().Environment->SdkPath.value());
            m_Context.Host.Sdk.ToolEnv = toolEnv;
            m_Context.Host.SyncSdk();
        } else {
            const std::string previousAdbPath = m_Context.Host.Sdk.AdbPath;
            Core::RefreshAndroidSdk(m_Context.Host.Sdk);
            if (m_Context.Host.Sdk.AdbPath != previousAdbPath) {
                m_Context.Host.SyncSdk();
            }
        }

        if (m_Context.Workspaces.Home.Catalog.SelectedAvd != m_Context.Workspaces.Home.Catalog.PreviousSelectedAvd) {
            if (m_Context.Workspaces.Home.Catalog.SelectedAvd >= 0 && m_Context.Workspaces.Home.Catalog.SelectedAvd < m_Context.Workspaces.Home.Catalog.Avds.size()) {
                const auto &avd = m_Context.Workspaces.Home.Catalog.Avds.at(m_Context.Workspaces.Home.Catalog.SelectedAvd);
                const std::string &avdName = avd.Name;
                if (!m_Context.Workspaces.Home.Catalog.PerAvdOptions.contains(avdName)) {
                    LoadAvdOptions(m_Context, avdName);
                }
            }
            m_Context.Workspaces.Home.Catalog.PreviousSelectedAvd = m_Context.Workspaces.Home.Catalog.SelectedAvd;
        }

        const ImGuiID dockSpaceId = ImGui::DockSpaceOverViewport(
            0,
            ImGui::GetMainViewport(),
            ImGuiDockNodeFlags_NoUndocking
        );

        static bool firstLaunch = true;
        if (firstLaunch) {
            firstLaunch = false;

            // Only build the default layout if ImGui has no saved layout
            if (ImGui::DockBuilderGetNode(dockSpaceId) == nullptr ||
                ImGui::DockBuilderGetNode(dockSpaceId)->ChildNodes[0] == nullptr) {
                ImGui::DockBuilderRemoveNode(dockSpaceId);
                ImGui::DockBuilderAddNode(dockSpaceId, ImGuiDockNodeFlags_DockSpace);
                ImGui::DockBuilderSetNodeSize(dockSpaceId, ImGui::GetMainViewport()->Size);

                ImGuiID topId = 0;
                ImGuiID bottomId = 0;
                ImGui::DockBuilderSplitNode(dockSpaceId, ImGuiDir_Down, 0.40F, &bottomId, &topId);

                ImGuiID leftId = 0;
                ImGuiID centerId = 0;
                ImGui::DockBuilderSplitNode(topId, ImGuiDir_Left, 0.25, &leftId, &centerId);

                ImGuiID middleId = 0;
                ImGuiID rightId = 0;
                ImGui::DockBuilderSplitNode(centerId, ImGuiDir_Right, 0.35F, &rightId, &middleId);

                ImGui::DockBuilderDockWindow("Options", leftId);
                ImGui::DockBuilderDockWindow("AVDs", middleId);
                ImGui::DockBuilderDockWindow("Details", rightId);
                ImGui::DockBuilderDockWindow("Output Log", bottomId);

                ImGui::DockBuilderFinish(dockSpaceId);

                const auto configureNode = [](const ImGuiID id) {
                    if (ImGuiDockNode *node = ImGui::DockBuilderGetNode(id)) {
                        node->LocalFlags |= ImGuiDockNodeFlags_NoWindowMenuButton;
                    }
                };
                configureNode(leftId);
                configureNode(middleId);
                configureNode(rightId);
                configureNode(bottomId);
            }
        }

        BuildMainMenuBar(m_Context);
        const bool showHome = m_Context.Shell.Workspace == WorkspacePage::Home;
        if (showHome) {
            BuildHealthCheckBanner(m_Context);
            BuildAvdOptionsPanel(m_Context);
        }
        BuildAvdListPanel(m_Context);
        if (showHome) {
            BuildAvdDetailsPanel(m_Context);
            BuildAvdLogsPanel(m_Context);
        }
        BuildAboutDialog(m_Context, static_cast<ImTextureID>(m_AppIconTexture));
        BuildSettingsDialog(m_Context);
        Platform::MacUpdater::SetEnabled(m_Context.Prefs.AppUpdatesEnabled);
#ifdef NDEBUG
        m_PollUpdateCheckIfNeeded();
#endif
        BuildUpdateDialog(m_Context);
        BuildCreateAvdDialog(m_Context);
        if (!m_Context.Dialogs.CreateAvd.Open) {
            BuildInstallImageDialog(m_Context);
        }
        BuildHealthCheckDialog(m_Context);
        BuildAdbWorkspace(m_Context);
        BuildApkAnalyzerWorkspace(m_Context);
        BuildKeytoolWorkspace(m_Context);
        BuildApkSignerWorkspace(m_Context);
        BuildJarSignerWorkspace(m_Context);
        BuildStorageDialog(m_Context);

        m_ApplyNativeWindowTitle();
    }


    bool Application::m_InitPlatform() {
        if (!glfwInit()) {
            ShowFatalError(Platform::BuildInfo::TITLE, Platform::Tr("Failed to initialize GLFW."));
            return false;
        }
        m_GlfwInitialized = true;

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

#ifdef __linux__
        glfwWindowHintString(GLFW_X11_CLASS_NAME, Platform::BuildInfo::APP_ID);
        glfwWindowHintString(GLFW_X11_INSTANCE_NAME, Platform::BuildInfo::APP_ID);
#endif

        glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
#ifdef GLFW_SCALE_FRAMEBUFFER
        glfwWindowHint(GLFW_SCALE_FRAMEBUFFER, GLFW_TRUE);
#endif
        glfwWindowHint(GLFW_COCOA_RETINA_FRAMEBUFFER, GLFW_TRUE);
        return true;
    }

    bool Application::m_CreateMainWindow() {
        m_Window = glfwCreateWindow(1200, 900, Platform::BuildInfo::TITLE, nullptr, nullptr);
        if (!m_Window) {
            ShowFatalError(Platform::BuildInfo::TITLE, Platform::Tr("Failed to create window.\nYour system may not support OpenGL 3.3."));
            return false;
        }

        glfwMakeContextCurrent(m_Window);
        glfwSwapInterval(1);

        m_AppIconPath = Platform::JoinPaths({App::GetAssetsDirectory(), "icons", "icon.png"});
        if (auto icon = Platform::DecodePngFile(m_AppIconPath)) {
#ifdef __linux__
            GLFWimage image{};
            image.width = icon->Width;
            image.height = icon->Height;
            image.pixels = icon->Rgba.data();
            glfwSetWindowIcon(m_Window, 1, &image);
#endif
            glGenTextures(1, &m_AppIconTexture);
            glBindTexture(GL_TEXTURE_2D, m_AppIconTexture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, icon->Width, icon->Height, 0, GL_RGBA, GL_UNSIGNED_BYTE, icon->Rgba.data());
            glBindTexture(GL_TEXTURE_2D, 0);
            if (glGetError() != GL_NO_ERROR) {
                glDeleteTextures(1, &m_AppIconTexture);
                m_AppIconTexture = 0;
                Platform::Log::Warn("About icon texture was not created: ", m_AppIconPath);
            }
        } else {
            Platform::Log::Warn("App icon was not loaded: ", m_AppIconPath);
        }

#ifdef _WIN32
        HWND hwnd = glfwGetWin32Window(m_Window);
        HICON icon = LoadIcon(GetModuleHandle(nullptr), MAKEINTRESOURCE(1));
        SendMessage(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
        SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
#endif

        m_Context.Shell.MainWindow = m_Window;
        return true;
    }

    void Application::m_InitImGui() {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        m_ImGuiContextCreated = true;

        ImGuiIO &io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        // Do NOT enable ConfigDpiScaleFonts. It instructs ImGui to overwrite
        // style.FontScaleDpi every time DisplayFramebufferScale changes, which
        // would compound with the per-platform scaling we apply explicitly in
        // m_ApplyDpiScale() + m_LoadFonts() and produce text that's roughly
        // square-of-scale too large (e.g. 2.25x at Windows 150%), causing text
        // to overflow buttons and sub-windows. We own font sizing ourselves.
        //
        // ConfigDpiScaleViewports stays on -- it only affects ImGui's
        // per-viewport rectangle math for multi-monitor docking, not fonts.
        io.ConfigDpiScaleViewports = true;

        static const std::string IMGUI_INI_PATH = App::GetAppConfigPath("imgui.ini");
        io.IniFilename = IMGUI_INI_PATH.c_str();
    }

    void Application::m_LoadFonts() const {
        const ImGuiIO &io = ImGui::GetIO();

        const std::string assetsDir = App::GetAssetsDirectory();
        const std::string textFontPath = Platform::JoinPaths(
            {assetsDir, "fonts", "JetBrainsMono-Regular.ttf"}
        );
        const std::string cjkFontPath = Platform::JoinPaths(
            {assetsDir, "fonts", "NotoSansCJKsc-Regular.otf"}
        );
        const std::string iconFontPath = Platform::JoinPaths(
            {assetsDir, "fonts", "FontAwesome7Free-Solid-900.otf"}
        );

        const float dpi = (m_FontPixelScale > 0.0F) ? m_FontPixelScale : 1.0F;
        constexpr float BASE_TEXT_SIZE = 16.0F;
        constexpr float BASE_MD_TEXT_SIZE = 14.0F;
        constexpr float BASE_ICON_SIZE = 12.0F;
        constexpr float BASE_GLYPH_MIN_ADVANCE = 16.0F;
        static constexpr ImWchar ICON_RANGES[] = {0xf000, 0xf8ff, 0};

        if (std::filesystem::exists(textFontPath)) {
            io.Fonts->AddFontFromFileTTF(textFontPath.c_str(), BASE_TEXT_SIZE * dpi, nullptr, nullptr);
        }

        if (std::filesystem::exists(cjkFontPath)) {
            ImFontConfig cjkConfig;
            cjkConfig.MergeMode = true;
            cjkConfig.GlyphExcludeRanges = ICON_RANGES;
            io.Fonts->AddFontFromFileTTF(cjkFontPath.c_str(), BASE_TEXT_SIZE * dpi, &cjkConfig, nullptr);
        }

        if (std::filesystem::exists(iconFontPath)) {
            ImFontConfig iconConfig;
            iconConfig.MergeMode = true;
            iconConfig.PixelSnapH = true;
            iconConfig.GlyphMinAdvanceX = BASE_GLYPH_MIN_ADVANCE * dpi;

            io.Fonts->AddFontFromFileTTF(iconFontPath.c_str(), BASE_ICON_SIZE * dpi, &iconConfig, ICON_RANGES);
        }

        InitReleaseNotesMarkdown(assetsDir, BASE_MD_TEXT_SIZE * dpi);
    }

    void Application::m_ApplyDpiScale() {
#ifdef __APPLE__
        m_DpiScale = 1.0F;
        m_FontPixelScale = 1.0F;
#else
        float xscale = 1.0F;
        float yscale = 1.0F;
        if (m_Window) {
            glfwGetWindowContentScale(m_Window, &xscale, &yscale);
        }
        const float reportedScale = (xscale > 0.0F) ? xscale : 1.0F;
        m_DpiScale = reportedScale;
        m_FontPixelScale = reportedScale;
#endif
        ImGui::GetStyle().FontScaleDpi = 1.0F;
    }

    void Application::m_SetupCallbacks() {
        glfwSetWindowUserPointer(m_Window, this);

        glfwSetScrollCallback(m_Window, [](GLFWwindow *, const double x, const double y) {
            ImGuiIO &imGuiIO = ImGui::GetIO();
            imGuiIO.AddMouseWheelEvent(static_cast<float>(x) * 0.3F, static_cast<float>(y) * 0.3F);
        });

#ifndef __APPLE__
        glfwSetWindowContentScaleCallback(m_Window, [](GLFWwindow *w, const float xscale, const float /*yscale*/) {
            auto *self = static_cast<Application *>(glfwGetWindowUserPointer(w));
            if (self == nullptr || xscale <= 0.0F) {
                return;
            }
            if (std::abs(xscale - self->m_DpiScale) < 0.01F) {
                return;
            }

            self->m_DpiScale = xscale;
            self->m_FontPixelScale = xscale;
            ImGui::GetStyle().FontScaleDpi = 1.0F;

            ImGuiIO &io = ImGui::GetIO();
            ShutdownReleaseNotesMarkdown();
            io.Fonts->Clear();
            self->m_LoadFonts();
            io.Fonts->Build();

            ApplyCustomImGuiTheme(self->m_DpiScale);
        });
#endif

        glfwSetDropCallback(m_Window, [](GLFWwindow *w, const int count, const char **paths) {
            auto *self = static_cast<Application *>(glfwGetWindowUserPointer(w));
            if (self == nullptr || paths == nullptr) {
                return;
            }
            auto &pending = self->m_Context.Workspaces.ApkAnalyzer.PendingDrops;
            for (int i = 0; i < count; ++i) {
                if (paths[i] == nullptr) {
                    continue;
                }
                const std::string path(paths[i]);
                const auto dot = path.rfind('.');
                if (dot == std::string::npos) {
                    continue;
                }
                const std::string ext = path.substr(dot);
                if (ext != ".apk" && ext != ".APK" && ext != ".Apk") {
                    continue;
                }
                pending.push_back(path);
            }
            if (!pending.empty()) {
                self->m_Context.Shell.Workspace = WorkspacePage::ApkAnalyzer;
            }
        });

        glfwSetFramebufferSizeCallback(m_Window, [](GLFWwindow *w, int, int) {
            auto *self = static_cast<Application *>(glfwGetWindowUserPointer(w));
            self->m_DrawFrame();
        });
    }

    void Application::m_DrawFrame() {
        if (m_WindowInTray || m_Quitting || ImGui::GetCurrentContext()->WithinFrameScope) {
            return;
        }
        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(m_Window, &width, &height);
        if (width == 0 || height == 0) {
            return;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        if (SyncSystemColorScheme()) {
            RefreshThemeColors();
        }
        ApplyWindowChrome(m_Window);

        // Keep an open workspace dialog from replacing the quit confirmation.
        ImGui::BeginDisabled(m_Context.Dialogs.Quit.Open);
        m_Build();
        ImGui::EndDisabled();
        m_Quitting = BuildQuitDialog(m_Context);

        ImGui::Render();
        glViewport(0, 0, width, height);
        ClearFramebuffer();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(m_Window);
    }

    void Application::m_RestoreFromTray() {
        if (m_WindowInTray) {
            m_WindowInTray = false;
            glfwShowWindow(m_Window);
            if (glfwGetWindowAttrib(m_Window, GLFW_ICONIFIED) != 0) {
                glfwRestoreWindow(m_Window);
            }
            m_Tray->Hide();
            glfwFocusWindow(m_Window);
        }
    }

    void Application::m_HandleCloseRequests() {
        const Platform::TrayAction trayAction = m_Tray->PollAction();
        const bool closeRequested = glfwWindowShouldClose(m_Window) != 0;
        const bool quitRequested = std::exchange(m_Context.Shell.QuitRequested, false) || trayAction == Platform::TrayAction::Quit ||
                                   (closeRequested && m_WindowInTray);
        if (m_WindowInTray && (trayAction == Platform::TrayAction::Restore || !m_Tray->IsVisible())) {
            m_RestoreFromTray();
        }
        if (!closeRequested && !quitRequested) {
            return;
        }

        glfwSetWindowShouldClose(m_Window, GLFW_FALSE);
        if (Platform::MacUpdater::IsRestarting()) {
            m_Quitting = true;
            return;
        }
        if (m_Context.Dialogs.Quit.Open) {
            return;
        }

        const auto behavior = m_Context.Prefs.CloseBehavior;
        if (!quitRequested && behavior == App::CloseBehavior::CloseToTray) {
            if (m_Tray->Show(m_AppIconPath, Platform::Tr("Show CoreDeck"), Platform::Tr("Quit"))) {
                m_WindowInTray = true;
                glfwHideWindow(m_Window);
            } else {
                glfwIconifyWindow(m_Window);
            }
        } else if (behavior != App::CloseBehavior::ExitImmediately && m_Context.Host.Manager.HasRunningAvds()) {
            OpenQuitDialog(m_Context);
            m_RestoreFromTray();
        } else {
            m_Quitting = true;
        }
    }

    void Application::m_RunLoop() {
        while (!m_Quitting || Platform::MacUpdater::IsCancelling()) {
            const bool focused = !m_WindowInTray && glfwGetWindowAttrib(m_Window, GLFW_FOCUSED) != 0;
            const bool hovered = glfwGetWindowAttrib(m_Window, GLFW_HOVERED) != 0;
            const bool animate = ConsumeSpinnerFrameRequest();
            const double timeout = focused && (hovered || animate) ? 1.0 / 60.0 : 0.25;
            glfwWaitEventsTimeout(timeout);

            if (!m_Quitting) {
                m_Context.Host.Manager.Update();
                m_HandleCloseRequests();
                m_DrawFrame();
            }
        }
    }

    void Application::m_Shutdown() {
        m_Tray.reset();
        ShutdownReleaseNotesMarkdown();
        if (m_ImGuiBackendsInitialized) {
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplGlfw_Shutdown();
            m_ImGuiBackendsInitialized = false;
        }
        if (m_ImGuiContextCreated) {
            ImGui::DestroyContext();
            m_ImGuiContextCreated = false;
        }
        if (m_Window) {
            if (m_AppIconTexture != 0) {
                glDeleteTextures(1, &m_AppIconTexture);
                m_AppIconTexture = 0;
            }
            glfwDestroyWindow(m_Window);
            m_Window = nullptr;
        }
        if (m_GlfwInitialized) {
            glfwTerminate();
            m_GlfwInitialized = false;
        }
    }

    void Application::m_PollUpdateCheckIfNeeded() {
        auto &update = m_Context.Dialogs.Update;
        const bool enabled = m_Context.Prefs.AppUpdatesEnabled;
        if (!enabled) {
            m_UpdateCheckCancelRequested.store(true);
            update.RequestManualUpdateCheck = false;
            update.Open = false;
            update.UpToDateOpen = false;
        }

        if (m_UpdateCheckFuture.valid()) {
            if (m_UpdateCheckFuture.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
                return;
            }

            std::optional<App::RemoteRelease> newer = m_UpdateCheckFuture.get();
            update.UpdateCheckInFlight = false;

            if (enabled && !m_UpdateCheckCancelRequested.load()) {
                if (newer) {
                    update.CanDownloadInApp = Platform::MacUpdater::CanDownload(newer->Version, newer->Assets);
                    update.LatestVersion = std::move(newer->Version);
                    update.LatestNotes = std::move(newer->Notes);
                    OpenUpdateDialog(m_Context);
                } else if (m_UpdateCheckWasManual) {
                    OpenUpToDateDialog(m_Context);
                }
            }
            m_UpdateCheckWasManual = false;
            return;
        }

        const bool checkOnLaunch = !std::exchange(m_AutoUpdateCheckStarted, true);
        m_UpdateCheckWasManual = std::exchange(update.RequestManualUpdateCheck, false);
        if (enabled && (checkOnLaunch || m_UpdateCheckWasManual)) {
            update.UpdateCheckInFlight = true;
            m_UpdateCheckCancelRequested.store(false);
            const bool includeBetaReleases = m_Context.Prefs.IncludeBetaReleases;
            m_UpdateCheckFuture = std::async(
                std::launch::async,
                [includeBetaReleases, &cancelRequested = m_UpdateCheckCancelRequested]() -> std::optional<App::RemoteRelease> {
                    try {
                        return App::QueryRemoteNewerVersion(includeBetaReleases, cancelRequested);
                    } catch (...) {
                        return std::nullopt;
                    }
                }
            );
        }
    }

    App::AppConfig CaptureAppConfigFromContext(const Context &context) {
        App::AppConfig config = App::LoadAppConfig();
        config.SchemaVersion = App::CONFIG_SCHEMA_VERSION;
        config.Preferences->AutoScroll = context.Prefs.AutoScroll;
        config.Preferences->CloseBehavior = static_cast<int>(context.Prefs.CloseBehavior);
        config.Preferences->CrashReportingEnabled = context.Prefs.CrashReportingEnabled;
        config.Preferences->CheckForUpdatesOnLaunch = context.Prefs.AppUpdatesEnabled;
        config.Preferences->IncludeBetaReleases = context.Prefs.IncludeBetaReleases;
        config.Preferences->Theme = static_cast<int>(context.Prefs.Theme);
        config.Preferences->Language = context.Prefs.Language;
        config.Ui->Panels->ShowAvdList = context.Shell.AvdListPanel;
        config.Ui->Panels->ShowOptions = context.Shell.OptionsPanel;
        config.Ui->Panels->ShowDetails = context.Shell.DetailsPanel;
        config.Ui->Panels->ShowLog = context.Shell.LogPanel;
        config.Ui->Avd->SortMode = static_cast<int>(context.Workspaces.Home.Catalog.SortMode);
        config.Ui->Avd->SortAscending = context.Workspaces.Home.Catalog.SortAscending;
        return config;
    }

    void ApplyAppConfigToContext(Context &context, const App::AppConfig &config) {
        context.Prefs.AutoScroll = config.Preferences->AutoScroll.value();
        const int closeBehavior = config.Preferences->CloseBehavior.value();
        const int exitImmediately = static_cast<int>(App::CloseBehavior::ExitImmediately);
        const int closeToTray = static_cast<int>(App::CloseBehavior::CloseToTray);
        const bool isValidCloseBehavior = closeBehavior >= exitImmediately && closeBehavior <= closeToTray;

        if (isValidCloseBehavior) {
            context.Prefs.CloseBehavior = static_cast<App::CloseBehavior>(closeBehavior);
        } else {
            context.Prefs.CloseBehavior = App::CloseBehavior::ConfirmBeforeClosing;
        }

        context.Prefs.CrashReportingEnabled = config.Preferences->CrashReportingEnabled.value();
        context.Prefs.AppUpdatesEnabled = config.Preferences->CheckForUpdatesOnLaunch.value();
        context.Prefs.IncludeBetaReleases = config.Preferences->IncludeBetaReleases.value();
        context.Shell.AvdListPanel = config.Ui->Panels->ShowAvdList.value();
        context.Shell.OptionsPanel = config.Ui->Panels->ShowOptions.value();
        context.Shell.DetailsPanel = config.Ui->Panels->ShowDetails.value();
        context.Shell.LogPanel = config.Ui->Panels->ShowLog.value();

        if (const int sortMode = config.Ui->Avd->SortMode.value(); sortMode >= 0 && sortMode <= 2) {
            context.Workspaces.Home.Catalog.SortMode = static_cast<AvdSortMode>(sortMode);
        }
        context.Workspaces.Home.Catalog.SortAscending = config.Ui->Avd->SortAscending.value();

        const int theme = config.Preferences->Theme.value();
        const int systemTheme = static_cast<int>(App::ThemeMode::System);
        const int lightTheme = static_cast<int>(App::ThemeMode::Light);
        const int darkTheme = static_cast<int>(App::ThemeMode::Dark);
        const bool isValidTheme = theme >= systemTheme && theme <= darkTheme;
        const auto mode = isValidTheme ? static_cast<App::ThemeMode>(theme) : App::ThemeMode::System;

        context.Prefs.Theme = mode;
        context.Prefs.Language = config.Preferences->Language.value();
        SetThemeMode(mode);
    }

    void ApplyWindowChrome(GLFWwindow *window) {
        if (window == nullptr) {
            return;
        }

        const bool light = IsLightColorScheme();
        static const GLFWwindow *appliedWindow = nullptr;
        static bool appliedLight = false;
        static bool applied = false;
        if (applied && appliedWindow == window && appliedLight == light) {
            return;
        }
        applied = true;
        appliedWindow = window;
        appliedLight = light;

#ifdef _WIN32
        HWND hwnd = glfwGetWin32Window(window);
        if (hwnd != nullptr) {
            const BOOL useDark = light ? FALSE : TRUE;
            if (FAILED(DwmSetWindowAttribute(hwnd, 20, &useDark, sizeof(useDark)))) {
                DwmSetWindowAttribute(hwnd, 19, &useDark, sizeof(useDark));
            }
        }
#elif defined(__APPLE__)
        SetCocoaWindowAppearance(glfwGetCocoaWindow(window), light);
#endif
    }

    void PersistAppConfig(const Context &context) {
        App::SaveAppConfig(CaptureAppConfigFromContext(context));
    }

    namespace {
        struct AvdListRefreshJob {
            std::future<std::pair<int, AvdCatalogSnapshot>> Future;
            bool Queued = false;
        };

        AvdListRefreshJob &ListRefreshJob() {
            static AvdListRefreshJob job;
            return job;
        }

        std::atomic<int> g_AvdCatalogEpoch{0};
    }

    AvdCatalogSnapshot LoadAvdCatalog(const Core::SdkInfo &sdk) {
        AvdCatalogSnapshot snapshot;
        snapshot.Names = Core::ListAvdNames(sdk);
        snapshot.Avds = Core::LoadAvds(snapshot.Names);
        snapshot.Options.reserve(snapshot.Names.size());
        for (const std::string &avdName: snapshot.Names) {
            snapshot.Options.emplace(avdName, Core::LoadOptionsFromFile(App::GetOptionsConfigPath(avdName)));
        }
        return snapshot;
    }

    void ApplyAvdCatalog(Context &context, AvdCatalogSnapshot snapshot) {
        context.Workspaces.Home.Catalog.AvdNames = std::move(snapshot.Names);
        context.Workspaces.Home.Catalog.Avds = std::move(snapshot.Avds);
        for (const std::string &avdName: context.Workspaces.Home.Catalog.AvdNames) {
            const auto found = snapshot.Options.find(avdName);
            if (found != snapshot.Options.end()) {
                context.Workspaces.Home.Catalog.PerAvdOptions[avdName] = std::move(found->second);
            }
        }

        context.Workspaces.Home.DiskUsage.PerAvdCache.clear();
        if (!context.Workspaces.Home.DiskUsage.Loading.load()) {
            context.Workspaces.Home.DiskUsage.LastScan = {};
            context.Workspaces.Home.DiskUsage.Ready = false;
        }

        if (!context.Workspaces.Home.Catalog.Avds.empty()) {
            context.Workspaces.Home.Catalog.SelectedAvd = 0;
        } else {
            context.Workspaces.Home.Catalog.SelectedAvd = -1;
        }
        context.Workspaces.Home.Catalog.PreviousSelectedAvd = -1;
    }

    void RefreshAvds(Context &context) {
        ApplyAvdCatalog(context, LoadAvdCatalog(context.Host.Sdk));
    }

    void RequestAvdListRefresh(const Context &context) {
        AvdListRefreshJob &job = ListRefreshJob();
        if (job.Future.valid()) {
            job.Queued = true;
            return;
        }

        const int epoch = ++g_AvdCatalogEpoch;
        const Core::SdkInfo sdk = context.Host.Sdk;
        job.Future = std::async(std::launch::async, [sdk, epoch] {
            return std::make_pair(epoch, LoadAvdCatalog(sdk));
        });
    }

    void PollAvdListRefresh(Context &context) {
        AvdListRefreshJob &job = ListRefreshJob();
        if (!job.Future.valid()) {
            return;
        }
        if (job.Future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            return;
        }

        auto [epoch, snapshot] = job.Future.get();
        if (epoch == g_AvdCatalogEpoch.load()) {
            ApplyAvdCatalog(context, std::move(snapshot));
        }
        if (job.Queued) {
            job.Queued = false;
            RequestAvdListRefresh(context);
        }
    }

    void SupersedeAvdListRefresh() {
        ++g_AvdCatalogEpoch;
        ListRefreshJob().Queued = false;
    }

    void LoadAvdOptions(Context &context, const std::string &avdName) {
        const std::string configPath = App::GetOptionsConfigPath(avdName);
        context.Workspaces.Home.Catalog.PerAvdOptions[avdName] = Core::LoadOptionsFromFile(configPath);
    }

    void SaveAvdOptions(Context &context, const std::string &avdName) {
        if (!context.Workspaces.Home.Catalog.PerAvdOptions.contains(avdName)) {
            return;
        }

        const std::string configPath = App::GetOptionsConfigPath(avdName);
        Core::SaveOptionsToFile(configPath, context.Workspaces.Home.Catalog.PerAvdOptions[avdName]);
    }

    std::vector<Core::EmulatorOption> &GetDefaultAvdOptions(Context &context) {
        if (context.Workspaces.Home.Catalog.SelectedAvd >= 0 && context.Workspaces.Home.Catalog.SelectedAvd < context.Workspaces.Home.Catalog.Avds.size()) {
            const auto &avd = context.Workspaces.Home.Catalog.Avds.at(context.Workspaces.Home.Catalog.SelectedAvd);
            const std::string &avdName = avd.Name;

            if (!context.Workspaces.Home.Catalog.PerAvdOptions.contains(avdName)) {
                LoadAvdOptions(context, avdName);
            }
            return context.Workspaces.Home.Catalog.PerAvdOptions[avdName];
        }

        // Fallback
        static std::vector<Core::EmulatorOption> defaultOptions = Core::GetEmulatorOptions();
        return defaultOptions;
    }
}
