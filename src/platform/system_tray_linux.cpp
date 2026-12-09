//
// Created by AbdulMuaz Aqeel on 08/12/2026.
//

#include <gio/gio.h>

#include <array>
#include <string_view>
#include <utility>

#include "platform/build_info.h"
#include "platform/png.h"
#include "platform/system_tray.h"

namespace CoreDeck::Platform {
    namespace {
        constexpr const char *WATCHER = "org.kde.StatusNotifierWatcher";
        constexpr const char *WATCHER_PATH = "/StatusNotifierWatcher";
        constexpr const char *ITEM_PATH = "/StatusNotifierItem";
        constexpr const char *MENU_PATH = "/MenuBar";
        constexpr int WATCHER_TIMEOUT_MS = 750;
        constexpr int ICON_SIZE = 32;
        constexpr int MENU_ROOT = 0;
        constexpr int RESTORE_ITEM = 1;
        constexpr int QUIT_ITEM = 2;

        constexpr const char *TRAY_INTERFACES = R"xml(
            <node>
              <interface name="org.kde.StatusNotifierItem">
                <method name="Activate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
                <method name="SecondaryActivate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
                <property name="Category" type="s" access="read"/>
                <property name="Id" type="s" access="read"/>
                <property name="Title" type="s" access="read"/>
                <property name="Status" type="s" access="read"/>
                <property name="IconName" type="s" access="read"/>
                <property name="IconPixmap" type="a(iiay)" access="read"/>
                <property name="ItemIsMenu" type="b" access="read"/>
                <property name="Menu" type="o" access="read"/>
              </interface>
              <interface name="com.canonical.dbusmenu">
                <method name="GetLayout">
                  <arg type="i" direction="in"/><arg type="i" direction="in"/><arg type="as" direction="in"/>
                  <arg type="u" direction="out"/><arg type="(ia{sv}av)" direction="out"/>
                </method>
                <method name="GetGroupProperties">
                  <arg type="ai" direction="in"/><arg type="as" direction="in"/><arg type="a(ia{sv})" direction="out"/>
                </method>
                <method name="Event">
                  <arg type="i" direction="in"/><arg type="s" direction="in"/>
                  <arg type="v" direction="in"/><arg type="u" direction="in"/>
                </method>
                <method name="AboutToShow"><arg type="i" direction="in"/><arg type="b" direction="out"/></method>
                <property name="Version" type="u" access="read"/>
                <property name="TextDirection" type="s" access="read"/>
                <property name="Status" type="s" access="read"/>
              </interface>
            </node>
        )xml";

        using Variant = std::unique_ptr<GVariant, decltype(&g_variant_unref)>;

