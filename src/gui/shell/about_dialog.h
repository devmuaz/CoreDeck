//
// Created by AbdulMuaz Aqeel on 14/04/2026.
//

#ifndef COREDECK_GUI_SHELL_ABOUT_DIALOG_H
#define COREDECK_GUI_SHELL_ABOUT_DIALOG_H

#include "imgui.h"

#include "gui/shell/context.h"

namespace CoreDeck::Gui {
    void BuildAboutDialog(Context &context, ImTextureID iconTexture);
}

#endif // COREDECK_GUI_SHELL_ABOUT_DIALOG_H
