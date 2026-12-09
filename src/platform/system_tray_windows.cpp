//
// Created by AbdulMuaz Aqeel on 08/12/2026.
//

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <iterator>
#include <utility>

#include "platform/build_info.h"
#include "platform/system_tray.h"

namespace CoreDeck::Platform {
    namespace {
        constexpr wchar_t WINDOW_CLASS[] = L"CoreDeckTrayWindow";
        constexpr UINT ICON_MESSAGE = WM_APP + 1;
        constexpr UINT RESTORE_ITEM = 1;
        constexpr UINT QUIT_ITEM = 2;

        std::wstring WideLabel(const std::string &label) {
            const auto length = static_cast<int>(label.size());
            const int size = MultiByteToWideChar(CP_UTF8, 0, label.data(), length, nullptr, 0);
            std::wstring wide(static_cast<std::size_t>(size), L'\0');
            if (size > 0) {
                MultiByteToWideChar(CP_UTF8, 0, label.data(), length, wide.data(), size);
            }
            return wide;
        }
    }

    struct SystemTray::Impl {
        HWND Window = nullptr;
        NOTIFYICONDATAW Icon{};
        UINT TaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
        bool RegisteredClass = false;
        bool Visible = false;
        TrayAction Action = TrayAction::None;
        std::wstring RestoreLabel;
        std::wstring QuitLabel;

        void AddIcon() {
            Visible = Shell_NotifyIconW(NIM_ADD, &Icon) != FALSE;
            if (Visible) {
                Icon.uVersion = NOTIFYICON_VERSION_4;
                if (Shell_NotifyIconW(NIM_SETVERSION, &Icon) == FALSE) {
                    Shell_NotifyIconW(NIM_DELETE, &Icon);
                    Visible = false;
                }
            }
        }

        void ShowMenu() {
            HMENU menu = CreatePopupMenu();
            if (menu == nullptr) {
                return;
            }
            AppendMenuW(menu, MF_STRING, RESTORE_ITEM, RestoreLabel.c_str());
            AppendMenuW(menu, MF_STRING, QUIT_ITEM, QuitLabel.c_str());
            POINT position{};
            GetCursorPos(&position);
            SetForegroundWindow(Window);
            const UINT selected = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, position.x, position.y, 0, Window, nullptr);
            PostMessageW(Window, WM_NULL, 0, 0);
            DestroyMenu(menu);

            if (selected == RESTORE_ITEM) {
                Action = TrayAction::Restore;
            } else if (selected == QUIT_ITEM) {
                Action = TrayAction::Quit;
            }
        }

        static LRESULT CALLBACK WindowProc(HWND window, const UINT message, const WPARAM wParam, const LPARAM lParam) {
            if (message == WM_NCCREATE) {
                const auto *create = reinterpret_cast<const CREATESTRUCTW *>(lParam);
                SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
            }

            auto *self = reinterpret_cast<Impl *>(GetWindowLongPtrW(window, GWLP_USERDATA));
            if (self != nullptr && message == ICON_MESSAGE) {
                switch (LOWORD(lParam)) {
                    case NIN_SELECT:
                    case NIN_KEYSELECT:
                    case WM_LBUTTONUP:
                        self->Action = TrayAction::Restore;
                        break;
                    case WM_CONTEXTMENU:
                        self->ShowMenu();
                        break;
                    default:
                        break;
                }
                return 0;
            }
            if (self != nullptr && self->TaskbarCreated != 0 && message == self->TaskbarCreated && self->Icon.hWnd == window) {
                self->AddIcon();
                return 0;
            }
            return DefWindowProcW(window, message, wParam, lParam);
        }
    };

    SystemTray::SystemTray() : m_Impl(std::make_unique<Impl>()) {
    }

    SystemTray::~SystemTray() {
        Hide();
    }

    bool SystemTray::Show(const std::string &, const char *restoreLabel, const char *quitLabel) {
        Hide();
        auto &tray = *m_Impl;
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        WNDCLASSW windowClass{};
        windowClass.lpfnWndProc = Impl::WindowProc;
        windowClass.hInstance = instance;
        windowClass.lpszClassName = WINDOW_CLASS;
        tray.RegisteredClass = RegisterClassW(&windowClass) != 0;
        if (!tray.RegisteredClass) {
            return false;
        }

        // A hidden top-level window receives Explorer's taskbar restart broadcast.
        tray.Window = CreateWindowExW(WS_EX_TOOLWINDOW, WINDOW_CLASS, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, &tray);
        if (tray.Window == nullptr) {
            Hide();
            return false;
        }

        tray.RestoreLabel = WideLabel(restoreLabel);
        tray.QuitLabel = WideLabel(quitLabel);
        tray.Icon = {};
        tray.Icon.cbSize = sizeof(NOTIFYICONDATAW);
        tray.Icon.hWnd = tray.Window;
        tray.Icon.uID = 1;
        tray.Icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        tray.Icon.uCallbackMessage = ICON_MESSAGE;
        tray.Icon.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
        if (tray.Icon.hIcon == nullptr) {
            tray.Icon.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
        }
        const auto title = WideLabel(BuildInfo::TITLE);
        std::copy_n(title.data(), std::min(title.size(), std::size(tray.Icon.szTip) - 1), tray.Icon.szTip);
        tray.AddIcon();
        if (!tray.Visible) {
            Hide();
            return false;
        }
        return true;
    }

    void SystemTray::Hide() {
        auto &tray = *m_Impl;
        if (tray.Visible) {
            Shell_NotifyIconW(NIM_DELETE, &tray.Icon);
            tray.Visible = false;
        }
        if (tray.Window != nullptr) {
            DestroyWindow(tray.Window);
            tray.Window = nullptr;
        }
        if (tray.RegisteredClass) {
            UnregisterClassW(WINDOW_CLASS, GetModuleHandleW(nullptr));
            tray.RegisteredClass = false;
        }
    }

    bool SystemTray::IsVisible() const {
        return m_Impl->Visible;
    }

    TrayAction SystemTray::PollAction() {
        return std::exchange(m_Impl->Action, TrayAction::None);
    }
}
