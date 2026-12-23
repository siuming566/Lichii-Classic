// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <cstdint>
#include <memory>
#include <unordered_set>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "video_core/renderer_vulkan/vk_pipeline_pool.h"

namespace {
struct alignas(64) DummyPipeline {
    std::byte payload[24576];
    u64 id{};
};
} // Anonymous namespace

TEST_CASE("PipelineSlabPool allocates across slabs, reuses slots, and resets when empty",
          "[video_core][pipeline_pool]") {
    Vulkan::PipelineSlabPool<DummyPipeline, 4> pool;

    std::vector<DummyPipeline*> ptrs;
    std::unordered_set<uintptr_t> seen;
    for (u64 i = 0; i < 10; ++i) {
        void* raw = pool.Allocate(sizeof(DummyPipeline));
        REQUIRE(raw != nullptr);
        const auto addr = reinterpret_cast<uintptr_t>(raw);
        CHECK((addr % alignof(DummyPipeline)) == 0);
        CHECK(seen.insert(addr).second);
        auto* obj = std::construct_at(static_cast<DummyPipeline*>(raw));
        obj->id = i;
        ptrs.push_back(obj);
    }

    // Deallocating one object returns its slot to the freelist for immediate reuse.
    DummyPipeline* recycled = ptrs.back();
    ptrs.pop_back();
    std::destroy_at(recycled);
    pool.Deallocate(recycled, sizeof(DummyPipeline));

    void* reallocated = pool.Allocate(sizeof(DummyPipeline));
    CHECK(reallocated == recycled);
    auto* re_obj = std::construct_at(static_cast<DummyPipeline*>(reallocated));
    ptrs.push_back(re_obj);

    // Deallocating all live objects frees every slab cleanly; subsequent allocations still work.
    for (DummyPipeline* obj : ptrs) {
        std::destroy_at(obj);
        pool.Deallocate(obj, sizeof(DummyPipeline));
    }
    ptrs.clear();

    void* after_reset = pool.Allocate(sizeof(DummyPipeline));
    REQUIRE(after_reset != nullptr);
    auto* final_obj = std::construct_at(static_cast<DummyPipeline*>(after_reset));
    std::destroy_at(final_obj);
    pool.Deallocate(final_obj, sizeof(DummyPipeline));
}

TEST_CASE("SpirvByteArena stores empty, small, multi-chunk, and oversize blobs safely",
          "[video_core][pipeline_pool]") {
    Vulkan::SpirvByteArena arena;

    CHECK(arena.Store({}).empty());

    std::vector<u8> small_a(1024, 0x3A);
    std::vector<u8> big_chunk(Vulkan::SpirvByteArena::ChunkBytes - 512, 0x5B);
    std::vector<u8> small_b(2048, 0x7C);
    std::vector<u8> oversize(Vulkan::SpirvByteArena::ChunkBytes + 123, 0x9D);

    const auto span_a = arena.Store(small_a);
    const auto span_big = arena.Store(big_chunk);
    const auto span_b = arena.Store(small_b);
    const auto span_over = arena.Store(oversize);

    CHECK(std::equal(span_a.begin(), span_a.end(), small_a.begin(), small_a.end()));
    CHECK(std::equal(span_big.begin(), span_big.end(), big_chunk.begin(), big_chunk.end()));
    CHECK(std::equal(span_b.begin(), span_b.end(), small_b.begin(), small_b.end()));
    CHECK(std::equal(span_over.begin(), span_over.end(), oversize.begin(), oversize.end()));

    arena.Clear();
    const auto span_after = arena.Store(small_a);
    CHECK(std::equal(span_after.begin(), span_after.end(), small_a.begin(), small_a.end()));
}
