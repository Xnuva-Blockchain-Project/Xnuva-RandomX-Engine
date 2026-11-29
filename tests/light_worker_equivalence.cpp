#include <xnuva_randomx/engine.h>
#include <array>
#include <chrono>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace xnuva::randomx_foundation;

int main()
{
    try {
        constexpr std::size_t count = 4;
        constexpr std::size_t rounds = 8;
        std::array<std::byte, 32> seed{};
        seed[0] = std::byte{42};
        using Header = std::array<std::byte, 80>;
        std::array<Header, count * rounds> headers{};
        std::array<Digest, count * rounds> expected{}, actual{};
        {
            LightHasher reference{seed};
            for (std::size_t i = 0; i < headers.size(); ++i) {
                headers[i][0] = std::byte(i);
                expected[i] = reference.Hash80ByteHeader(headers[i]);
            }
        }
        for (auto mode : {LightMode::Portable, LightMode::Recommended}) {
            auto start = std::chrono::steady_clock::now();
            LightHasher shared{seed, mode, count};
            auto ready = std::chrono::steady_clock::now();
            if (shared.WorkerCount() != count)
                throw std::runtime_error("Wrong worker count");
            std::array<std::exception_ptr, count> errors{};
            {
                std::array<std::jthread, count> jobs{};
                for (std::size_t w = 0; w < count; ++w) {
                    jobs[w] = std::jthread([&, w] {
                        try {
                            for (std::size_t i = w; i < headers.size(); i += count)
                                actual[i] = shared.Hash80ByteHeaderForWorker(w, headers[i]);
                        } catch (...) { errors[w] = std::current_exception(); }
                    });
                }
            }
            auto done = std::chrono::steady_clock::now();
            for (const auto& error : errors)
                if (error) std::rethrow_exception(error);
            if (actual != expected)
                throw std::runtime_error("Concurrent light digest mismatch");
            if (shared.Hash80ByteHeader(headers[0]) != expected[0])
                throw std::runtime_error("Default worker mismatch");
            bool rejected = false;
            try { (void)shared.Hash80ByteHeaderForWorker(count, headers[0]); }
            catch (const std::out_of_range&) { rejected = true; }
            if (!rejected) throw std::runtime_error("Invalid worker accepted");
            std::cout << "requested=" << (mode == LightMode::Portable ? "portable" : "recommended")
                      << " active=" << (shared.ActiveMode() == LightMode::Portable ? "portable" : "recommended")
                      << " workers=" << count
                      << " startup_ms=" << std::chrono::duration<double, std::milli>(ready-start).count()
                      << " hash_ms=" << std::chrono::duration<double, std::milli>(done-ready).count()
                      << " hashes=" << headers.size() << '\n';
        }
        for (std::size_t n : {std::size_t{0}, std::size_t{17}}) {
            bool rejected = false;
            try { LightHasher bad{seed, LightMode::Portable, n}; }
            catch (const std::invalid_argument&) { rejected = true; }
            if (!rejected) throw std::runtime_error("Invalid worker count accepted");
        }
        std::cout << "PASS: scoped light-worker equivalence; timing is diagnostic only\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
