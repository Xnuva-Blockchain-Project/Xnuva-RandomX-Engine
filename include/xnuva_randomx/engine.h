// Copyright (c) 2026 Xnuva Blockchain Project
// Experimental shared RandomX v2 adapter. No chain consensus/activation logic.
// BSD-style upstream RandomX license must remain with its dependency.
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stop_token>
#include <stdexcept>

namespace xnuva::randomx_foundation {

using Digest = std::array<std::uint8_t, 32>;

// Local resource failure, never evidence of an invalid remote proof.
class ResourceError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Performance policy only; both modes must produce identical V2 digests.
enum class LightMode { Portable, Recommended };

// Deterministic RandomX V2 *raw* digest; no blockchain-specific byte reversal.
// The caller supplies the chain's consensus-defined RandomX seed/key.
class LightHasher final {
public:
    explicit LightHasher(std::span<const std::byte> seed_key);
    LightHasher(std::span<const std::byte> seed_key, LightMode mode);
    LightHasher(std::span<const std::byte> seed_key, LightMode mode,
                std::size_t worker_count);
    [[nodiscard]] LightMode ActiveMode() const noexcept;
    [[nodiscard]] std::size_t WorkerCount() const noexcept;
    // Workers share one immutable seed cache; each owns an isolated VM.
    [[nodiscard]] Digest HashForWorker(std::size_t worker_index,
        std::span<const std::byte> input) const;
    [[nodiscard]] Digest Hash80ByteHeaderForWorker(std::size_t worker_index,
        std::span<const std::byte> serialized_header) const;
    ~LightHasher();

    LightHasher(const LightHasher&) = delete;
    LightHasher& operator=(const LightHasher&) = delete;
    LightHasher(LightHasher&&) = delete;
    LightHasher& operator=(LightHasher&&) = delete;

    // Reuses a 256-MiB light cache; hashes synchronously and serializes
    // concurrent callers to protect mutable VM state.
    [[nodiscard]] Digest Hash(std::span<const std::byte> input) const;

    // Callers must serialize their own chain's header to exactly 80 bytes.
    // This method deliberately does not depend on a coin's CBlockHeader.
    [[nodiscard]] Digest Hash80ByteHeader(
        std::span<const std::byte> serialized_header) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

enum class MiningMode { portable, accelerated };

// Optional caller-owned telemetry; use one instance per construction.
// Must outlive the constructor, including any dataset initialization workers.
struct PreparationProgress {
    std::atomic<unsigned long> total_items{0};
    std::atomic<unsigned long> completed_items{0};
};

class PreparationCancelled : public std::runtime_error {
public:
    PreparationCancelled(): std::runtime_error("RandomX dataset preparation cancelled") {}
};

// Optional full-memory RandomX V2 hashing engine.
// Intended for mining; ordinary validating nodes may use LightHasher.
class FullHasher final {
public:
    explicit FullHasher(std::span<const std::byte> seed_key,
                        std::size_t worker_count = 1);
    // Explicit opt-in candidate. The original constructor remains portable.
    FullHasher(std::span<const std::byte> seed_key, std::size_t worker_count,
               MiningMode mode, std::stop_token stop = {},
               PreparationProgress* progress = nullptr);
    ~FullHasher();

    FullHasher(const FullHasher&) = delete;
    FullHasher& operator=(const FullHasher&) = delete;
    FullHasher(FullHasher&&) = delete;
    FullHasher& operator=(FullHasher&&) = delete;

    [[nodiscard]] Digest Hash(std::span<const std::byte> input) const;
    [[nodiscard]] Digest Hash80ByteHeader(
        std::span<const std::byte> serialized_header) const;

    [[nodiscard]] std::uint32_t WorkerFlags(std::size_t worker_index) const;

    // Each worker has its own VM. The dataset is shared.
    [[nodiscard]] Digest HashForWorker(
        std::size_t worker_index,
        std::span<const std::byte> input) const;

    [[nodiscard]] Digest Hash80ByteHeaderForWorker(
        std::size_t worker_index,
        std::span<const std::byte> serialized_header) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Simple fixture helper; it reallocates a light cache on every call.
// Do not use this helper for production block validation or mining loops.
[[nodiscard]] Digest HashOnce(std::span<const std::byte> seed_key,
                              std::span<const std::byte> input);

} // namespace xnuva::randomx_foundation
