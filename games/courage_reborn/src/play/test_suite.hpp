#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace stagekit::play {

struct TestFile {
    std::string name;
    std::string code;
    std::vector<std::string> tests;
};

struct TestName {
    std::string file;
    std::string test;
    bool operator==(const TestName&) const = default;
};

struct TestResult {
    TestName name;
    std::string problem;
    double seconds = 0;
    std::vector<std::string> said;
    std::vector<std::filesystem::path> photos;
};

struct TestRun {
    std::vector<std::filesystem::path> mods;
    std::filesystem::path disc;
    std::filesystem::path shots;
    std::filesystem::path saved;
};

using SeeResult = std::function<void(const TestResult& result)>;

[[nodiscard]] std::vector<TestFile> readTests(const std::filesystem::path& path);
[[nodiscard]] std::vector<TestName> pickTests(const std::vector<TestFile>& files,
                                              std::string_view only = {});
[[nodiscard]] std::vector<TestResult> runTests(std::vector<TestName> tests,
                                               const std::vector<TestFile>& files,
                                               const TestRun& run, const SeeResult& see = {});
[[nodiscard]] std::string lineOf(const TestResult& result);
[[nodiscard]] std::string reportOf(const std::vector<TestResult>& results);

}  // namespace stagekit::play
