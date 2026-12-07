//
// Created by AbdulMuaz Aqeel on 15/04/2026.
//
#include <algorithm>
#include <utility>
#include "imgui.h"

#include "gui/home/avd_list_panel.h"
#include "core/avd/avd_manager.h"
#include "gui/home/avd_details_panel.h"
#include "gui/home/create_avd_dialog.h"
#include "gui/home/device_profile_dialog.h"
#include "gui/shell/application.h"
#include "gui/theme/theme.h"
#include "gui/widgets/widgets.h"
#include "platform/i18n.h"
#include "platform/strings.h"

namespace CoreDeck::Gui {
    namespace {
        void RebuildFilteredIndices(Context &context) {
            auto &catalog = context.Workspaces.Home.Catalog;
            catalog.FilteredIndices.clear();

            // Filter
            for (int i = 0; std::cmp_less(i, catalog.Avds.size()); i++) {
                const auto &avd = catalog.Avds.at(i);
                if (catalog.SearchFilter[0] != '\0' && !Platform::ContainsIgnoreCase(avd.DisplayName, catalog.SearchFilter) &&
                    !Platform::ContainsIgnoreCase(avd.Name, catalog.SearchFilter) &&
                    !Platform::ContainsIgnoreCase(avd.Device, catalog.SearchFilter) &&
                    !Platform::ContainsIgnoreCase(avd.ApiLevel, catalog.SearchFilter) &&
                    !Platform::ContainsIgnoreCase(SystemImageKindLabel(avd), catalog.SearchFilter)) {
                    continue;
                }

                catalog.FilteredIndices.push_back(i);
            }

            // Sort
            const bool asc = catalog.SortAscending;
            std::ranges::sort(catalog.FilteredIndices, [&](const int a, const int b) {
                const auto &avdA = catalog.Avds.at(a);
                const auto &avdB = catalog.Avds.at(b);
                int cmp = 0;

                switch (catalog.SortMode) {
                    case AvdSortMode::Name: {
                        auto lowerA = avdA.DisplayName;
                        auto lowerB = avdB.DisplayName;
                        for (auto &c: lowerA) {
                            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                        }
                        for (auto &c: lowerB) {
                            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                        }
                        cmp = lowerA.compare(lowerB);
                        break;
                    }
                    case AvdSortMode::ApiLevel: {
                        const int apiA = static_cast<int>(std::strtol(avdA.ApiLevel.c_str(), nullptr, 10));
                        const int apiB = static_cast<int>(std::strtol(avdB.ApiLevel.c_str(), nullptr, 10));
                        cmp = apiA - apiB;
                        break;
                    }
                    case AvdSortMode::Device: {
                        cmp = avdA.Device.compare(avdB.Device);
                        break;
                    }
                }
                return asc ? cmp < 0 : cmp > 0;
            });
        }

        constexpr int SORT_MODE_COUNT = 3;

        void StartDeleteAvdAsync(Context &context, const std::string &avdName) {
            if (context.Workspaces.Home.Jobs.AvdDeletion.Busy.load()) {
                return;
            }

            context.Workspaces.Home.Jobs.AvdDeletion.Busy = true;
            context.Workspaces.Home.Jobs.AvdDeletion.Future = std::async(std::launch::async, [&context, avdName] {
                Core::DeleteAvd(context.Host.Sdk, avdName);
                context.Workspaces.Home.Jobs.AvdDeletion.Busy = false;
            });
        }

