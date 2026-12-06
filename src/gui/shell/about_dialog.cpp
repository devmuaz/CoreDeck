//
// Created by AbdulMuaz Aqeel on 14/04/2026.
//

#include "imgui.h"

#include "gui/shell/about_dialog.h"
#include "app/app_constants.h"
#include "gui/shell/context.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"
#include "platform/build_info.h"
#include "platform/desktop.h"
#include "platform/i18n.h"

namespace CoreDeck::Gui {
    void BuildAboutDialog(Context &context, const ImTextureID iconTexture) {
        const std::string title = Platform::TrWindow("About CoreDeck", "About CoreDeck");
        if (!context.Dialogs.About.Open && !ImGui::IsPopupOpen(title.c_str())) {
            return;
        }

        const ImGuiStyle &style = ImGui::GetStyle();
        const float noticesRow = ImGui::CalcTextSize(Platform::Tr("Third-party")).x + style.ItemSpacing.x +
                                 ImGui::CalcTextSize(App::THIRD_PARTY_NOTICES_URL).x;
        const float noticesWidth = noticesRow + (style.WindowPadding.x * 2.0F) + Em(2.0F);
        const float width = noticesWidth > Em(65.0F) ? noticesWidth : Em(65.0F);
        if (BeginCenteredModal(title.c_str(), &context.Dialogs.About.Open, ImVec2(width, 0), WINDOW_NO_RESIZE_FLAGS)) {
            const auto centerCursor = [](const float textWidth) {
                ImGui::SetCursorPosX(
                    ((ImGui::GetContentRegionAvail().x - textWidth) * 0.5F) + ImGui::GetCursorStartPos().x
                );
            };

            if (iconTexture != ImTextureID_Invalid) {
                const float iconSize = ImGui::GetFontSize() * 4.0F;
                ImGui::Spacing();
                centerCursor(iconSize);
                ImGui::Image(iconTexture, ImVec2(iconSize, iconSize));
                ImGui::Spacing();
            }

            const std::string heading = Platform::TrFormat(
                "{0} {1} (Build {2})",
                Platform::BuildInfo::TITLE,
                Platform::BuildInfo::VERSION,
                Platform::BuildInfo::BUILD_NUMBER
            );
            ImGui::PushFont(nullptr, style.FontSizeBase * 1.25F);
            centerCursor(ImGui::CalcTextSize(heading.c_str()).x);
            ImGui::TextColored(HexColor(Colors::TEXT_PRIMARY), "%s", heading.c_str());
            ImGui::PopFont();

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            const auto *const desc = Platform::BuildInfo::DESCRIPTION;
            centerCursor(ImGui::CalcTextSize(desc).x);
            ImGui::TextUnformatted(desc);

            ImGui::Spacing();
            ImGui::Spacing();

            if (PropertyText(Platform::Tr("Author"), Platform::BuildInfo::VENDOR, true)) {
                Platform::OpenUrl(App::AUTHOR_WEBSITE_URL);
            }
            PropertyText(Platform::Tr("License"), Platform::Tr("MIT"));
            if (PropertyText(Platform::Tr("Third-party"), App::THIRD_PARTY_NOTICES_URL, true)) {
                Platform::OpenUrl(App::THIRD_PARTY_NOTICES_URL);
            }
            if (PropertyText(Platform::Tr("Website"), App::WEBSITE_URL, true)) {
                Platform::OpenUrl(App::WEBSITE_URL);
            }
            if (PropertyText(Platform::Tr("GitHub"), App::GITHUB_URL, true)) {
                Platform::OpenUrl(App::GITHUB_URL);
            }
            PropertyText(Platform::Tr("Built with"), Platform::Tr("C++20, Dear ImGui, GLFW, OpenGL"));

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            centerCursor(ImGui::CalcTextSize(Platform::BuildInfo::COPYRIGHT).x);
            ImGui::TextColored(HexColor(Colors::TEXT_MUTED), "%s", Platform::BuildInfo::COPYRIGHT);

            ImGui::Spacing();
            ImGui::EndPopup();
        }
    }
}
