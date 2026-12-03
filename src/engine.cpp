// Copyright (c) 2026 Xnuva Blockchain Project
// Isolated RandomX V2 hashing library; NOT consensus or mining integration.
#include <xnuva_randomx/engine.h>

#include <randomx.h>

#include <memory>
#include <thread>
#include <vector>
#include <algorithm>
#include <mutex>
#include <stdexcept>

namespace xnuva::randomx_foundation {
namespace {
struct CacheDeleter {
    void operator()(randomx_cache* value) const noexcept
    {
        if (value != nullptr) randomx_release_cache(value);
    }
};
struct VMDeleter {
    void operator()(randomx_vm* value) const noexcept
    {
        if (value != nullptr) randomx_destroy_vm(value);
    }
};
using CachePtr = std::unique_ptr<randomx_cache, CacheDeleter>;
using VMPtr = std::unique_ptr<randomx_vm, VMDeleter>;
} // namespace

struct LightHasher::Impl {
    struct Worker {
        VMPtr vm;
        mutable std::mutex mutex;
    };
    CachePtr cache;
    std::vector<std::unique_ptr<Worker>> workers;
    LightMode active_mode{LightMode::Portable};

    bool Initialize(std::span<const std::byte> seed_key, randomx_flags flags,
                    std::size_t worker_count)
    {
        // Every VM must be destroyed before its seed cache.
        workers.clear();
        cache.reset(randomx_alloc_cache(flags));
        if (!cache) return false;
        randomx_init_cache(cache.get(), seed_key.data(), seed_key.size());
        workers.reserve(worker_count);
        for (std::size_t i = 0; i < worker_count; ++i) {
            auto worker = std::make_unique<Worker>();
            worker->vm.reset(randomx_create_vm(
                static_cast<randomx_flags>(flags | RANDOMX_FLAG_V2),
                cache.get(), nullptr));
            if (!worker->vm) {
                workers.clear();
                cache.reset();
                return false;
            }
            workers.push_back(std::move(worker));
        }
        return true;
    }

    explicit Impl(std::span<const std::byte> seed_key, LightMode mode,
                  std::size_t worker_count)
    {
        if (seed_key.empty()) {
            throw std::invalid_argument("RandomX seed key must be nonempty");
        }
        if (mode != LightMode::Portable && mode != LightMode::Recommended) {
            throw std::invalid_argument("Unknown RandomX light mode");
        }
        if (worker_count == 0 || worker_count > 16) {
            throw std::invalid_argument("RandomX light worker count must be between 1 and 16");
        }
        if (mode == LightMode::Recommended) {
            const auto flags = static_cast<randomx_flags>(
                randomx_get_flags() & (RANDOMX_FLAG_HARD_AES |
                    RANDOMX_FLAG_JIT | RANDOMX_FLAG_SECURE |
                    RANDOMX_FLAG_ARGON2));
            if (flags != RANDOMX_FLAG_DEFAULT &&
                Initialize(seed_key, flags, worker_count)) {
                active_mode = LightMode::Recommended;
                return;
            }
        }
        if (!Initialize(seed_key, RANDOMX_FLAG_DEFAULT, worker_count)) {
            throw ResourceError("RandomX V2 light cache or VM allocation failed");
        }
    }
};

LightHasher::LightHasher(std::span<const std::byte> seed_key)
    : LightHasher(seed_key, LightMode::Portable, 1)
{
}

LightHasher::LightHasher(std::span<const std::byte> seed_key, LightMode mode)
    : LightHasher(seed_key, mode, 1)
{
}

LightHasher::LightHasher(std::span<const std::byte> seed_key, LightMode mode,
                         std::size_t worker_count)
    : impl_(std::make_unique<Impl>(seed_key, mode, worker_count))
{
}

LightHasher::~LightHasher() = default;

LightMode LightHasher::ActiveMode() const noexcept
{
    return impl_->active_mode;
}

std::size_t LightHasher::WorkerCount() const noexcept
{
    return impl_->workers.size();
}

Digest LightHasher::Hash(std::span<const std::byte> input) const
{
    return HashForWorker(0, input);
}

Digest LightHasher::HashForWorker(std::size_t worker_index,
                                  std::span<const std::byte> input) const
{
    if (input.empty()) {
        throw std::invalid_argument("RandomX input must be nonempty");
    }
    if (worker_index >= impl_->workers.size()) {
        throw std::out_of_range("Invalid RandomX light worker index");
    }
    auto& worker = *impl_->workers[worker_index];
    std::lock_guard<std::mutex> lock(worker.mutex);
    Digest result{};
    randomx_calculate_hash(worker.vm.get(), input.data(), input.size(),
                           result.data());
    return result;
}

Digest LightHasher::Hash80ByteHeader(
    std::span<const std::byte> serialized_header) const
{
    return Hash80ByteHeaderForWorker(0, serialized_header);
}

Digest LightHasher::Hash80ByteHeaderForWorker(
    std::size_t worker_index,
    std::span<const std::byte> serialized_header) const
{
    if (serialized_header.size() != 80) {
        throw std::invalid_argument(
            "RandomX block header must be exactly 80 serialized bytes");
    }
    return HashForWorker(worker_index, serialized_header);
}


namespace {
struct DatasetDeleter {
    void operator()(randomx_dataset* value) const noexcept
    {
        if (value != nullptr) randomx_release_dataset(value);
    }
};
using DatasetPtr = std::unique_ptr<randomx_dataset, DatasetDeleter>;
} // namespace

struct FullHasher::Impl {
    struct Worker {
        VMPtr vm;
        randomx_flags flags{RANDOMX_FLAG_DEFAULT};
        mutable std::mutex mutex;
    };

