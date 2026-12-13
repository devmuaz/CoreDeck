//
// Created by AbdulMuaz Aqeel on 04/04/2026.
//

#ifndef COREDECK_GUI_SHELL_APPLICATION_H
#define COREDECK_GUI_SHELL_APPLICATION_H

#include "app/app_config_types.h"
#include "app/version_check.h"
#include "gui/shell/context.h"
#include "platform/system_tray.h"

#include <future>
#include <optional>
#include <stop_token>
#include <string>
#include <unordered_map>
#include <vector>

struct GLFWwindow;

namespace CoreDeck::Gui {
    class Application {
    public:
        Application(const Application &) = delete;
        Application &operator=(const Application &) = delete;
        Application(Application &&) = delete;
        Application &operator=(Application &&) = delete;

        explicit Application();

        ~Application();

        int Run();

    private:
        void m_Build();

        bool m_InitPlatform();

        bool m_CreateMainWindow();

        void m_InitImGui();

        void m_LoadFonts() const;

        void m_ApplyDpiScale();

        void m_SetupCallbacks();

        void m_DrawFrame();

        void m_HandleCloseRequests();

        void m_RestoreFromTray();

        void m_RunLoop();

        void m_Shutdown();

        void m_PollUpdateCheckIfNeeded();

        void m_ApplyNativeWindowTitle();

        Context m_Context;
        GLFWwindow *m_Window = nullptr;
        std::optional<Platform::SystemTray> m_Tray;
        std::string m_AppIconPath;
        unsigned int m_AppIconTexture = 0;
        bool m_WindowInTray = false;
        bool m_Quitting = false;
        bool m_GlfwInitialized = false;
        bool m_ImGuiContextCreated = false;
        bool m_ImGuiBackendsInitialized = false;

        // Scale applied to ImGui style/sizes (1.0 on macOS, native on Win/Linux).
        float m_DpiScale = 1.0F;

        // Multiplier used when rasterizing fonts (matches the framebuffer pixel density).
        float m_FontPixelScale = 1.0F;

        std::string m_AppliedWindowPage;
        std::future<std::optional<App::RemoteRelease>> m_UpdateCheckFuture;
        std::stop_source m_UpdateCheckStop;
        bool m_AutoUpdateCheckStarted = false;
        bool m_UpdateCheckWasManual = false;
    };

    void ApplyWindowChrome(GLFWwindow *window);

    App::AppConfig CaptureAppConfigFromContext(const Context &context);

    void ApplyAppConfigToContext(Context &context, const App::AppConfig &config);

    void PersistAppConfig(const Context &context);

    struct AvdCatalogSnapshot {
        std::vector<std::string> Names;
        std::vector<Core::AvdInfo> Avds;
        std::unordered_map<std::string, std::vector<Core::EmulatorOption>> Options;
    };

    AvdCatalogSnapshot LoadAvdCatalog(const Core::SdkInfo &sdk);

    void ApplyAvdCatalog(Context &context, AvdCatalogSnapshot snapshot);

    void RefreshAvds(Context &context);

    void RequestAvdListRefresh(const Context &context);

    void PollAvdListRefresh(Context &context);

    // Drops a list refresh that is already running so a newer catalog can replace it.
    void SupersedeAvdListRefresh();

    void LoadAvdOptions(Context &context, const std::string &avdName);

    void SaveAvdOptions(Context &context, const std::string &avdName);

    std::vector<Core::EmulatorOption> &GetDefaultAvdOptions(Context &context);
}

#endif // COREDECK_GUI_SHELL_APPLICATION_H
