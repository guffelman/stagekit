#pragma once

#include <algorithm>
#include <atomic>
#include <future>
#include <thread>
#include <vector>

namespace stagekit {

template <typename Work>
void forEachInParallel(std::size_t count, const Work& work) {
    std::atomic<std::size_t> next = 0;
    std::vector<std::future<void>> workers;
    const std::size_t threads = std::max(1U, std::thread::hardware_concurrency());
    for (std::size_t worker = 0; worker < std::min(threads, count); ++worker) {
        workers.push_back(std::async(std::launch::async, [&] {
            for (std::size_t index = next++; index < count; index = next++) {
                work(index);
            }
        }));
    }
    for (std::future<void>& worker : workers) {
        worker.get();
    }
}

}  // namespace stagekit
