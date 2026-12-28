//
// Created by AbdulMuaz Aqeel on 19/04/2026.
//

#include <algorithm>
#include <cstddef>
#include <unordered_set>
#include <filesystem>
#include <optional>
#include <sstream>

#include "core/avd/system_image.h"
#include "core/sdk/sdk_manager.h"
#include "platform/i18n.h"
#include "platform/paths.h"
#include "platform/strings.h"

namespace CoreDeck::Core {
    namespace {
        std::string CanonicalSystemImagePackagePath(std::string packagePath) {
            if (packagePath.starts_with("system-images/")) {
                std::ranges::replace(packagePath, '/', ';');
            }
            return packagePath;
        }

        bool InstallStatusNeedsPackageName(const std::string &sdkStatus) {
            if (sdkStatus == "Downloading..." || sdkStatus == "Unzipping..." || sdkStatus == "Starting download...") {
                return true;
            }
            const bool namedTransfer = sdkStatus.starts_with("Downloading ") || sdkStatus.starts_with("Unzipping ");
            if (!namedTransfer || sdkStatus.find(" / ") != std::string::npos) {
                return false;
            }
            // LegacyDownloader prints "Downloading <archive>.zip...". The ellipsis
            // is the last thing cut when the 80-column line overflows.
            return !sdkStatus.ends_with("...");
        }

        void ApplyProgressLine(
            const std::string &packagePath,
            const SdkManagerProgressLine &parsed,
            const std::string &raw,
            const std::shared_ptr<InstallProgressData> &progress
        ) {
            if (!progress) {
                return;
            }

            const std::scoped_lock lock(progress->Mutex);
            if (parsed.HasPercent) {
                progress->Percent = static_cast<float>(parsed.Percent) / 100.0F;
                if (!parsed.Status.empty()) {
                    progress->StatusText = DescribeInstallProgress(packagePath, parsed.Status);
                }
                progress->DetailText = parsed.Status.empty() ? raw : progress->StatusText;
                return;
            }

            if (!raw.empty() && raw.size() <= 512) {
                progress->DetailText = raw;
            }
        }
    }

    std::optional<RemoteSystemImage> ParseRemoteSystemImageLine(const std::string &rawLine) {
        std::string line = rawLine;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        const auto start = line.find_first_not_of(" \t");
        if (start == std::string::npos) {
            return std::nullopt;
        }
        line = line.substr(start);

        if (!line.starts_with("system-images;") && !line.starts_with("system-images/")) {
            return std::nullopt;
        }

        const auto tokenEnd = line.find_first_of(" \t|");
        std::string packagePath = CanonicalSystemImagePackagePath(
            tokenEnd == std::string::npos ? line : line.substr(0, tokenEnd)
        );

        std::vector<std::string> parts;
        std::istringstream partStream(packagePath);
        std::string part;
        while (std::getline(partStream, part, ';')) {
            parts.push_back(part);
        }
        if (parts.size() < 4 || !parts.at(1).starts_with("android-")) {
            return std::nullopt;
        }

        RemoteSystemImage img;
        img.PackagePath = std::move(packagePath);
        img.ApiLevel = parts.at(1).substr(8);
        img.Variant = parts.at(2);
        img.Abi = parts.at(3);
        img.DisplayName = Platform::StrConcat("Android ", img.ApiLevel, " (", img.Variant, ", ", img.Abi, ")");
        return img;
    }

    std::vector<SystemImage> ListSystemImages(const SdkInfo &sdk) {
        std::vector<SystemImage> images;
        if (sdk.SdkPath.empty()) {
            return images;
        }

        const std::string sysImgRoot = Platform::JoinPaths({sdk.SdkPath, "system-images"});
        if (!std::filesystem::exists(sysImgRoot)) {
            return images;
        }

        // Structure: system-images/android-XX/variant/abi/
        for (const auto &apiEntry: std::filesystem::directory_iterator(sysImgRoot)) {
            if (!apiEntry.is_directory()) {
                continue;
            }
            const std::string apiDirName = apiEntry.path().filename().string();

            std::string apiLevel;
            if (apiDirName.starts_with("android-")) {
                apiLevel = apiDirName.substr(8);
            } else {
                continue;
            }

            for (const auto &variantEntry: std::filesystem::directory_iterator(apiEntry.path())) {
                if (!variantEntry.is_directory()) {
                    continue;
                }
                const std::string variant = variantEntry.path().filename().string();

                for (const auto &abiEntry: std::filesystem::directory_iterator(variantEntry.path())) {
                    if (!abiEntry.is_directory()) {
                        continue;
                    }
                    const std::string abi = abiEntry.path().filename().string();

                    const std::string sysImg = Platform::JoinPaths({abiEntry.path().string(), "system.img"});
                    if (!std::filesystem::exists(sysImg)) {
                        continue;
                    }

                    SystemImage img;
                    img.ApiLevel = apiLevel;
                    img.Variant = variant;
                    img.Abi = abi;
                    img.PackagePath = Platform::StrConcat("system-images;", apiDirName, ";", variant, ";", abi);
                    img.DisplayName = Platform::StrConcat("Android ", apiLevel, " (", variant, ", ", abi, ")");
                    images.push_back(img);
                }
            }
        }

        // std::sort moves elements while comparing them. The analyzer reports
        // those members as moved-from even though the comparator only reads them.
        std::ranges::sort(images, [](const SystemImage &a, const SystemImage &b) {
            const int apiA = static_cast<int>(std::strtol(a.ApiLevel.c_str(), nullptr, 10)); // NOLINT(clang-analyzer-cplusplus.Move)
            const int apiB = static_cast<int>(std::strtol(b.ApiLevel.c_str(), nullptr, 10)); // NOLINT(clang-analyzer-cplusplus.Move)
            return apiA > apiB;
        });

        return images;
    }

