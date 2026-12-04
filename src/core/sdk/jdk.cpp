//
// Created by AbdulMuaz Aqeel on 24/07/2026.
//

#include "core/sdk/jdk.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <unordered_set>

#include "platform/i18n.h"
#include "platform/paths.h"
#include "platform/process.h"
#include "platform/strings.h"

namespace CoreDeck::Core {
    namespace {
#ifdef _WIN32
        constexpr char PATH_SEPARATOR = ';';
#else
        constexpr char PATH_SEPARATOR = ':';
#endif

        std::string FirstLine(const std::string &text) {
            const auto pos = text.find_first_of("\r\n");
            std::string line = (pos == std::string::npos) ? text : text.substr(0, pos);
            while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) {
                line.pop_back();
            }
            return line;
        }

        int ParseMajorVersion(const std::string &output) {
            const auto quote1 = output.find('"');
            if (quote1 == std::string::npos) {
                return 0;
            }
            const auto quote2 = output.find('"', quote1 + 1);
            if (quote2 == std::string::npos) {
                return 0;
            }

            const std::string version = output.substr(quote1 + 1, quote2 - quote1 - 1);

            std::vector<int> parts;
            std::string current;
            for (const char c: version) {
                if (c == '.') {
                    parts.push_back(static_cast<int>(std::strtol(current.c_str(), nullptr, 10)));
                    current.clear();
                } else if (std::isdigit(static_cast<unsigned char>(c))) {
                    current.push_back(c);
                } else {
                    break;
                }
            }
            if (!current.empty()) {
                parts.push_back(static_cast<int>(std::strtol(current.c_str(), nullptr, 10)));
            }

            if (parts.empty()) {
                return 0;
            }
            if (parts.at(0) == 1 && parts.size() >= 2) {
                return parts.at(1);
            }
            return parts.at(0);
        }

        struct JdkRelease {
            int Part[4] = {};
            bool Parsed = false;
        };

        JdkRelease ParseJdkRelease(const std::string_view text) {
            std::string_view version = text;
            const size_t quote1 = text.find('"');
            if (quote1 != std::string_view::npos) {
                const size_t quote2 = text.find('"', quote1 + 1);
                if (quote2 != std::string_view::npos) {
                    version = text.substr(quote1 + 1, quote2 - quote1 - 1);
                }
            }

            JdkRelease release;
            int index = 0;
            std::string current;
            const auto flush = [&] {
                if (current.empty() || index >= 4) {
                    current.clear();
                    return;
                }
                release.Part[index] = static_cast<int>(std::strtol(current.c_str(), nullptr, 10));
                current.clear();
                index += 1;
                release.Parsed = true;
            };
            for (const char c: version) {
                if (std::isdigit(static_cast<unsigned char>(c))) {
                    current.push_back(c);
                } else if (c == '.') {
                    flush();
                } else {
                    break;
                }
            }
            flush();
            return release;
        }

        int CompareJdkRelease(const JdkRelease &left, const JdkRelease &right) {
            for (int index = 0; index < 4; ++index) {
                if (left.Part[index] != right.Part[index]) {
                    return left.Part[index] < right.Part[index] ? -1 : 1;
                }
            }
            return 0;
        }

        constexpr JdkRelease MakeJdkRelease(const int major, const int minor, const int security, const int patch) {
            JdkRelease release;
            release.Part[0] = major;
            release.Part[1] = minor;
            release.Part[2] = security;
            release.Part[3] = patch;
            release.Parsed = true;
            return release;
        }

        struct JdkAffectedRange {
            JdkRelease FirstInclusive;
            JdkRelease FixedExclusive;
            const char *FixedRelease = nullptr;
        };

        enum class JdkSecurityCpu : uint8_t {
            All,
            X86_64,
            ARM64,
            Undefined,
        };

        struct JdkSecurityAdvisory {
            JdkSecurityCpu Cpu = JdkSecurityCpu::All;
            const char *(*UpdateName)() = nullptr;
            const JdkAffectedRange *Ranges = nullptr;
            std::size_t RangeCount = 0;
        };

