#include <catch2/catch_test_macros.hpp>

#include "core/avd/system_image.h"

using namespace CoreDeck::Core;
using namespace CoreDeck;

TEST_CASE("ParseRemoteSystemImageLine reads legacy sdkmanager rows", "[system-image]") {
    const auto img = ParseRemoteSystemImageLine(
        "  system-images;android-35;google_apis;x86_64 | 9 | Google APIs Intel x86_64 Atom System Image"
    );

    REQUIRE(img.has_value());
    REQUIRE(img->PackagePath == "system-images;android-35;google_apis;x86_64");
    REQUIRE(img->ApiLevel == "35");
    REQUIRE(img->Variant == "google_apis");
    REQUIRE(img->Abi == "x86_64");
    REQUIRE_FALSE(img->IsInstalled);
}

TEST_CASE("ParseRemoteSystemImageLine reads Android CLI rows and keeps the legacy id", "[system-image]") {
    const auto img = ParseRemoteSystemImageLine(
        "  system-images/android-37.2-beta1/google_apis_playstore_ps16k/arm64-v8a    unknown    ->    1.0.0    16 KB Page Size Google Play ARM 64 v8a System Image"
    );

    REQUIRE(img.has_value());
    REQUIRE(img->PackagePath == "system-images;android-37.2-beta1;google_apis_playstore_ps16k;arm64-v8a");
    REQUIRE(img->ApiLevel == "37.2-beta1");
    REQUIRE(img->Variant == "google_apis_playstore_ps16k");
    REQUIRE(img->Abi == "arm64-v8a");
}

TEST_CASE("ListRemoteSystemImages shows installed images first across API levels", "[system-image]") {
    SdkInfo sdk;
    sdk.SdkManagerPath = COREDECK_PROCESS_FIXTURE;
    const std::vector<SystemImage> installed = {
        {.PackagePath = "system-images;android-33;default;x86_64"},
        {.PackagePath = "system-images;android-35;google_apis_playstore;x86_64"},
    };

    const auto images = ListRemoteSystemImages(sdk, installed);

    REQUIRE(images.size() == 5);
    REQUIRE(images.at(0).PackagePath == installed.at(1).PackagePath);
    REQUIRE(images.at(1).PackagePath == installed.at(0).PackagePath);
    REQUIRE(images.at(2).ApiLevel == "36");
    REQUIRE(images.at(3).PackagePath == "system-images;android-35;default;x86_64");
    REQUIRE(images.at(4).PackagePath == "system-images;android-35;google_apis;x86_64");
}

TEST_CASE("Updating installed images keeps the catalog through removal and reinstall", "[system-image]") {
    SdkInfo sdk;
    sdk.SdkManagerPath = COREDECK_PROCESS_FIXTURE;
    const SystemImage first{.PackagePath = "system-images;android-35;google_apis;x86_64"};
    const SystemImage second{.PackagePath = "system-images;android-33;default;x86_64"};
    auto images = ListRemoteSystemImages(sdk, {first, second});

    UpdateSystemImageCatalog(images, {second});
    REQUIRE(images.size() == 5);
    REQUIRE(images.at(0).PackagePath == second.PackagePath);
    REQUIRE(images.at(0).IsInstalled);
    REQUIRE(images.at(1).ApiLevel == "36");
    REQUIRE(images.at(3).PackagePath == first.PackagePath);
    REQUIRE_FALSE(images.at(3).IsInstalled);

    UpdateSystemImageCatalog(images, {});
    REQUIRE(images.size() == 5);
    REQUIRE(images.at(0).ApiLevel == "36");
    REQUIRE_FALSE(images.back().IsInstalled);

    UpdateSystemImageCatalog(images, {first});
    REQUIRE(images.size() == 5);
    REQUIRE(images.at(0).PackagePath == first.PackagePath);
    REQUIRE(images.at(0).IsInstalled);
}

TEST_CASE("Installed system images remain visible without an SDK Manager listing", "[system-image]") {
    const SystemImage local{.PackagePath = "system-images;android-37.0;google_apis_playstore;arm64-v8a"};
    const auto images = ListRemoteSystemImages({}, {local});

    REQUIRE(images.size() == 1);
    REQUIRE(images.front().PackagePath == local.PackagePath);
    REQUIRE(images.front().ApiLevel == "37.0");
    REQUIRE(images.front().IsInstalled);
}

TEST_CASE("DescribeInstallProgress replaces a clipped sdkmanager archive name", "[system-image]") {
    const std::string package = "system-images;android-35;google_apis_playstore_ps16k;arm64-v8a";

    REQUIRE(
        DescribeInstallProgress(package, "Downloading arm64-v8a-playstore-ps") ==
        "Downloading Android 35 (google_apis_playstore_ps16k, arm64-v8a)"
    );
    REQUIRE(
        DescribeInstallProgress(package, "Unzipping arm64-v8a-playstore-ps") ==
        "Unzipping Android 35 (google_apis_playstore_ps16k, arm64-v8a)"
    );
    REQUIRE(
        DescribeInstallProgress(package, "Starting download...") ==
        "Downloading Android 35 (google_apis_playstore_ps16k, arm64-v8a)"
    );
}

TEST_CASE("DescribeInstallProgress keeps complete sdkmanager status text", "[system-image]") {
    const std::string package = "system-images;android-35;google_apis_playstore;x86_64";

    REQUIRE(DescribeInstallProgress(package, "Downloading x86_64-35_r09.zip...") == "Downloading x86_64-35_r09.zip...");
    REQUIRE(DescribeInstallProgress(package, "Downloading 40.0 MB / 560.0 MB") == "Downloading 40.0 MB / 560.0 MB");
    REQUIRE(DescribeInstallProgress(package, "Unzipping 2 / 5") == "Unzipping 2 / 5");
    REQUIRE(DescribeInstallProgress(package, "Fetch remote repository...") == "Fetch remote repository...");
}

TEST_CASE("ParseRemoteSystemImageLine ignores other packages", "[system-image]") {
    REQUIRE_FALSE(ParseRemoteSystemImageLine("  platforms/android-35    2.0.0    Android SDK Platform 35").has_value());
    REQUIRE_FALSE(ParseRemoteSystemImageLine("  build-tools;34.0.0 | 34.0.0 | Android SDK Build-Tools 34").has_value());
    REQUIRE_FALSE(ParseRemoteSystemImageLine("").has_value());
}
