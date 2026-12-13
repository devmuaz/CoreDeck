//
// Created by AbdulMuaz Aqeel on 10/12/2026.
//

#ifndef COREDECK_PLATFORM_MAC_UPDATER_H
#define COREDECK_PLATFORM_MAC_UPDATER_H

#include <span>
#include <string>

namespace CoreDeck::Platform::MacUpdater {

#ifdef COREDECK_MAC_UPDATER
    void SetEnabled(bool enabled);
    bool CanDownload(const std::string &tag, std::span<const std::string> assets);
    void Download(const std::string &tag, const char *repositoryUrl);
    bool IsBusy();
    bool IsCancelling();
    bool IsReadyToRestart();
    void Restart();
    bool IsRestarting();

#else
    inline void SetEnabled(bool /*unused*/) {
    }

    inline bool CanDownload(const std::string & /*tag*/, std::span<const std::string> /*assets*/) {
        return false;
    }

    inline void Download(const std::string & /*tag*/, const char * /*repositoryUrl*/) {
    }

    inline bool IsBusy() {
        return false;
    }

    inline bool IsCancelling() {
        return false;
    }

    inline bool IsReadyToRestart() {
        return false;
    }

    inline void Restart() {
    }

    inline bool IsRestarting() {
        return false;
    }
#endif
}

#endif // COREDECK_PLATFORM_MAC_UPDATER_H