        constexpr JdkAffectedRange NOVEMBER_2026_RANGES[] = {
            {
                .FirstInclusive = MakeJdkRelease(17, 0, 6, 0),
                .FixedExclusive = MakeJdkRelease(17, 0, 21, 1),
                .FixedRelease = "17.0.21.1",
            },
            {
                .FirstInclusive = MakeJdkRelease(21, 0, 0, 0),
                .FixedExclusive = MakeJdkRelease(21, 0, 13, 1),
                .FixedRelease = "21.0.13.1",
            },
            {
                .FirstInclusive = MakeJdkRelease(25, 0, 0, 0),
                .FixedExclusive = MakeJdkRelease(25, 0, 5, 1),
                .FixedRelease = "25.0.5.1",
            },
            {
                .FirstInclusive = MakeJdkRelease(27, 0, 0, 0),
                .FixedExclusive = MakeJdkRelease(27, 0, 1, 1),
                .FixedRelease = "27.0.1.1",
            },
        };

        const char *November2026UpdateName() {
            return Platform::Tr("November 2026 Java security update");
        }

        const JdkSecurityAdvisory JDK_SECURITY_ADVISORIES[] = {
            {
                .Cpu = JdkSecurityCpu::X86_64,
                .UpdateName = November2026UpdateName,
                .Ranges = NOVEMBER_2026_RANGES,
                .RangeCount = std::size(NOVEMBER_2026_RANGES),
            },
        };

        const char *FixedReleaseInRanges(const JdkRelease &release, const JdkAffectedRange *ranges, const std::size_t count) {
            if (!release.Parsed || ranges == nullptr) {
                return nullptr;
            }
            for (std::size_t index = 0; index < count; ++index) {
                const JdkAffectedRange &range = ranges[index];
                if (CompareJdkRelease(release, range.FirstInclusive) >= 0 && CompareJdkRelease(release, range.FixedExclusive) < 0) {
                    return range.FixedRelease;
                }
            }
            return nullptr;
        }

        JdkSecurityCpu HostCpu() {
#if defined(__x86_64__) || defined(_M_X64)
            return JdkSecurityCpu::X86_64;
#elif defined(__aarch64__) || defined(__arm64__) || defined(_M_ARM64)
            return JdkSecurityCpu::ARM64;
#else
            return JdkSecurityCpu::Undefined;
#endif
        }

        bool AdvisoryAppliesHere(const JdkSecurityCpu cpu) {
            return cpu == JdkSecurityCpu::All || cpu == HostCpu();
        }

        std::string JavaBinaryIn(const std::string &home) {
            return Platform::JoinPaths({home, "bin", Platform::WithExecutableExtension("java")});
        }

        void AddSubdirCandidates(
            std::vector<std::string> &out,
            const std::string &parent,
            const std::string &suffix
        ) {
            std::error_code ec;
            if (!std::filesystem::exists(parent, ec) || !std::filesystem::is_directory(parent, ec)) {
                return;
            }
            for (const auto &entry: std::filesystem::directory_iterator(parent, ec)) {
                if (ec) {
                    break;
                }
                if (!entry.is_directory(ec)) {
                    continue;
                }
                out.push_back(suffix.empty() ? entry.path().string() : Platform::JoinPaths({entry.path().string(), suffix}));
            }
        }

        bool IsHomebrewOpenJdkName(const std::string &name) {
            return name == "openjdk" || name.starts_with("openjdk@");
        }

        // Homebrew's openjdk formula is not visible to /usr/libexec/java_home unless the user
        // symlinks it into JavaVirtualMachines. The opt prefix still has the install.
        void AddHomebrewOpenJdkHomes(std::vector<std::string> &homes, const std::string &optPrefix) {
            std::error_code ec;
            if (!std::filesystem::exists(optPrefix, ec) || !std::filesystem::is_directory(optPrefix, ec)) {
                return;
            }
            for (const auto &entry: std::filesystem::directory_iterator(optPrefix, ec)) {
                if (ec) {
                    break;
                }
                if (!entry.is_directory(ec)) {
                    continue;
                }
                const std::string name = entry.path().filename().string();
                if (!IsHomebrewOpenJdkName(name)) {
                    continue;
                }
                homes.push_back(Platform::JoinPaths({entry.path().string(), "libexec", "openjdk.jdk", "Contents", "Home"}));
            }
        }

