//
// Created by AbdulMuaz Aqeel on 18/04/2026.
//

#ifndef COREDECK_GUI_SETTINGS_SETTINGS_DIALOG_H
#define COREDECK_GUI_SETTINGS_SETTINGS_DIALOG_H

#include "gui/shell/context.h"

namespace CoreDeck::Gui {
    void SettingsDivider();

    void SettingsSectionHeader(const char *title, const char *subtitle);

    void BuildSettingsDialog(Context &context);
}

#endif // COREDECK_GUI_SETTINGS_SETTINGS_DIALOG_H
