// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <span>
#include <vector>

#include "common/common_types.h"

namespace Vulkan {

/// Slab allocator for fixed-size pipeline objects whose size exceeds the Windows Low-Fragmentation
/// Heap threshold (16 KiB). Grouping objects into contiguous slabs avoids O(N^2) backend-heap
/// coalescing on shutdown while returning all slabs once the last live object is destroyed.
template <typename T, size_t SlabSize = 64>
class PipelineSlabPool {
    struct alignas(alignof(T)) Slot {
        std::byte data[sizeof(T)];
    };

public:
    [[nodiscard]] void* Allocate(size_t size) {
        if (size != sizeof(T)) {
            return ::operator new(size, std::align_val_t{alignof(T)});
        }
        std::scoped_lock lock{mutex};
        if (free_list.empty()) {
            auto slab = std::make_unique<Slot[]>(SlabSize);
            free_list.reserve(free_list.size() + SlabSize);
            for (size_t i = SlabSize; i > 0; --i) {
                free_list.push_back(slab[i - 1].data);
            }
            slabs.push_back(std::move(slab));
        }
        void* ptr = free_list.back();
        free_list.pop_back();
        ++live_count;
        return ptr;
    }

    void Deallocate(void* ptr, size_t size) noexcept {
        if (!ptr) {
            return;
        }
        if (size != sizeof(T)) {
            ::operator delete(ptr, std::align_val_t{alignof(T)});
            return;
        }
        std::scoped_lock lock{mutex};
        free_list.push_back(ptr);
        if (--live_count == 0) {
            free_list.clear();
            slabs.clear();
        }
    }

private:
    std::mutex mutex;
    std::vector<std::unique_ptr<Slot[]>> slabs;
    std::vector<void*> free_list;
    size_t live_count{};
};

/// Append-only chunked byte arena for compressed SPIR-V blobs kept by GraphicsPipelines.
/// Existing spans stay valid until Clear() or destruction; frees in bulk instead of tens of
/// thousands of individual heap allocations.
class SpirvByteArena {
public:
    static constexpr size_t ChunkBytes = 4ULL << 20;

    [[nodiscard]] std::span<const u8> Store(std::span<const u8> bytes) {
        if (bytes.empty()) {
            return {};
        }
        std::scoped_lock lock{mutex};
        u8* dst{};
        if (bytes.size() > ChunkBytes) {
            auto chunk = std::make_unique<u8[]>(bytes.size());
            dst = chunk.get();
            chunks.push_back(std::move(chunk));
        } else {
            if (!current || offset + bytes.size() > ChunkBytes) {
                auto chunk = std::make_unique<u8[]>(ChunkBytes);
                current = chunk.get();
                offset = 0;
                chunks.push_back(std::move(chunk));
            }
            dst = current + offset;
            offset += bytes.size();
        }
        std::memcpy(dst, bytes.data(), bytes.size());
        return {dst, bytes.size()};
    }

    void Clear() {
        std::scoped_lock lock{mutex};
        chunks.clear();
        current = nullptr;
        offset = 0;
    }

private:
    std::mutex mutex;
    std::vector<std::unique_ptr<u8[]>> chunks;
    u8* current{};
    size_t offset{};
};

} // namespace Vulkan
