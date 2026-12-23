// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <atomic>

#include "common/common_types.h"

namespace Common {

/// Counts the steps of an emulation teardown that can take long (pipeline caches written,
/// thousands of pipelines destroyed), so a frontend waiting for its emulation thread can tell a
/// slow teardown that still moves from one that hangs. Terminating the thread mid-teardown left a
/// lock it held (the heap's, the driver's) taken for good, and the whole app froze at 0% CPU.
inline std::atomic<u64> shutdown_progress{0};

inline void NoteShutdownProgress() noexcept {
    shutdown_progress.fetch_add(1, std::memory_order_relaxed);
}

[[nodiscard]] inline u64 ShutdownProgress() noexcept {
    return shutdown_progress.load(std::memory_order_relaxed);
}

enum class ShutdownStage : u8 {
    None = 0,
    WaitingForGameExit,
    StoppingEmulation,
    FlushingSaves,
    SavingShaderCache,
    DestroyingPipelines,
    ReleasingGpuResources,
    ClosingGpuDevice,
    FinishingShutdown,
};

inline std::atomic<ShutdownStage> shutdown_stage{ShutdownStage::None};

inline void SetShutdownStage(ShutdownStage stage) noexcept {
    shutdown_stage.store(stage, std::memory_order_relaxed);
}

[[nodiscard]] inline ShutdownStage GetShutdownStage() noexcept {
    return shutdown_stage.load(std::memory_order_relaxed);
}

inline std::atomic<bool> process_exiting{false};

inline void SetProcessExiting(bool exiting) noexcept {
    process_exiting.store(exiting, std::memory_order_relaxed);
}

[[nodiscard]] inline bool IsProcessExiting() noexcept {
    return process_exiting.load(std::memory_order_relaxed);
}

} // namespace Common
