#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace stagekit {

enum class TestState { Waiting, Running, Passed, Failed };

struct SuiteTest {
    std::string file;
    std::string name;
    TestState state = TestState::Waiting;
    std::string problem;
    std::string said;
    std::vector<std::string> photos;
    double seconds = 0;
};

struct SuiteReport {
    unsigned suite = 0;
    std::size_t test = 0;
    TestState state = TestState::Waiting;
    std::string problem;
    std::string said;
    std::vector<std::string> photos;
    double seconds = 0;
};

class LiveSuite {
public:
    unsigned begin(std::vector<SuiteTest> tests);
    void hear(const SuiteReport& report);
    void stop(std::string_view reason);

    [[nodiscard]] const std::vector<SuiteTest>& tests() const { return tests_; }
    [[nodiscard]] bool running() const;
    [[nodiscard]] unsigned revision() const { return revision_; }

private:
    std::vector<SuiteTest> tests_;
    unsigned number_ = 0;
    unsigned revision_ = 0;
    bool stopped_ = true;
};

}  // namespace stagekit
