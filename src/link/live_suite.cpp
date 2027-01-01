#include "stagekit/link/live_suite.hpp"

#include <algorithm>
#include <utility>

namespace stagekit {
namespace {

bool isFinished(const SuiteTest& test) {
    return test.state == TestState::Passed || test.state == TestState::Failed;
}

}  // namespace

unsigned LiveSuite::begin(std::vector<SuiteTest> tests) {
    tests_ = std::move(tests);
    stopped_ = false;
    ++revision_;
    return ++number_;
}

void LiveSuite::hear(const SuiteReport& report) {
    if (stopped_ || report.suite != number_ || report.test >= tests_.size()) {
        return;
    }
    SuiteTest& test = tests_[report.test];
    const bool isNew = test.state != report.state || test.photos != report.photos;
    if (isFinished(test) || !isNew) {
        return;
    }
    test.state = report.state;
    test.problem = report.problem;
    test.said = report.said;
    test.photos = report.photos;
    test.seconds = report.seconds;
    ++revision_;
}

void LiveSuite::stop(std::string_view reason) {
    if (!running()) {
        return;
    }
    stopped_ = true;
    ++revision_;
    const auto now = std::ranges::find(tests_, TestState::Running, &SuiteTest::state);
    if (now != tests_.end()) {
        now->state = TestState::Failed;
        now->problem = reason;
    }
}

bool LiveSuite::running() const { return !stopped_ && !std::ranges::all_of(tests_, isFinished); }

}  // namespace stagekit
