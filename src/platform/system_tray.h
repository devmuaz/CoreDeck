//
// Created by AbdulMuaz Aqeel on 08/12/2026.
//

#ifndef COREDECK_PLATFORM_SYSTEM_TRAY_H
#define COREDECK_PLATFORM_SYSTEM_TRAY_H

#include <cstdint>
#include <memory>
#include <string>

namespace CoreDeck::Platform {
    enum class TrayAction : uint8_t {
        None,
        Restore,
        Quit,
    };

    class SystemTray {
    public:
        SystemTray();

        SystemTray(const SystemTray &) = delete;
        SystemTray &operator=(const SystemTray &) = delete;
        SystemTray(SystemTray &&) = delete;
        SystemTray &operator=(SystemTray &&) = delete;

        ~SystemTray();


        bool Show(const std::string &iconPath, const char *restoreLabel, const char *quitLabel);
        void Hide();
        bool IsVisible() const;
        TrayAction PollAction();

    private:
        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };
}

#endif // COREDECK_PLATFORM_SYSTEM_TRAY_H
