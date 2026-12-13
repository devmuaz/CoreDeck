//
// Created by AbdulMuaz Aqeel on 18/04/2026.
//

#ifndef COREDECK_GUI_SHELL_UPDATE_DIALOG_H
#define COREDECK_GUI_SHELL_UPDATE_DIALOG_H

#include <string>

#include "gui/shell/context.h"

namespace CoreDeck::Gui {
    void InitReleaseNotesMarkdown(const std::string &assetsDirectory, float fontSize);

    void ShutdownReleaseNotesMarkdown();

    void BuildUpdateDialog(Context &context);
}

#endif // COREDECK_GUI_SHELL_UPDATE_DIALOG_H
