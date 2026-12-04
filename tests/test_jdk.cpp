#include <catch2/catch_test_macros.hpp>


#include "core/sdk/jdk.h"

using namespace CoreDeck::Core;
using namespace CoreDeck;

namespace {
    const Platform::EnvVar *FindEnv(const Platform::EnvVars &env, const std::string &name) {
        for (const auto &var: env) {
            if (var.Name == name) {
                return &var;
            }
        }
        return nullptr;
    }
}

TEST_CASE("JavaToolEnvironment skips the cmdline-tools version check for JDK 17+", "[jdk]") {
    JdkInfo jdk;
    jdk.JavaHome = "C:/Program Files/Java/jdk-27";
    jdk.MajorVersion = 27;
    jdk.IsFound = true;
    jdk.IsValid = true;

    const Platform::EnvVars env = JavaToolEnvironment(jdk);

    const Platform::EnvVar *skip = FindEnv(env, ENV_SKIP_JDK_VERSION_CHECK);
    REQUIRE(skip != nullptr);
    REQUIRE(skip->Value == "1");
    REQUIRE(FindEnv(env, ENV_JAVA_HOME) != nullptr);
    REQUIRE(FindEnv(env, ENV_JAVA_HOME)->Value == jdk.JavaHome);
}

TEST_CASE("JavaToolEnvironment leaves the cmdline-tools version check in place for older JDKs", "[jdk]") {
    JdkInfo jdk;
    jdk.JavaHome = "/usr/lib/jvm/java-11";
    jdk.MajorVersion = 11;
    jdk.IsFound = true;
    jdk.IsValid = false;

    const Platform::EnvVars env = JavaToolEnvironment(jdk);

    REQUIRE(FindEnv(env, ENV_SKIP_JDK_VERSION_CHECK) == nullptr);
    REQUIRE(FindEnv(env, ENV_JAVA_HOME) != nullptr);
}

TEST_CASE("JavaToolEnvironment is empty without a JDK home", "[jdk]") {
    REQUIRE(JavaToolEnvironment({}).empty());
}

TEST_CASE("November 2026 Java update applies only to the published OpenJDK ranges", "[jdk]") {
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"17.0.5\" 2024-04-16") == "");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"17.0.6\" 2024-04-16") == "17.0.21.1");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"17.0.21\" 2026-10-20") == "17.0.21.1");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"17.0.21.1\" 2026-11-17") == "");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"17.0.22\" 2027-01-20") == "");

    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"21\" 2023-09-19") == "21.0.13.1");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"21.0.13\" 2026-10-20 LTS") == "21.0.13.1");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"21.0.13+8\"") == "21.0.13.1");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"21.0.13.1+2\"") == "");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"21.0.14\"") == "");

    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"25.0.5\"") == "25.0.5.1");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"25.0.5.1\"") == "");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"27\"") == "27.0.1.1");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"27.0.1\"") == "27.0.1.1");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"27.0.1.1\"") == "");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"27.0.2\"") == "");

    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"11.0.2\"") == "");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"22.0.2\"") == "");
    REQUIRE(JdkNovember2026FixedRelease("openjdk version \"1.8.0_432\"") == "");
    REQUIRE(JdkNovember2026FixedRelease("not a version") == "");
}
