// Copyright (c) 2026 Xnuva Blockchain Project
// Verify cancellation after observable dataset initialization has begun.
#include <xnuva_randomx/engine.h>
#include <array>
#include <chrono>
#include <future>
#include <iostream>
#include <stdexcept>
#include <thread>

using namespace xnuva::randomx_foundation;
using namespace std::chrono_literals;

int main()
{
    const std::array<std::byte,32> seed{};
    PreparationProgress progress;
    std::stop_source stop;
    auto future=std::async(std::launch::async,[&] {
        try {
            FullHasher hasher{seed,4,MiningMode::portable,stop.get_token(),&progress};
            return false;
        } catch(const PreparationCancelled&) {
            return true;
        }
    });
    const auto deadline=std::chrono::steady_clock::now()+60s;
    bool observed=false;
    while (std::chrono::steady_clock::now()<deadline &&
           future.wait_for(0ms)!=std::future_status::ready) {
        const auto completed=progress.completed_items.load();
        const auto total=progress.total_items.load();
        if (completed>0 && completed<total) { observed=true; break; }
        std::this_thread::sleep_for(1ms);
    }
    const auto start=std::chrono::steady_clock::now();
    stop.request_stop();
    const bool cancelled=future.get();
    const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    std::cout << "Dataset items at cancellation completion: " << progress.completed_items.load()
              << " / " << progress.total_items.load() << '\n';
    std::cout << "Cancellation seconds: " << elapsed << '\n';
    if (!observed || !cancelled || progress.completed_items.load()>=progress.total_items.load())
        throw std::runtime_error("FAIL: did not cancel partially prepared dataset");
    std::cout << "PASS: mid-dataset cancellation rejected incomplete dataset\n";
}