        // NOLINTNEXTLINE(readability-function-size)
        void BuildAvdListWindow(Context &context) {
            constexpr ImGuiWindowFlags FLAGS = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse;
            const std::string windowTitle = Platform::TrWindow("Available AVDs (Android Virtual Device)", "AVDs");
            ImGui::Begin(windowTitle.c_str(), nullptr, FLAGS);

            if (PrimaryButton(Icons::REFRESH)) {
                RequestAvdListRefresh(context);
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", Platform::Tr("Refresh the AVD list"));
            }

            ImGui::SameLine();

            if (PrimaryButton(Icons::PLUS)) {
                OpenCreateAvdDialog(context);
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", Platform::Tr("Create new AVD"));
            }

            if (context.Workspaces.Home.Catalog.SelectedAvd >= 0) {
                const auto &avd = context.Workspaces.Home.Catalog.Avds.at(context.Workspaces.Home.Catalog.SelectedAvd);
                const bool isRunning = context.Host.Manager.IsRunning(avd.Name);
                auto args = Core::BuildArgs(avd.Name, GetDefaultAvdOptions(context));

                ImGui::SameLine();
                if (isRunning) {
                    const bool isStopping = context.Host.Manager.IsStopping(avd.Name);
                    const std::string label = IconWithLabel(Icons::STOP, isStopping ? Platform::Tr("Stopping...") : Platform::Tr("Stop"));
                    if (NegativeButton(label.c_str(), !isStopping) && !isStopping) {
                        context.Host.Manager.Stop(avd.Name);
                    }
                } else {
                    if (PositiveButton(Icons::PLAY)) {
                        context.Host.Manager.Launch(avd.Name, args);
                    }
                    if (ImGui::IsItemHovered()) {
                        ImGui::SetTooltip("%s", Platform::Tr("Run the selected AVD"));
                    }
                    ImGui::SameLine();
                    if (WarningButton(IconWithLabel(Icons::TERMINAL, Platform::Tr("Wipe & Run")).c_str())) {
                        context.Dialogs.WipeAndRunAvd = {
                            .Open = true,
                            .AvdName = avd.Name,
                            .Args = std::move(args),
                        };
                    }
                    ImGui::SameLine();
                    if (NegativeButton(Icons::TRASH)) {
                        if (context.Prefs.ConfirmBeforeDeleteAvd) {
                            OpenDeleteAvdDialog(context);
                        } else {
                            StartDeleteAvdAsync(context, avd.Name);
                        }
                    }
                    if (ImGui::IsItemHovered()) {
                        ImGui::SetTooltip("%s", Platform::Tr("Delete currently selected AVD"));
                    }
                }
            }

            ImGui::Separator();

            if (context.Workspaces.Home.Catalog.Avds.empty()) {
                const std::string createLabel = IconWithLabel(Icons::PLUS, Platform::Tr("Create AVD"));
                if (NoticeCard(
                        Tone::Neutral,
                        Platform::Tr("No Android Virtual Devices Found"),
                        Platform::Tr("Only Android Virtual Devices (AVDs) with a system image installed in this SDK are listed."),
                        createLabel.c_str()
                    )) {
                    OpenCreateAvdDialog(context);
                }
                ImGui::End();
                return;
            }

            ImGui::Spacing();
            const char *sortDirIcon = context.Workspaces.Home.Catalog.SortAscending ? Icons::SORT_UP : Icons::SORT_DOWN;
            const char *sortDirTooltip = context.Workspaces.Home.Catalog.SortAscending ? Platform::Tr("Ascending") : Platform::Tr("Descending");
            if (PrimaryButton(sortDirIcon)) {
                context.Workspaces.Home.Catalog.SortAscending = !context.Workspaces.Home.Catalog.SortAscending;
                PersistAppConfig(context);
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", sortDirTooltip);
            }

            ImGui::SameLine();

            int currentSortIdx = static_cast<int>(context.Workspaces.Home.Catalog.SortMode);
            const char *const sortModeLabels[] = {Platform::Tr("Name"), Platform::Tr("API Level"), Platform::Tr("Device")};
            if (RoundedCombo("##AvdSort", sortModeLabels[currentSortIdx], sortModeLabels, SORT_MODE_COUNT, currentSortIdx, Em(17.0F))) {
                context.Workspaces.Home.Catalog.SortMode = static_cast<AvdSortMode>(currentSortIdx);
                PersistAppConfig(context);
            }

            ImGui::SameLine();

            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
            const auto searchHint = IconWithLabel(Icons::SEARCH, Platform::Tr("Search AVDs..."));
            ImGui::InputTextWithHint(
                "##AvdSearch",
                searchHint.c_str(),
                context.Workspaces.Home.Catalog.SearchFilter,
                IM_ARRAYSIZE(context.Workspaces.Home.Catalog.SearchFilter)
            );
            ImGui::Spacing();

            RebuildFilteredIndices(context);

            const auto &filtered = context.Workspaces.Home.Catalog.FilteredIndices;
            if (context.Workspaces.Home.Catalog.SelectedAvd >= 0) {
                bool selectionVisible = false;
                for (const int idx: filtered) {
                    if (idx == context.Workspaces.Home.Catalog.SelectedAvd) {
                        selectionVisible = true;
                        break;
                    }
                }
                if (!selectionVisible && !filtered.empty()) {
                    context.Workspaces.Home.Catalog.SelectedAvd = filtered.at(0);
                }
            }

            if (filtered.empty()) {
                ImGui::TextDisabled("%s", Platform::Tr("No matching AVDs"));
                ImGui::End();
                return;
            }

            ImGui::BeginChild("AvdList", ImVec2(0, 0), ImGuiChildFlags_None);
            for (const int i: filtered) {
                const auto &avd = context.Workspaces.Home.Catalog.Avds.at(i);
                const bool isSelected = context.Workspaces.Home.Catalog.SelectedAvd == i;
                const bool isRunning = context.Host.Manager.IsRunning(avd.Name);

                ImGui::PushID(i);
                const char *avdStatusText = isRunning ? Platform::Tr("Running...") : Platform::Tr("Ready");
                const ImVec4 avdStatusColor = isRunning ? HexColor(Colors::POSITIVE) : HexColor(Colors::TEXT_MUTED);
                const std::string avdRightText = Platform::StrConcat(SystemImageKindLabel(avd), " - ", avdStatusText);
                const auto style = DeviceFormFactorStyle(DeviceCategoryForText(avd.Device));
                if (SelectableItem(avd.DisplayName.c_str(), isSelected, avdRightText.c_str(), avdStatusColor, style.Icon, HexColor(style.Color))) {
                    context.Workspaces.Home.Catalog.SelectedAvd = i;
                }
                ImGui::PopID();
            }

            ImGui::EndChild();
            ImGui::End();
        }