        void AddJavaHomeToolCandidates(std::vector<std::string> &homes) {
            if (!std::filesystem::exists("/usr/libexec/java_home")) {
                return;
            }
            const std::string out = Platform::RunCommandArgs("/usr/libexec/java_home", {"-V"});
            std::size_t start = 0;
            while (start < out.size()) {
                const std::size_t end = out.find('\n', start);
                std::string line = out.substr(start, end == std::string::npos ? std::string::npos : end - start);
                start = end == std::string::npos ? out.size() : end + 1;
                while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) {
                    line.pop_back();
                }
                std::size_t begin = 0;
                while (begin < line.size() && (line.at(begin) == ' ' || line.at(begin) == '\t')) {
                    ++begin;
                }
                if (begin >= line.size()) {
                    continue;
                }
                if (line.at(begin) == '/') {
                    homes.push_back(line.substr(begin));
                    continue;
                }
                const auto slash = line.rfind(" /");
                if (slash != std::string::npos) {
                    homes.push_back(line.substr(slash + 1));
                }
            }
        }

        std::vector<std::string> CandidateJdkHomes() {
            std::vector<std::string> homes;
            const std::string home = Platform::GetHomeDirectory();

#ifdef _WIN32
            const char *programFiles = std::getenv(Platform::ENV_PROGRAM_FILES);
            const char *localAppData = std::getenv(Platform::ENV_LOCALAPPDATA);
            if (programFiles) {
                const std::string pf(programFiles);
                AddSubdirCandidates(homes, Platform::JoinPaths({pf, "Java"}), "");
                AddSubdirCandidates(homes, Platform::JoinPaths({pf, "Eclipse Adoptium"}), "");
                AddSubdirCandidates(homes, Platform::JoinPaths({pf, "Microsoft"}), "");
                AddSubdirCandidates(homes, Platform::JoinPaths({pf, "Amazon Corretto"}), "");
                AddSubdirCandidates(homes, Platform::JoinPaths({pf, "Zulu"}), "");
                homes.push_back(Platform::JoinPaths({pf, "Android", "Android Studio", "jbr"}));
            }
            if (localAppData) {
                homes.push_back(Platform::JoinPaths({std::string(localAppData), "Programs", "Android Studio", "jbr"}));
            }
#elif __APPLE__
            AddSubdirCandidates(homes, "/Library/Java/JavaVirtualMachines", "Contents/Home");
            if (!home.empty()) {
                AddSubdirCandidates(homes, Platform::JoinPaths({home, "Library", "Java", "JavaVirtualMachines"}), "Contents/Home");
            }
            homes.emplace_back("/Applications/Android Studio.app/Contents/jbr/Contents/Home");
            AddHomebrewOpenJdkHomes(homes, "/opt/homebrew/opt");
            AddHomebrewOpenJdkHomes(homes, "/usr/local/opt");
            AddJavaHomeToolCandidates(homes);
#else
            AddSubdirCandidates(homes, "/usr/lib/jvm", "");
            AddSubdirCandidates(homes, "/usr/lib64/jvm", "");
            AddSubdirCandidates(homes, "/opt", "");
            homes.emplace_back("/opt/android-studio/jbr");
            homes.emplace_back("/usr/local/android-studio/jbr");
            if (!home.empty()) {
                homes.push_back(Platform::JoinPaths({home, "android-studio", "jbr"}));
            }
#endif
            return homes;
        }

        JdkInfo FindBestDetectedJdk() {
            JdkInfo bestValid;
            JdkInfo bestAny;

            for (const auto &candidate: CandidateJdkHomes()) {
                if (candidate.empty()) {
                    continue;
                }
                JdkInfo info = InspectJdk(candidate);
                if (!info.IsFound) {
                    continue;
                }
                info.Source = JdkSource::Detected;

                if (info.MajorVersion > bestAny.MajorVersion) {
                    bestAny = info;
                }
                if (info.IsValid && info.MajorVersion > bestValid.MajorVersion) {
                    bestValid = info;
                }
            }

            return bestValid.IsFound ? bestValid : bestAny;
        }

        std::string CanonicalJdkHome(const std::string &home) {
            std::error_code error;
            const std::filesystem::path canonical = std::filesystem::weakly_canonical(home, error);
            if (!error && !canonical.empty()) {
                return canonical.string();
            }
            return home;
        }
    }

    JdkInfo InspectJdk(const std::string &javaHome) {
        JdkInfo info;
        if (javaHome.empty()) {
            return info;
        }

        std::string home = javaHome;
        std::string javaBin = JavaBinaryIn(home);

        if (!std::filesystem::exists(javaBin)) {

            const std::string altHome = Platform::JoinPaths({javaHome, "Contents", "Home"});
            if (const std::string altBin = JavaBinaryIn(altHome); std::filesystem::exists(altBin)) {
                home = altHome;
                javaBin = altBin;
            } else {
                info.JavaHome = javaHome;
                return info;
            }
        }

        info.JavaHome = home;
        info.JavaBin = javaBin;
        info.IsFound = true;

        const std::string output = Platform::RunCommandArgs(javaBin, {"-version"});
        info.VersionString = FirstLine(output);
        info.MajorVersion = ParseMajorVersion(output);
        info.IsValid = info.MajorVersion >= JDK_MINIMUM_MAJOR;
        return info;
    }

    JdkInfo DetectJdk(const std::string_view savedHome) {

        if (const std::string override(savedHome); !override.empty()) {
            JdkInfo info = InspectJdk(override);
            info.JavaHome = info.JavaHome.empty() ? override : info.JavaHome;
            info.Source = JdkSource::Override;
            return info;
        }

        if (const char *javaHomeEnv = std::getenv(ENV_JAVA_HOME); javaHomeEnv && *javaHomeEnv) { // NOLINT(concurrency-mt-unsafe)
            JdkInfo info = InspectJdk(javaHomeEnv);
            if (info.IsFound) {
                info.Source = JdkSource::JavaHomeEnv;
                if (info.IsValid) {
                    return info;
                }

                if (JdkInfo detected = FindBestDetectedJdk(); detected.IsValid) {
                    return detected;
                }
                return info;
            }
        }

        return FindBestDetectedJdk();
    }

    std::vector<JdkInfo> ListInstalledJdks(const std::string_view savedHome) {
        std::vector<std::string> homes = CandidateJdkHomes();
        if (!savedHome.empty()) {
            homes.insert(homes.begin(), std::string(savedHome));
        }
        if (const char *javaHomeEnv = std::getenv(ENV_JAVA_HOME); javaHomeEnv != nullptr && javaHomeEnv[0] != '\0') { // NOLINT(concurrency-mt-unsafe)
            homes.insert(homes.begin(), javaHomeEnv);
        }

        std::vector<JdkInfo> found;
        std::unordered_set<std::string> seen;
        for (const auto &candidate: homes) {
            if (candidate.empty()) {
                continue;
            }
            JdkInfo info = InspectJdk(candidate);
            if (!info.IsFound) {
                continue;
            }
            info.Source = JdkSource::Detected;
            if (!seen.insert(CanonicalJdkHome(info.JavaHome)).second) {
                continue;
            }
            found.push_back(std::move(info));
        }

        std::ranges::sort(found, [](const JdkInfo &a, const JdkInfo &b) {
            if (a.IsValid != b.IsValid) {
                return a.IsValid;
            }
            if (a.MajorVersion != b.MajorVersion) {
                return a.MajorVersion > b.MajorVersion;
            }
            return a.JavaHome < b.JavaHome;
        });
        return found;
    }

    bool ShouldApplyJdk(const JdkInfo &jdk) {
        if (!jdk.IsFound || jdk.JavaHome.empty()) {
            return false;
        }
        switch (jdk.Source) {
            case JdkSource::Override:
            case JdkSource::JavaHomeEnv:
                return true;
            case JdkSource::Detected:
                return jdk.IsValid;
            case JdkSource::None:
            default:
                return false;
        }
    }

    std::string JdkExecutablePath(const JdkInfo &jdk, const std::string &tool) {
        if (jdk.JavaHome.empty() || tool.empty()) {
            return {};
        }
        return Platform::JoinPaths({jdk.JavaHome, "bin", Platform::WithExecutableExtension(tool)});
    }

    Platform::EnvVars JavaToolEnvironment(const JdkInfo &jdk) {
        Platform::EnvVars env;
        if (jdk.JavaHome.empty()) {
            return env;
        }

        env.push_back({.Name = ENV_JAVA_HOME, .Value = jdk.JavaHome});

        // The Windows sdkmanager/avdmanager/apkanalyzer scripts encode "17.0" as 170
        // and compare with `lss`. `java version "27"` has no minor component, so the
        // script stores 27 and exits before Java starts. CoreDeck already requires
        // JDK 17 or newer.
        if (jdk.MajorVersion >= JDK_MINIMUM_MAJOR) {
            env.push_back({.Name = ENV_SKIP_JDK_VERSION_CHECK, .Value = "1"});
        }

        std::string binDir;
        if (!jdk.JavaBin.empty()) {
            binDir = std::filesystem::path(jdk.JavaBin).parent_path().string();
        } else {
            binDir = Platform::JoinPaths({jdk.JavaHome, "bin"});
        }

        if (!binDir.empty()) {
            std::string newPath = binDir;
            if (const char *existing = std::getenv(Platform::ENV_PATH); existing && *existing) { // NOLINT(concurrency-mt-unsafe)
                newPath.push_back(PATH_SEPARATOR);
                newPath += existing;
            }
            env.push_back({.Name = Platform::ENV_PATH, .Value = newPath});
        }

        return env;
    }

    bool SameJdkHome(const std::string &left, const std::string &right) {
        if (left == right) {
            return true;
        }
        std::error_code error;
        const std::filesystem::path canonicalLeft = std::filesystem::weakly_canonical(left, error);
        const std::filesystem::path canonicalRight = std::filesystem::weakly_canonical(right, error);
        return !canonicalLeft.empty() && canonicalLeft == canonicalRight;
    }

    std::string JavaRuntimeLabel(const JdkInfo &jdk) {
        const std::string lower = Platform::LowerCopy(jdk.VersionString);
        const char *vendor = lower.find("openjdk") != std::string::npos ? Platform::Tr("OpenJDK") : Platform::Tr("Java");
        if (jdk.MajorVersion > 0) {
            return Platform::TrFormat("{0} {1}", vendor, std::to_string(jdk.MajorVersion));
        }
        if (!jdk.VersionString.empty()) {
            return jdk.VersionString;
        }
        return vendor;
    }

    std::string JdkNovember2026FixedRelease(const std::string_view versionText) {
        const char *fixed = FixedReleaseInRanges(ParseJdkRelease(versionText), NOVEMBER_2026_RANGES, std::size(NOVEMBER_2026_RANGES));
        return fixed == nullptr ? std::string{} : std::string(fixed);
    }

    JdkSecurityGuidance JdkSecurityUpdateGuidance(const JdkInfo &jdk) {
        if (!jdk.IsFound || !jdk.IsValid) {
            return {};
        }
        const JdkRelease release = ParseJdkRelease(jdk.VersionString);
        for (const JdkSecurityAdvisory &advisory: JDK_SECURITY_ADVISORIES) {
            if (!AdvisoryAppliesHere(advisory.Cpu) || advisory.UpdateName == nullptr) {
                continue;
            }
            const char *fixed = FixedReleaseInRanges(release, advisory.Ranges, advisory.RangeCount);
            if (fixed == nullptr) {
                continue;
            }
            const std::string updateName = advisory.UpdateName();
            const std::string version = jdk.VersionString.empty() ? std::to_string(jdk.MajorVersion) : jdk.VersionString;
            return {
                .Message = Platform::TrFormat(
                    "Found {0}. It is missing the {1}. Install JDK {2} or a newer build.",
                    version,
                    updateName,
                    fixed
                ),
                .UpdateName = updateName,
            };
        }
        return {};
    }

    void ApplyJdkToSdk(SdkInfo &sdk, const JdkInfo &jdk) {
        if (ShouldApplyJdk(jdk)) {
            sdk.ToolEnv = JavaToolEnvironment(jdk);
        } else {
            sdk.ToolEnv.clear();
        }
    }
}