    CachePtr cache;
    DatasetPtr dataset;
    std::vector<std::unique_ptr<Worker>> workers;

    explicit Impl(std::span<const std::byte> seed_key,
                  std::size_t worker_count, MiningMode mode, std::stop_token stop, PreparationProgress* progress)
    {
        if (seed_key.empty()) {
            throw std::invalid_argument("RandomX seed key must be nonempty");
        }
        if (worker_count == 0 || worker_count > 16) {
            throw std::invalid_argument(
                "RandomX worker count must be between 1 and 16");
        }

        const auto check_stop = [&] { if (stop.stop_requested()) throw PreparationCancelled{}; };
        if (progress) {
            progress->completed_items.store(0);
            progress->total_items.store(0);
        }
        check_stop();
        const auto recommended = mode == MiningMode::accelerated ? randomx_get_flags() : RANDOMX_FLAG_DEFAULT;
        const auto cache_flags = static_cast<randomx_flags>(recommended & (RANDOMX_FLAG_JIT | RANDOMX_FLAG_ARGON2));
        cache.reset(randomx_alloc_cache(cache_flags));
        if (!cache && cache_flags != RANDOMX_FLAG_DEFAULT)
            cache.reset(randomx_alloc_cache(RANDOMX_FLAG_DEFAULT));
        if (!cache) {
            throw ResourceError("RandomX full-mode cache allocation failed");
        }

        // The upstream cache initialization call itself is not interruptible.
        randomx_init_cache(cache.get(), seed_key.data(), seed_key.size());
        check_stop();

        dataset.reset(randomx_alloc_dataset(RANDOMX_FLAG_DEFAULT));
        if (!dataset) {
            throw ResourceError("RandomX dataset allocation failed");
        }

        const unsigned long count = randomx_dataset_item_count();
        if (count == 0) {
            throw std::runtime_error("RandomX dataset has zero items");
        }

        if (progress) progress->total_items.store(count);

        // Independent, non-overlapping dataset ranges.
        // All workers finish before the V2 mining VM is created.
        constexpr unsigned long max_workers = 8;
        const unsigned long init_worker_count =
            std::min(count, max_workers);

        {
            std::vector<std::jthread> workers;
            workers.reserve(init_worker_count);

            const unsigned long base = count / init_worker_count;
            const unsigned long remainder = count % init_worker_count;

            unsigned long start = 0;

            for (unsigned long i = 0; i < init_worker_count; ++i) {
                const unsigned long items =
                    base + (i < remainder ? 1UL : 0UL);

                workers.emplace_back([&, start, items] {
                    constexpr unsigned long chunk = 16384;
                    for (unsigned long done=0; done<items && !stop.stop_requested();) {
                        const auto length=std::min(chunk,items-done);
                        randomx_init_dataset(dataset.get(),cache.get(),start+done,length);
                        done+=length;
                        if (progress) progress->completed_items.fetch_add(length);
                    }
                });

                start += items;
            }

            // jthread destructors join every worker before
            // dataset use or resource destruction.
        }


        check_stop();
        workers.reserve(worker_count);

        for (std::size_t i = 0; i < worker_count; ++i) {
            check_stop();
            auto worker = std::make_unique<Worker>();

            const unsigned base_flags = RANDOMX_FLAG_V2 | RANDOMX_FLAG_FULL_MEM;
            const unsigned aes = recommended & RANDOMX_FLAG_HARD_AES;
            const unsigned jit = recommended & RANDOMX_FLAG_JIT;
            // Prefer W^X JIT; fall back to hardware AES only, then portable V2.
            for (const auto flags : {base_flags | aes | jit | (jit ? unsigned(RANDOMX_FLAG_SECURE) : 0u),
                                     base_flags | aes, base_flags}) {
                worker->flags=static_cast<randomx_flags>(flags);
                worker->vm.reset(randomx_create_vm(worker->flags,nullptr,dataset.get()));
                if (worker->vm) break;
            }

            if (!worker->vm) {
                throw ResourceError("RandomX V2 mining VM creation failed");
            }

            workers.push_back(std::move(worker));
        }
        check_stop();
    }
};

FullHasher::FullHasher(std::span<const std::byte> seed_key,
                       std::size_t worker_count)
    : FullHasher(seed_key,worker_count,MiningMode::portable)
{
}

FullHasher::FullHasher(std::span<const std::byte> seed_key, std::size_t worker_count,
                       MiningMode mode, std::stop_token stop, PreparationProgress* progress)
    : impl_(std::make_unique<Impl>(seed_key,worker_count,mode,stop,progress))
{
}

FullHasher::~FullHasher() = default;

std::uint32_t FullHasher::WorkerFlags(std::size_t worker_index) const
{
    if (worker_index >= impl_->workers.size()) throw std::out_of_range("Invalid RandomX worker index");
    return static_cast<std::uint32_t>(impl_->workers[worker_index]->flags);
}

Digest FullHasher::Hash(std::span<const std::byte> input) const
{
    return HashForWorker(0, input);
}

Digest FullHasher::Hash80ByteHeader(
    std::span<const std::byte> serialized_header) const
{
    return Hash80ByteHeaderForWorker(0, serialized_header);
}

Digest FullHasher::HashForWorker(
    std::size_t worker_index,
    std::span<const std::byte> input) const
{
    if (input.empty()) {
        throw std::invalid_argument("RandomX input must be nonempty");
    }

    if (worker_index >= impl_->workers.size()) {
        throw std::out_of_range("Invalid RandomX worker index");
    }

    auto& worker = *impl_->workers[worker_index];
    std::lock_guard<std::mutex> lock(worker.mutex);

    Digest result{};
    randomx_calculate_hash(
        worker.vm.get(), input.data(), input.size(), result.data());

    return result;
}

Digest FullHasher::Hash80ByteHeaderForWorker(
    std::size_t worker_index,
    std::span<const std::byte> serialized_header) const
{
    if (serialized_header.size() != 80) {
        throw std::invalid_argument(
            "RandomX block header must be exactly 80 serialized bytes");
    }

    return HashForWorker(worker_index, serialized_header);
}

Digest HashOnce(std::span<const std::byte> seed_key,
                std::span<const std::byte> input)
{
    return LightHasher{seed_key}.Hash(input);
}

} // namespace xnuva::randomx_foundation