        void BuildDeleteAvdDialog(Context &context) {
            if (!context.Workspaces.Home.Jobs.AvdDeletion.Busy.load() && context.Workspaces.Home.Jobs.AvdDeletion.Future.valid()) {
                context.Workspaces.Home.Jobs.AvdDeletion.Future.get();
                RefreshAvds(context);
                context.Dialogs.DeleteAvd.Open = false;
                return;
            }

            if (context.Workspaces.Home.Catalog.SelectedAvd < 0 || std::cmp_greater_equal(context.Workspaces.Home.Catalog.SelectedAvd, context.Workspaces.Home.Catalog.Avds.size())) {
                return;
            }
            if (!context.Dialogs.DeleteAvd.Open) {
                return;
            }

            const auto &avdName = context.Workspaces.Home.Catalog.Avds.at(context.Workspaces.Home.Catalog.SelectedAvd).Name;
            const std::string title = Platform::TrFormat("Delete \"{0}\"?", avdName);
            const bool isDeleting = context.Workspaces.Home.Jobs.AvdDeletion.Busy.load();
            const DialogData deleteDialog{
                .Id = "Delete###DeleteAvdDialog",
                .IsOpen = context.Dialogs.DeleteAvd.Open,
                .Title = title.c_str(),
                .Message = Platform::Tr("This will permanently remove the AVD and all its data. This action cannot be undone."),
                .ConfirmButtonTitle = Platform::Tr("Delete"),
                .CancelButtonTitle = Platform::Tr("Cancel"),
                .BusyButtonTitle = Platform::Tr("Deleting..."),
                .Tone = Tone::Negative,
                .IsBusy = isDeleting,
            };

            if (SimpleDialog(deleteDialog, true) == DialogResult::Confirmed) {
                StartDeleteAvdAsync(context, avdName);
            }
        }

        void BuildWipeAndRunAvdDialog(Context &context) {
            auto &dialog = context.Dialogs.WipeAndRunAvd;
            if (!dialog.Open) {
                return;
            }

            const auto &avds = context.Workspaces.Home.Catalog.Avds;
            if (std::ranges::find(avds, dialog.AvdName, &Core::AvdInfo::Name) == avds.end()) {
                dialog.Open = false;
            }

            const std::string title = Platform::TrFormat("Wipe and run \"{0}\"?", dialog.AvdName);
            const DialogData wipeAndRunDialog{
                .Id = "WipeAndRunAvdDialog",
                .IsOpen = dialog.Open,
                .Title = title.c_str(),
                .Message = Platform::Tr("This will permanently erase the AVD's user data before starting it."),
                .ConfirmButtonTitle = Platform::Tr("Wipe & Run"),
                .CancelButtonTitle = Platform::Tr("Cancel"),
                .Tone = Tone::Negative,
                .CloseOnConfirm = true,
            };

            if (SimpleDialog(wipeAndRunDialog) == DialogResult::Confirmed) {
                dialog.Args.emplace_back("-wipe-data");
                context.Host.Manager.Launch(dialog.AvdName, dialog.Args);
            }
        }
    }

    void BuildAvdListPanel(Context &context) {
        if (context.Shell.Workspace == WorkspacePage::Home && context.Shell.AvdListPanel) {
            BuildAvdListWindow(context);
        }

        BuildDeleteAvdDialog(context);
        BuildWipeAndRunAvdDialog(context);
    }
}
