//
// Created by AbdulMuaz Aqeel on 18/04/2026.
//

#include "imgui.h"
#include "imgui_rich_md/rich_md.h"
#include "imgui_rich_md/rich_md_host.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string_view>
#include <utility>

#include "gui/shell/update_dialog.h"
#include "app/app_constants.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"
#include "platform/build_info.h"
#include "platform/desktop.h"
#include "platform/i18n.h"
#include "platform/mac_updater.h"
#include "platform/strings.h"

namespace CoreDeck::Gui {
    namespace {
        using MarkdownFontAsset = std::pair<std::string_view, const char *>;
        constexpr MarkdownFontAsset MARKDOWN_FONTS[] = {
            {"fonts/Roboto/Roboto-Regular.ttf", "JetBrainsMono-Regular.ttf"},
            {"fonts/Roboto/Roboto-Bold.ttf", "JetBrainsMono-Bold.ttf"},
            {"fonts/Roboto/Roboto-RegularItalic.ttf", "JetBrainsMono-Italic.ttf"},
            {"fonts/Roboto/Roboto-BoldItalic.ttf", "JetBrainsMono-BoldItalic.ttf"},
            {"fonts/Inconsolata-Medium.ttf", "JetBrainsMono-Regular.ttf"},
        };
        constexpr const char *CJK_FONT = "NotoSansCJKsc-Regular.otf";

        void RenderReleaseNotes(const std::string &notes, const float lineSpacing) {
            if (notes.empty()) {
                return;
            }

            const float lineHeight = ImGui::GetTextLineHeightWithSpacing();
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, ImGui::GetStyle().FrameRounding);
            if (ImGui::BeginChild(
                    "##ReleaseNotes",
                    ImVec2(0, lineHeight * 12.0F),
                    ImGuiChildFlags_Borders,
                    ImGuiWindowFlags_HorizontalScrollbar
                )) {
                if (RichMd::GetCurrentContext()) {
                    auto &style = RichMd::GetStyle();
                    style.linkColor = ImGui::GetStyleColorVec4(ImGuiCol_TextLink);
                    style.linkUnderline = style.linkColor;
                    style.linkUnderlineHovered = HexColor(Colors::ACCENT_INFO_SOFT);
                    style.codeColor = ImGui::GetStyleColorVec4(ImGuiCol_Text);
                    style.admonitionColors[0] = HexColor(Colors::ACCENT_INFO);
                    style.admonitionColors[1] = HexColor(Colors::POSITIVE);
                    style.admonitionColors[2] = HexColor(Colors::ACCENT_INFO_SOFT);
                    style.admonitionColors[3] = HexColor(Colors::WARNING);
                    style.admonitionColors[4] = HexColor(Colors::NEGATIVE);
                    ImGui::PushStyleVarY(ImGuiStyleVar_ItemSpacing, ImGui::GetStyle().ItemSpacing.y * lineSpacing);
                    ImGui::PushStyleVarX(ImGuiStyleVar_FramePadding, ImGui::GetStyle().FramePadding.x * 0.25F);
                    RichMd::RenderRaw(notes);
                    ImGui::PopStyleVar(2);
                } else {
                    ImGui::TextWrapped("%s", notes.c_str());
                }
            }

            ImGui::EndChild();
            ImGui::PopStyleVar();
        }

