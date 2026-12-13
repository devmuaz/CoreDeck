#include <catch2/catch_test_macros.hpp>

#include "app/version_check.h"

using namespace CoreDeck::App::detail;
using namespace CoreDeck;

TEST_CASE("CompareSemanticVersion reports equality", "[version_check][semver]") {
    REQUIRE(CompareSemanticVersion("1.0.0", "1.0.0") == 0);
    REQUIRE(CompareSemanticVersion("0.0.0", "0.0.0") == 0);
}

TEST_CASE("CompareSemanticVersion orders by major, minor, patch", "[version_check][semver]") {
    REQUIRE(CompareSemanticVersion("2.0.0", "1.9.9") == 1);
    REQUIRE(CompareSemanticVersion("1.2.0", "1.1.9") == 1);
    REQUIRE(CompareSemanticVersion("1.0.2", "1.0.1") == 1);

    REQUIRE(CompareSemanticVersion("1.0.0", "2.0.0") == -1);
    REQUIRE(CompareSemanticVersion("1.1.0", "1.2.0") == -1);
    REQUIRE(CompareSemanticVersion("1.0.1", "1.0.2") == -1);
}

TEST_CASE("CompareSemanticVersion compares numerically, not lexically", "[version_check][semver]") {
    REQUIRE(CompareSemanticVersion("2.10.0", "2.2.0") == 1);
    REQUIRE(CompareSemanticVersion("1.0.10", "1.0.9") == 1);
    REQUIRE(CompareSemanticVersion("11.0.0", "9.9.9") == 1);
}

TEST_CASE("CompareSemanticVersion strips leading v/V", "[version_check][semver]") {
    REQUIRE(CompareSemanticVersion("v1.2.3", "1.2.3") == 0);
    REQUIRE(CompareSemanticVersion("V1.2.3", "1.2.3") == 0);
    REQUIRE(CompareSemanticVersion("v2.0.0", "v1.0.0") == 1);
}

TEST_CASE("CompareSemanticVersion pads missing components with zero", "[version_check][semver]") {
    REQUIRE(CompareSemanticVersion("1.0", "1.0.0") == 0);
    REQUIRE(CompareSemanticVersion("1", "1.0.0") == 0);
    REQUIRE(CompareSemanticVersion("2.0", "1.9.9") == 1);
}

TEST_CASE("CompareSemanticVersion treats pre-release as lower than matching stable", "[version_check][semver]") {
    REQUIRE(CompareSemanticVersion("1.0.0-beta", "1.0.0") == -1);
    REQUIRE(CompareSemanticVersion("1.0.0", "1.0.0-beta") == 1);
    REQUIRE(CompareSemanticVersion("v0.14.0", "v0.14.0-beta.1") == 1);
    REQUIRE(CompareSemanticVersion("v0.14.0-beta.1", "v0.14.0") == -1);
    REQUIRE(CompareSemanticVersion("v0.14.1", "v0.14.0-beta.1") == 1);
    REQUIRE(CompareSemanticVersion("2.0.0-beta", "1.9.9") == 1);
    REQUIRE(CompareSemanticVersion("1.0.0-beta", "2.0.0") == -1);
}

TEST_CASE("CompareSemanticVersion orders pre-release identifiers", "[version_check][semver]") {
    REQUIRE(CompareSemanticVersion("1.0.0-beta.1", "v1.0.0-beta.1") == 0);
    REQUIRE(CompareSemanticVersion("1.0.0-beta.2", "1.0.0-beta.1") == 1);
    REQUIRE(CompareSemanticVersion("1.0.0-beta.1", "1.0.0-beta.2") == -1);
    REQUIRE(CompareSemanticVersion("1.0.0-beta.10", "1.0.0-beta.2") == 1);
    REQUIRE(CompareSemanticVersion("1.0.0-beta", "1.0.0-beta.1") == -1);
    REQUIRE(CompareSemanticVersion("1.0.0-rc1", "1.0.0-alpha") == 1);
}

TEST_CASE("CompareSemanticVersion handles empty strings as 0.0.0", "[version_check][semver]") {
    REQUIRE(CompareSemanticVersion("", "1.0.0") == -1);
    REQUIRE(CompareSemanticVersion("1.0.0", "") == 1);
    REQUIRE(CompareSemanticVersion("", "") == 0);
}

TEST_CASE("ParseLatestReleaseTag extracts tag_name from a valid GitHub response", "[version_check][parse]") {
    const auto tag = ParseLatestReleaseTag(R"({"tag_name":"v1.2.3"})");
    REQUIRE(tag.has_value());
    REQUIRE(tag.value() == "v1.2.3");
}

TEST_CASE("ParseLatestReleaseTag still parses when extra fields are present", "[version_check][parse]") {
    const auto tag = ParseLatestReleaseTag(
        R"({"tag_name":"v2.0.0","name":"Release 2.0","body":"notes","draft":false})"
    );
    REQUIRE(tag.has_value());
    REQUIRE(tag.value() == "v2.0.0");
}

TEST_CASE("ParseLatestReleaseTag rejects an empty tag_name", "[version_check][parse]") {
    REQUIRE_FALSE(ParseLatestReleaseTag(R"({"tag_name":""})").has_value());
}

