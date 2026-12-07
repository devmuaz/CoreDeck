#include "gui/sdk/jdk_download_section.h"

#include "imgui.h"

#include "core/sdk/jdk.h"
#include "platform/desktop.h"
#include "platform/i18n.h"

namespace CoreDeck::Gui {
    void BuildJdkDownloadSection(const float width) {
        const char *oracleLabel = Platform::Tr("Download Oracle JDK...");
        const char *temurinLabel = Platform::Tr("Download Temurin JDK...");
        if (ImGui::TextLink(oracleLabel)) {
            Platform::OpenUrl(Core::JAVA_JDK21_DOWNLOAD_URL);
        }

        const float linksWidth = ImGui::CalcTextSize(oracleLabel).x + ImGui::GetStyle().ItemSpacing.x + ImGui::CalcTextSize(temurinLabel).x;
        if (linksWidth <= width) {
            ImGui::SameLine();
        }
        if (ImGui::TextLink(temurinLabel)) {
            Platform::OpenUrl(Core::TEMURIN_JDK21_DOWNLOAD_URL);
        }
    }
}
