//
// Created by AbdulMuaz Aqeel on 24/07/2026.
//

#ifndef COREDECK_CORE_SDK_JDK_H
#define COREDECK_CORE_SDK_JDK_H

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/sdk/sdk.h"
#include "platform/env.h"

namespace CoreDeck::Core {
    constexpr int JDK_MINIMUM_MAJOR = 17;
    constexpr int JDK_RECOMMENDED_MAJOR = 21;
    constexpr const char *JAVA_JDK21_DOWNLOAD_URL = "https://www.oracle.com/java/technologies/downloads/#java21";
    constexpr const char *TEMURIN_JDK21_DOWNLOAD_URL = "https://adoptium.net/temurin/releases/?package=jdk&version=21";
    constexpr const char *ENV_JAVA_HOME = "JAVA_HOME";
    constexpr const char *ENV_SKIP_JDK_VERSION_CHECK = "SKIP_JDK_VERSION_CHECK";

    enum class JdkSource : uint8_t {
        None,
        Override,
        JavaHomeEnv,
        Detected,
    };

    struct JdkInfo {
        std::string JavaHome;
        std::string JavaBin;
        std::string VersionString;
        int MajorVersion = 0;
        bool IsFound = false;
        bool IsValid = false;
        JdkSource Source = JdkSource::None;
    };

    JdkInfo DetectJdk(std::string_view savedHome = {});

    // Every JDK found on this machine, newest usable install first.
    // Homes that point at the same directory are listed once.
    std::vector<JdkInfo> ListInstalledJdks(std::string_view savedHome = {});

    JdkInfo InspectJdk(const std::string &javaHome);

    bool SameJdkHome(const std::string &left, const std::string &right);

    std::string JavaRuntimeLabel(const JdkInfo &jdk);

    // The release that contains the 17 November 2026 Java security update for
    // this `java -version` text, such as "21.0.13.1". Empty when the version
    // is outside the affected OpenJDK 17, 21, 25, and 27 ranges. This ignores
    // the CPU; the user-facing notice is JdkSecurityUpdateGuidance.
    std::string JdkNovember2026FixedRelease(std::string_view versionText);

    struct JdkSecurityGuidance {
        std::string Message;
        std::string UpdateName;
    };

    JdkSecurityGuidance JdkSecurityUpdateGuidance(const JdkInfo &jdk);

    bool ShouldApplyJdk(const JdkInfo &jdk);

    Platform::EnvVars JavaToolEnvironment(const JdkInfo &jdk);

    std::string JdkExecutablePath(const JdkInfo &jdk, const std::string &tool);

    void ApplyJdkToSdk(SdkInfo &sdk, const JdkInfo &jdk);
}

#endif // COREDECK_CORE_SDK_JDK_H