TEST_CASE("ParseLatestReleaseTag rejects malformed JSON", "[version_check][parse]") {
    REQUIRE_FALSE(ParseLatestReleaseTag("not json at all").has_value());
    REQUIRE_FALSE(ParseLatestReleaseTag("{").has_value());
    REQUIRE_FALSE(ParseLatestReleaseTag("").has_value());
}

TEST_CASE("ParseLatestReleaseTag rejects JSON missing tag_name", "[version_check][parse]") {
    REQUIRE_FALSE(ParseLatestReleaseTag(R"({"name":"Release 1.0"})").has_value());
}

TEST_CASE("SelectNewestRelease chooses the greatest tag and keeps betas", "[version_check][parse]") {
    const char *body = R"([
        {"tag_name":"v0.14.0","body":"stable","draft":false,"prerelease":false},
        {"tag_name":"v0.15.0-beta.2","body":"beta two","draft":false,"prerelease":true},
        {"tag_name":"v0.15.0-beta.10","body":"beta ten","draft":false,"prerelease":true}
    ])";
    const auto release = SelectNewestRelease(body);
    REQUIRE(release.has_value());
    REQUIRE(release->Version == "v0.15.0-beta.10");
    REQUIRE(release->Notes == "beta ten");
}

TEST_CASE("SelectNewestRelease prefers a stable tag over an earlier beta of the same version", "[version_check][parse]") {
    const char *body = R"([
        {"tag_name":"v0.15.0-beta.2","body":"beta","draft":false,"prerelease":true},
        {"tag_name":"v0.15.0","body":"stable","draft":false,"prerelease":false},
        {"tag_name":"v0.14.9","body":"older","draft":false,"prerelease":false}
    ])";
    const auto release = SelectNewestRelease(body);
    REQUIRE(release.has_value());
    REQUIRE(release->Version == "v0.15.0");
    REQUIRE(release->Notes == "stable");
}

TEST_CASE("SelectNewestRelease skips drafts and empty tags", "[version_check][parse]") {
    const char *body = R"([
        {"tag_name":"v0.16.0","body":"draft","draft":true,"prerelease":false},
        {"tag_name":"","body":"empty","draft":false,"prerelease":false},
        {"tag_name":"v0.15.0-beta.1","body":"beta","draft":false,"prerelease":true}
    ])";
    const auto release = SelectNewestRelease(body);
    REQUIRE(release.has_value());
    REQUIRE(release->Version == "v0.15.0-beta.1");
}

TEST_CASE("SelectNewestRelease keeps the changelog above the last separator", "[version_check][parse]") {
    const char *body =
        R"([{"tag_name":"v0.15.0-beta.1","draft":false,"prerelease":true,"body":"### CoreDeck v0.15.0-beta.1\n\n- Faster boot\n---\nDownload the archive\n"}])";
    const auto release = SelectNewestRelease(body);
    REQUIRE(release.has_value());
    REQUIRE(release->Notes == "### CoreDeck v0.15.0-beta.1\n\n- Faster boot");
}

TEST_CASE("SelectNewestRelease accepts a release that omits draft", "[version_check][parse]") {
    const auto release = SelectNewestRelease(R"([{"tag_name":"v0.15.0-beta.1","body":"notes","html_url":"https://example.test"}])");
    REQUIRE(release.has_value());
    REQUIRE(release->Version == "v0.15.0-beta.1");
    REQUIRE(release->Notes == "notes");
}

TEST_CASE("SelectNewestRelease treats a null body as empty notes", "[version_check][parse]") {
    const auto release = SelectNewestRelease(R"([{"tag_name":"v0.15.0-beta.1","body":null,"draft":false}])");
    REQUIRE(release.has_value());
    REQUIRE(release->Version == "v0.15.0-beta.1");
    REQUIRE(release->Notes.empty());
}

TEST_CASE("Release discovery keeps the selected release's asset names", "[version_check][parse]") {
    const std::string body = R"({"tag_name":"v1.2.3","assets":[
        {"name":"coredeck-darwin-arm64.xml","size":1024},
        {"name":"coredeck-darwin-arm64.dmg","size":2048}
    ]})";
    const std::vector<std::string> assets{"coredeck-darwin-arm64.xml", "coredeck-darwin-arm64.dmg"};

    const auto latest = ParseLatestRelease(body);
    REQUIRE(latest.has_value());
    REQUIRE(latest->Assets == assets);

    const auto newest = SelectNewestRelease("[" + body + R"(,{"tag_name":"v1.2.2"}])");
    REQUIRE(newest.has_value());
    REQUIRE(newest->Assets == assets);
}

TEST_CASE("SelectNewestRelease rejects payloads that are not a release list", "[version_check][parse]") {
    REQUIRE_FALSE(SelectNewestRelease("not json").has_value());
    REQUIRE_FALSE(SelectNewestRelease("{").has_value());
    REQUIRE_FALSE(SelectNewestRelease("").has_value());
    REQUIRE_FALSE(SelectNewestRelease("[]").has_value());
    REQUIRE_FALSE(SelectNewestRelease(R"({"tag_name":"v1.0.0"})").has_value());
}
