//
// Created by AbdulMuaz Aqeel on 28/09/2026.
//

#ifndef COREDECK_GUI_SETTINGS_SETTINGS_ANDROID_SDK_SECTION_H
#define COREDECK_GUI_SETTINGS_SETTINGS_ANDROID_SDK_SECTION_H

#include <cstddef>

#include "gui/shell/context.h"

namespace CoreDeck::Gui {
    void BuildSettingsAndroidSdkSection(const Context &context, char *sdkPathBuffer, size_t bufferSize);

    void PollSettingsAndroidSdkSection(Context &context);
}

#endif // COREDECK_GUI_SETTINGS_SETTINGS_ANDROID_SDK_SECTION_H
