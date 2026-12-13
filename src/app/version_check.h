//
// Created by AbdulMuaz Aqeel on 18/04/2026.
//

#ifndef COREDECK_APP_VERSION_CHECK_H
#define COREDECK_APP_VERSION_CHECK_H

#include <atomic>
#include <optional>
#include <string>
#include <vector>

namespace CoreDeck::App {
    struct RemoteRelease {
        std::string Version;
        std::string Notes;
        std::vector<std::string> Assets;
    };

    std::optional<RemoteRelease> QueryRemoteNewerVersion(
        bool includeBetaReleases,
        const std::atomic_bool &cancelRequested = {false}
    );

    namespace detail { // NOLINT(readability-identifier-naming)
        int CompareSemanticVersion(const std::string &newVersion, const std::string &currentVersion);

        std::optional<std::string> ParseLatestReleaseTag(const std::string &body);

        std::optional<RemoteRelease> ParseLatestRelease(const std::string &body);

        std::optional<RemoteRelease> SelectNewestRelease(const std::string &body);
    }
}

#endif // COREDECK_APP_VERSION_CHECK_H
