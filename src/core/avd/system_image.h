//
// Created by AbdulMuaz Aqeel on 19/04/2026.
//

#ifndef COREDECK_CORE_AVD_SYSTEM_IMAGE_H
#define COREDECK_CORE_AVD_SYSTEM_IMAGE_H

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "core/sdk/sdk.h"

namespace CoreDeck::Core {
    struct SystemImage {
        std::string ApiLevel;
        std::string Variant;
        std::string Abi;
        std::string PackagePath;
        std::string DisplayName;
    };

    struct RemoteSystemImage {
        std::string PackagePath;
        std::string ApiLevel;
        std::string Variant;
        std::string Abi;
        std::string DisplayName;
        bool IsInstalled = false;
    };

    struct InstallProgressData {
        std::mutex Mutex;
        float Percent = 0.0F;
        std::string StatusText;
        std::string DetailText;
        bool Finished = false;
        bool Succeeded = false;
    };

    std::vector<SystemImage> ListSystemImages(const SdkInfo &sdk);

    // Reads one sdkmanager --list row. Accepts the legacy id
    // (system-images;android-35;google_apis;x86_64) and the Android CLI id
    // (system-images/android-35/google_apis/x86_64). The returned PackagePath is
    // always the legacy semicolon form, which avdmanager -k and older sdkmanager
    // require. Current sdkmanager accepts that form and rewrites it internally.
    std::optional<RemoteSystemImage> ParseRemoteSystemImageLine(const std::string &line);

    std::vector<RemoteSystemImage> ListRemoteSystemImages(
        const SdkInfo &sdk,
        const std::vector<SystemImage> &installedImages
    );

    // Keep known downloads and include installed packages missing from the SDK Manager listing.
    void UpdateSystemImageCatalog(
        std::vector<RemoteSystemImage> &catalog,
        const std::vector<SystemImage> &installedImages
    );

    // sdkmanager draws progress in a fixed 80-column line and deletes the rest,
    // so a long archive name arrives clipped ("Downloading arm64-v8a-playstore-ps").
    // A clipped download or unzip label is replaced with the package being installed.
    // Byte counts, "Downloading <file>...", and other short messages are kept.
    std::string DescribeInstallProgress(const std::string &packagePath, const std::string &sdkStatus);

    bool InstallSystemImage(
        const SdkInfo &sdk,
        const std::string &packagePath,
        const std::shared_ptr<InstallProgressData> &progress = nullptr
    );

    bool UninstallSystemImage(const SdkInfo &sdk, const std::string &packagePath);
}

#endif // COREDECK_CORE_AVD_SYSTEM_IMAGE_H