        void BuildUpToDateModal(Context &context) {
            if (!context.Dialogs.Update.UpToDateOpen) {
                return;
            }

            const std::string title = Platform::TrWindow("Up to date", "CoreDeckUpdateOk");
            if (BeginCenteredModal(title.c_str(), &context.Dialogs.Update.UpToDateOpen, ImVec2(Em(32.0F), 0), WINDOW_NO_RESIZE_FLAGS)) {
                ImGui::TextWrapped("%s", Platform::Tr("You're running the latest CoreDeck release."));
                ImGui::Spacing();
                ImGui::Text("%s", Platform::Tr("Current: "));
                ImGui::SameLine(0, 0.0F);
                ImGui::TextColored(HexColor(Colors::POSITIVE), "v%s", Platform::BuildInfo::VERSION);
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();
                if (PrimaryButton(Platform::Tr("OK"), true, ImVec2(ImGui::GetContentRegionAvail().x, 0))) {
                    context.Dialogs.Update.UpToDateOpen = false;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
        }

        void BuildUpdateRestartConfirmation(Context &context) {
            auto &update = context.Dialogs.Update;
            const bool requested = std::exchange(update.RestartRequested, false);
            if (!Platform::MacUpdater::IsReadyToRestart()) {
                update.RestartConfirmOpen = false;
                return;
            }
            if (requested) {
                if (!context.Host.Manager.HasRunningAvds()) {
                    Platform::MacUpdater::Restart();
                    return;
                }
                update.RestartConfirmOpen = true;
            }
            if (update.RestartConfirmOpen && SimpleDialog({
                                                 .Id = "RestartToUpdateDialog",
                                                 .IsOpen = update.RestartConfirmOpen,
                                                 .Title = Platform::Tr("Restart to Update"),
                                                 .Message = Platform::Tr("Restarting CoreDeck will stop the AVDs that are still running."),
                                                 .ConfirmButtonTitle = Platform::Tr("Stop AVDs and Restart"),
                                                 .CancelButtonTitle = Platform::Tr("Later"),
                                                 .Tone = Tone::Warning,
                                                 .CloseOnConfirm = true,
                                             }) == DialogResult::Confirmed) {
                Platform::MacUpdater::Restart();
            }
        }
    }

    void InitReleaseNotesMarkdown(const std::string &assetsDirectory, const float fontSize) {
        const auto fonts = std::filesystem::path(std::u8string(assetsDirectory.begin(), assetsDirectory.end())) / "fonts";
        if (!std::ranges::all_of(MARKDOWN_FONTS, [&fonts](const auto &font) {
                std::error_code error;
                return std::filesystem::is_regular_file(fonts / font.second, error);
            })) {
            return;
        }

        RichMd::HostServices host;
        host.ReadAsset = [fonts](const std::string &asset) -> RichMd::AssetBytes {
            const auto *font = std::ranges::find(MARKDOWN_FONTS, std::string_view(asset), &MarkdownFontAsset::first);
            const char *name = font != std::end(MARKDOWN_FONTS) ? font->second : nullptr;
            if (asset == CJK_FONT) {
                name = CJK_FONT;
            }
            if (!name) {
                return std::nullopt;
            }
            std::ifstream file(fonts / name, std::ios::binary | std::ios::ate);
            const std::streamsize size = file.tellg();
            if (size <= 0) {
                return std::nullopt;
            }
            std::vector<uint8_t> bytes(static_cast<size_t>(size));
            file.seekg(0);
            if (!file.read(reinterpret_cast<char *>(bytes.data()), size)) {
                return std::nullopt;
            }
            return bytes;
        };
        RichMd::SetHostServices(host);

        RichMd::MarkdownOptions options;
        options.fontOptions.regularSize = fontSize;
        std::error_code error;
        if (std::filesystem::is_regular_file(fonts / CJK_FONT, error)) {
            options.fontOptions.mergeFonts.emplace_back(CJK_FONT);
        }
        options.callbacks.OnOpenLink = [](const std::string &url) {
            if (url.starts_with("https://") || url.starts_with("http://")) {
                Platform::OpenUrl(url.c_str());
            }
        };
        options.callbacks.OnImage = {};
        RichMd::CreateContext(options);
    }

    void ShutdownReleaseNotesMarkdown() {
        RichMd::DestroyContext();
    }

    void BuildUpdateDialog(Context &context) {
        BuildUpdateRestartConfirmation(context);
        BuildUpToDateModal(context);

        if (!context.Dialogs.Update.Open) {
            return;
        }

        const std::string title = Platform::TrWindow("Update Available", "CoreDeckUpdate");
        if (BeginCenteredModal(title.c_str(), &context.Dialogs.Update.Open, ImVec2(Em(80.0F), 0), WINDOW_NO_RESIZE_FLAGS)) {
            ImGui::Spacing();
            ImGui::TextUnformatted(Platform::Tr("You're currently running on"));
            ImGui::SameLine();
            ImGui::TextColored(HexColor(Colors::WARNING), "v%s", Platform::BuildInfo::VERSION);
            ImGui::Spacing();

            RenderReleaseNotes(context.Dialogs.Update.LatestNotes, 0.4F);

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            const float half = EqualButtonWidth(2);

            if (PositiveButton(Platform::Tr("Download"), !Platform::MacUpdater::IsBusy(), ImVec2(half, 0))) {
                const std::string &latest = context.Dialogs.Update.LatestVersion;
                if (context.Dialogs.Update.CanDownloadInApp) {
                    Platform::MacUpdater::Download(latest, App::GITHUB_URL);
                } else if (latest.find('-') != std::string::npos) {
                    const std::string releaseUrl = Platform::StrConcat(App::GITHUB_URL, "/releases/tag/", latest);
                    Platform::OpenUrl(releaseUrl.c_str());
                } else {
                    Platform::OpenUrl(App::WEBSITE_URL);
                }
                context.Dialogs.Update.Open = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (PrimaryButton(Platform::Tr("Later"), true, ImVec2(half, 0))) {
                context.Dialogs.Update.Open = false;
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }
    }
}