        bool MenuHasItem(const int id) {
            return id == MENU_ROOT || id == RESTORE_ITEM || id == QUIT_ITEM;
        }
    }

    struct SystemTray::Impl {
        GMainContext *Events = g_main_context_new();
        GDBusConnection *Bus = nullptr;
        guint ItemRegistration = 0;
        guint MenuRegistration = 0;
        guint WatcherMonitor = 0;
        guint HostMonitor = 0;
        bool Visible = false;
        TrayAction Action = TrayAction::None;
        std::string RestoreLabel;
        std::string QuitLabel;
        std::array<unsigned char, ICON_SIZE * ICON_SIZE * 4> Pixels{};

        ~Impl() {
            g_main_context_unref(Events);
        }

        bool LoadIcon(const std::string &iconPath) {
            const auto icon = DecodePngFile(iconPath);
            if (!icon) {
                return false;
            }

            // StatusNotifierItem carries ARGB bytes in network order.
            const auto width = static_cast<std::size_t>(icon->Width);
            const auto height = static_cast<std::size_t>(icon->Height);
            for (int y = 0; y < ICON_SIZE; ++y) {
                for (int x = 0; x < ICON_SIZE; ++x) {
                    const auto sourceX = static_cast<std::size_t>(x) * width / ICON_SIZE;
                    const auto sourceY = static_cast<std::size_t>(y) * height / ICON_SIZE;
                    const std::size_t source = (sourceY * width + sourceX) * 4;
                    const auto target = static_cast<std::size_t>((y * ICON_SIZE + x) * 4);
                    Pixels[target] = icon->Rgba[source + 3];
                    for (std::size_t channel = 0; channel < 3; ++channel) {
                        Pixels[target + channel + 1] = icon->Rgba[source + channel];
                    }
                }
            }
            return true;
        }

        GVariant *MenuProperties(const int id, GVariant *names) const {
            const char *key = id == MENU_ROOT ? "children-display" : "label";
            const char *value = id == MENU_ROOT ? "submenu" : id == RESTORE_ITEM ? RestoreLabel.c_str()
                                                                                 : QuitLabel.c_str();
            GVariantBuilder properties;
            g_variant_builder_init(&properties, G_VARIANT_TYPE_VARDICT);

            GVariantIter iter;
            const char *name = nullptr;
            bool requested = g_variant_iter_init(&iter, names) == 0;
            while (!requested && g_variant_iter_next(&iter, "&s", &name)) {
                requested = std::string_view(name) == key;
            }
            if (requested) {
                g_variant_builder_add(&properties, "{sv}", key, g_variant_new_string(value));
            }
            return g_variant_builder_end(&properties);
        }

        GVariant *MenuLayout(const int id, const int depth, GVariant *names) const {
            GVariantBuilder children;
            g_variant_builder_init(&children, G_VARIANT_TYPE("av"));
            if (id == MENU_ROOT && depth != 0) {
                g_variant_builder_add(&children, "v", MenuLayout(RESTORE_ITEM, 0, names));
                g_variant_builder_add(&children, "v", MenuLayout(QUIT_ITEM, 0, names));
            }
            return g_variant_new("(i@a{sv}av)", id, MenuProperties(id, names), &children);
        }

        static void HandleMenu(GDBusConnection *, const char *, const char *, const char *, const char *method, GVariant *args, GDBusMethodInvocation *invocation, gpointer data) {
            auto &tray = *static_cast<Impl *>(data);
            const std::string_view name(method);
            GVariant *reply = nullptr;
            if (name == "GetLayout") {
                int id = 0;
                int depth = 0;
                g_variant_get_child(args, 0, "i", &id);
                g_variant_get_child(args, 1, "i", &depth);
                if (!MenuHasItem(id)) {
                    g_dbus_method_invocation_return_error_literal(invocation, G_DBUS_ERROR, G_DBUS_ERROR_INVALID_ARGS, "Unknown tray menu item");
                    return;
                }
                const Variant names(g_variant_get_child_value(args, 2), g_variant_unref);
                reply = g_variant_new("(u@(ia{sv}av))", 1U, tray.MenuLayout(id, depth, names.get()));
            } else if (name == "GetGroupProperties") {
                const Variant ids(g_variant_get_child_value(args, 0), g_variant_unref);
                const Variant names(g_variant_get_child_value(args, 1), g_variant_unref);
                GVariantBuilder items;
                g_variant_builder_init(&items, G_VARIANT_TYPE("a(ia{sv})"));
                GVariantIter iter;
                g_variant_iter_init(&iter, ids.get());
                if (g_variant_iter_n_children(&iter) == 0) {
                    for (const int id: {MENU_ROOT, RESTORE_ITEM, QUIT_ITEM}) {
                        g_variant_builder_add(&items, "(i@a{sv})", id, tray.MenuProperties(id, names.get()));
                    }
                } else {
                    int id = 0;
                    while (g_variant_iter_next(&iter, "i", &id)) {
                        if (MenuHasItem(id)) {
                            g_variant_builder_add(&items, "(i@a{sv})", id, tray.MenuProperties(id, names.get()));
                        }
                    }
                }
                reply = g_variant_new("(a(ia{sv}))", &items);
            } else if (name == "Event") {
                int id = 0;
                const char *event = nullptr;
                g_variant_get_child(args, 0, "i", &id);
                g_variant_get_child(args, 1, "&s", &event);
                if (std::string_view(event) == "clicked") {
                    if (id == RESTORE_ITEM) {
                        tray.Action = TrayAction::Restore;
                    } else if (id == QUIT_ITEM) {
                        tray.Action = TrayAction::Quit;
                    }
                }
            } else if (name == "AboutToShow") {
                reply = g_variant_new("(b)", FALSE);
            }
            g_dbus_method_invocation_return_value(invocation, reply);
        }

        static GVariant *MenuProperty(GDBusConnection *, const char *, const char *, const char *, const char *property, GError **, gpointer) {
            const std::string_view name(property);
            if (name == "Version") {
                // DBusMenu version 2 uses the individual Event method.
                return g_variant_new_uint32(2);
            }
            return g_variant_new_string(name == "TextDirection" ? "ltr" : "normal");
        }

        static void HandleItem(GDBusConnection *, const char *, const char *, const char *, const char *, GVariant *, GDBusMethodInvocation *invocation, gpointer data) {
            static_cast<Impl *>(data)->Action = TrayAction::Restore;
            g_dbus_method_invocation_return_value(invocation, nullptr);
        }

        static GVariant *ItemProperty(GDBusConnection *, const char *, const char *, const char *, const char *property, GError **, gpointer data) {
            const std::string_view name(property);
            if (name == "Category") {
                return g_variant_new_string("ApplicationStatus");
            }
            if (name == "Id") {
                return g_variant_new_string(BuildInfo::APP_ID);
            }
            if (name == "Title") {
                return g_variant_new_string(BuildInfo::TITLE);
            }
            if (name == "Status") {
                return g_variant_new_string("Active");
            }
            if (name == "ItemIsMenu") {
                return g_variant_new_boolean(FALSE);
            }
            if (name == "Menu") {
                return g_variant_new_object_path(MENU_PATH);
            }
            if (name == "IconPixmap") {
                const auto &pixels = static_cast<Impl *>(data)->Pixels;
                GVariantBuilder pixmaps;
                g_variant_builder_init(&pixmaps, G_VARIANT_TYPE("a(iiay)"));
                g_variant_builder_add(&pixmaps, "(ii@ay)", ICON_SIZE, ICON_SIZE, g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE, pixels.data(), pixels.size(), 1));
                return g_variant_builder_end(&pixmaps);
            }
            return g_variant_new_string("");
        }

        Variant CallWatcher(const char *interface, const char *method, GVariant *args, const GVariantType *type) const {
            struct PendingCall {
                GVariant *Reply = nullptr;
                bool Done = false;
            } call;
            g_dbus_connection_call(
                Bus,
                WATCHER,
                WATCHER_PATH,
                interface,
                method,
                args,
                type,
                G_DBUS_CALL_FLAGS_NO_AUTO_START,
                WATCHER_TIMEOUT_MS,
                nullptr,
                [](GObject *source, GAsyncResult *result, gpointer data) {
                    auto &pending = *static_cast<PendingCall *>(data);
                    pending.Reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, nullptr);
                    pending.Done = true;
                },
                &call
            );
            // The desktop can query the item while processing its registration.
            while (!call.Done) {
                g_main_context_iteration(Events, TRUE);
            }
            return Variant(call.Reply, g_variant_unref);
        }

        void MonitorHost() {
            WatcherMonitor = g_bus_watch_name_on_connection(
                Bus,
                WATCHER,
                G_BUS_NAME_WATCHER_FLAGS_NONE,
                nullptr,
                [](GDBusConnection *, const char *, gpointer data) { static_cast<Impl *>(data)->Visible = false; },
                this,
                nullptr
            );
            HostMonitor = g_dbus_connection_signal_subscribe(
                Bus,
                WATCHER,
                WATCHER,
                "StatusNotifierHostUnregistered",
                WATCHER_PATH,
                nullptr,
                G_DBUS_SIGNAL_FLAGS_NONE,
                [](GDBusConnection *, const char *, const char *, const char *, const char *, GVariant *, gpointer data) {
                    static_cast<Impl *>(data)->Visible = false;
                },
                this,
                nullptr
            );
        }

        bool Publish() {
            const std::unique_ptr<gchar, decltype(&g_free)> address(g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SESSION, nullptr, nullptr), g_free);
            if (!address) {
                return false;
            }
            // The session bus removes the item when this dedicated connection closes.
            constexpr auto flags = static_cast<GDBusConnectionFlags>(G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT | G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION);
            Bus = g_dbus_connection_new_for_address_sync(address.get(), flags, nullptr, nullptr, nullptr);
            if (Bus == nullptr) {
                return false;
            }

            Visible = true;
            MonitorHost();
            const Variant status = CallWatcher("org.freedesktop.DBus.Properties", "Get", g_variant_new("(ss)", WATCHER, "IsStatusNotifierHostRegistered"), G_VARIANT_TYPE("(v)"));
            if (!status) {
                return false;
            }
            GVariant *registered = nullptr;
            g_variant_get(status.get(), "(v)", &registered);
            const Variant hasHost(registered, g_variant_unref);
            if (!g_variant_is_of_type(hasHost.get(), G_VARIANT_TYPE_BOOLEAN) || !g_variant_get_boolean(hasHost.get())) {
                return false;
            }

            const std::unique_ptr<GDBusNodeInfo, decltype(&g_dbus_node_info_unref)> info(
                g_dbus_node_info_new_for_xml(TRAY_INTERFACES, nullptr),
                g_dbus_node_info_unref
            );
            if (!info) {
                return false;
            }
            static const GDBusInterfaceVTable itemVTable{HandleItem, ItemProperty, nullptr, {}};
            static const GDBusInterfaceVTable menuVTable{HandleMenu, MenuProperty, nullptr, {}};
            ItemRegistration = g_dbus_connection_register_object(Bus, ITEM_PATH, info->interfaces[0], &itemVTable, this, nullptr, nullptr);
            MenuRegistration = g_dbus_connection_register_object(Bus, MENU_PATH, info->interfaces[1], &menuVTable, this, nullptr, nullptr);
            if (ItemRegistration == 0 || MenuRegistration == 0) {
                return false;
            }

            return Visible && CallWatcher(WATCHER, "RegisterStatusNotifierItem", g_variant_new("(s)", ITEM_PATH), G_VARIANT_TYPE_UNIT) && Visible;
        }
    };

    SystemTray::SystemTray() : m_Impl(std::make_unique<Impl>()) {
    }

    SystemTray::~SystemTray() {
        Hide();
    }

    bool SystemTray::Show(const std::string &iconPath, const char *restoreLabel, const char *quitLabel) {
        Hide();
        auto &tray = *m_Impl;
        if (!tray.LoadIcon(iconPath)) {
            return false;
        }
        tray.RestoreLabel = restoreLabel;
        tray.QuitLabel = quitLabel;
        g_main_context_push_thread_default(tray.Events);
        const bool published = tray.Publish();
        g_main_context_pop_thread_default(tray.Events);
        if (!published) {
            Hide();
        }
        return published;
    }

    void SystemTray::Hide() {
        auto &tray = *m_Impl;
        tray.Visible = false;
        if (tray.Bus == nullptr) {
            return;
        }
        if (tray.WatcherMonitor != 0) {
            g_bus_unwatch_name(std::exchange(tray.WatcherMonitor, 0));
        }
        if (tray.HostMonitor != 0) {
            g_dbus_connection_signal_unsubscribe(tray.Bus, std::exchange(tray.HostMonitor, 0));
        }
        if (tray.ItemRegistration != 0) {
            g_dbus_connection_unregister_object(tray.Bus, std::exchange(tray.ItemRegistration, 0));
        }
        if (tray.MenuRegistration != 0) {
            g_dbus_connection_unregister_object(tray.Bus, std::exchange(tray.MenuRegistration, 0));
        }
        g_dbus_connection_close(tray.Bus, nullptr, nullptr, nullptr);
        g_clear_object(&tray.Bus);
    }

    bool SystemTray::IsVisible() const {
        return m_Impl->Visible && !g_dbus_connection_is_closed(m_Impl->Bus);
    }

    TrayAction SystemTray::PollAction() {
        while (g_main_context_iteration(m_Impl->Events, FALSE)) {
        }
        return std::exchange(m_Impl->Action, TrayAction::None);
    }
}