    std::vector<RemoteSystemImage> ListRemoteSystemImages(
        const SdkInfo &sdk,
        const std::vector<SystemImage> &installedImages
    ) {
        std::vector<RemoteSystemImage> results;
        std::unordered_set<std::string> seenPackages;
        std::istringstream stream(RunSdkManager(sdk, {"--list"}).value_or(""));
        std::string line;
        while (std::getline(stream, line)) {
            auto parsed = ParseRemoteSystemImageLine(line);
            if (!parsed.has_value()) {
                continue;
            }
            if (!seenPackages.insert(parsed->PackagePath).second) {
                continue;
            }

            results.push_back(std::move(*parsed));
        }

        UpdateSystemImageCatalog(results, installedImages);
        return results;
    }

    void UpdateSystemImageCatalog(
        std::vector<RemoteSystemImage> &catalog,
        const std::vector<SystemImage> &installedImages
    ) {
        std::unordered_set<std::string> remaining;
        for (const auto &image: installedImages) {
            remaining.insert(CanonicalSystemImagePackagePath(image.PackagePath));
        }
        for (auto &image: catalog) {
            image.IsInstalled = remaining.erase(image.PackagePath) != 0;
        }
        for (const auto &package: remaining) {
            if (auto image = ParseRemoteSystemImageLine(package)) {
                image->IsInstalled = true;
                catalog.push_back(std::move(*image));
            }
        }

        std::ranges::sort(catalog, [](const RemoteSystemImage &a, const RemoteSystemImage &b) {
            if (a.IsInstalled != b.IsInstalled) {
                return a.IsInstalled;
            }
            const int apiA = static_cast<int>(std::strtol(a.ApiLevel.c_str(), nullptr, 10));
            const int apiB = static_cast<int>(std::strtol(b.ApiLevel.c_str(), nullptr, 10));
            if (apiA != apiB) {
                return apiA > apiB;
            }
            return a.DisplayName < b.DisplayName;
        });
    }

    std::string DescribeInstallProgress(const std::string &packagePath, const std::string &sdkStatus) {
        if (!InstallStatusNeedsPackageName(sdkStatus)) {
            return sdkStatus;
        }

        std::string name;
        if (const auto image = ParseRemoteSystemImageLine(packagePath)) {
            name = image->DisplayName;
        } else if (!packagePath.empty()) {
            name = packagePath;
        } else {
            return sdkStatus;
        }
        if (sdkStatus.starts_with("Unzipping")) {
            return Platform::TrFormat("Unzipping {0}", name);
        }
        return Platform::TrFormat("Downloading {0}", name);
    }

    bool InstallSystemImage(
        const SdkInfo &sdk,
        const std::string &packagePath,
        const std::shared_ptr<InstallProgressData> &progress
    ) {
        if (packagePath.empty()) {
            return false;
        }

        if (progress) {
            const std::scoped_lock lock(progress->Mutex);
            progress->StatusText = DescribeInstallProgress(packagePath, "Starting download...");
            progress->Percent = 0.0F;
        }

        // Semicolon ids. Older sdkmanager requires them. cmdline-tools 23 accepts
        // them and rewrites '/' internally, so one form serves both.
        if (!RunSdkManagerInstall(
                sdk,
                {"--install", packagePath},
                "",
                [&progress, &packagePath](const SdkManagerProgressLine &parsed, const std::string &raw) {
                    ApplyProgressLine(packagePath, parsed, raw, progress);
                }
            )) {
            if (progress) {
                const std::scoped_lock lock(progress->Mutex);
                progress->Finished = true;
                progress->Succeeded = false;
                progress->StatusText = Platform::Tr("Installation Failed!");
            }
            return false;
        }

        // Verify
        std::string fsPath = packagePath;
        std::ranges::replace(fsPath, ';', '/');
        const std::string sysImg = Platform::JoinPaths({sdk.SdkPath, fsPath, "system.img"});
        const bool ok = std::filesystem::exists(sysImg);

        if (progress) {
            const std::scoped_lock lock(progress->Mutex);
            progress->Finished = true;
            progress->Succeeded = ok;
            progress->Percent = ok ? 1.0F : progress->Percent;
            progress->StatusText = ok ? Platform::Tr("Installation Completed!") : Platform::Tr("Installation Failed!");
        }

        return ok;
    }

    bool UninstallSystemImage(const SdkInfo &sdk, const std::string &packagePath) {
        if (packagePath.empty()) {
            return false;
        }

        if (!RunSdkManager(sdk, {"--uninstall", packagePath}, "y\n")) {
            return false;
        }

        std::string fsPath = packagePath;
        std::ranges::replace(fsPath, ';', '/');
        const std::string sysImg = Platform::JoinPaths({sdk.SdkPath, fsPath, "system.img"});
        return !std::filesystem::exists(sysImg);
    }
}
