// Sims3-NX: the CPU half of src/cpu/banjo_enhancements.cpp. That file also lists some 120 keys of Renut and of the Mass Effect
// renderer, which this port does not build (CMake SIMS3_PM4_RENDERER). The keys here have the same names, defaults and effects.
// At the end: the two things src/profiler/profiler.cpp takes from Renut's engine.
#include "cpu/banjo_enhancements.h"

#include <cstdint>
#include <string>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/platform.h>

#ifndef BANJO_BUILD_FLAVOR
#define BANJO_BUILD_FLAVOR "classic codegen"  // app/CMakeLists.txt sets it from app/generated/codegen_flavor.txt
#endif

REXCVAR_DEFINE_BOOL(banjo_cpu_enhancements, true, "Banjo/Enhancements", "Master switch of the CPU enhancements")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(banjo_noncpu_enhancements, true, "Banjo/Enhancements", "Master switch of the non-CPU enhancements")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(banjo_cpu_verify, false, "Banjo/Enhancements", "Every CPU enhancement checks itself (slow; for testing)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(banjo_cpu_guest_cas_no_barrier, true, "Banjo/Enhancements",
                    "Compare-and-swap without the legacy builtin's trailing dmb ish")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(blur_guest_cas_relaxed, true, "Banjo/Enhancements",
                    "The game's compare-and-swap as relaxed exclusives, as the 360's lwarx / stwcx.")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(blur_guest_fences_split, true, "Banjo/Enhancements",
                    "The game's lwsync as dmb ishld + dmb ishst and eieio as dmb ishst")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

// The SDK's sampler and overlay (sdk/src/ui/switch_perf.cpp) read these by name.
REXCVAR_DEFINE_BOOL(switch_profile_stacks, false, "Banjo/Enhancements",
                    "Switch: the sampling profiler records every thread's pc (logs/rex/rex_profile.log)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(switch_profile_stacks_ms, 1, "Banjo/Enhancements", "Switch: the sampler's interval in milliseconds")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_STRING(switch_profile_stacks_thread, "", "Banjo/Enhancements",
                      "Switch: the sampler takes only threads whose name starts with this; empty: all in turn")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(switch_profile_addresses, false, "Banjo/Enhancements",
                    "Switch: each sample at a load or store also records its address")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(switch_perf_count_calls, false, "Banjo/Enhancements",
                    "Switch: the wrapped libnx calls counted for the 10 s report (a clock read and two atomics each)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(switch_overlay_own_thread, false, "Banjo/Enhancements",
                    "Switch: Status Monitor's frame rate published by a thread of its own")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(switch_overlay_core_gap_ms, 20, "Banjo/Enhancements",
                     "Switch: gap a heavy game thread on the fourth core leaves for Status Monitor, in ms every 500")
    .range(0, 100)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)
extern "C" unsigned char g_rex_atomic_legacy_barrier;  // sdk/src/core/atomic_posix.cpp
extern "C" unsigned char g_rex_guest_cas_seq_cst;
extern "C" unsigned char g_rex_guest_fence_full;
#endif

namespace banjo::hot {
void ForEachKey(void (*row)(void* user, const char* key, bool own), void* user);  // src/cpu/banjo_hot_guest.cpp
}  // namespace banjo::hot

namespace banjo {

bool EnhancementActive(EnhancementGroup group, bool own_key) {
  return own_key && (group == EnhancementGroup::kCpu ? REXCVAR_GET(banjo_cpu_enhancements)
                                                     : REXCVAR_GET(banjo_noncpu_enhancements));
}

void ApplyMasterSwitches() {
#if defined(__aarch64__)
  const auto off = [](bool own) -> unsigned char { return EnhancementActive(EnhancementGroup::kCpu, own) ? 0 : 1; };
  g_rex_atomic_legacy_barrier = off(REXCVAR_GET(banjo_cpu_guest_cas_no_barrier));
  g_rex_guest_cas_seq_cst = off(REXCVAR_GET(blur_guest_cas_relaxed));
  g_rex_guest_fence_full = off(REXCVAR_GET(blur_guest_fences_split));
#endif
  CodegenChecksInit();
#if defined(REX_STACK_RANGE_CHECK)
  LateFormsTell();
#endif
  if (REXCVAR_GET(banjo_cpu_enhancements)) return;
  rex::cvar::SetFlagByName("kernel_critsec_pcr_owner", "false");
#if REX_PLATFORM_SWITCH
  rex::cvar::SetFlagByName("thread_signal_skip_idle", "false");
#endif
}

void LogEnhancements() {
  struct Hot {
    std::string line;
    uint32_t active = 0, total = 0;
  } hot;
  hot::ForEachKey(
      [](void* user, const char* key, bool own) {
        auto& h = *static_cast<Hot*>(user);
        const bool on = EnhancementActive(EnhancementGroup::kCpu, own);
        h.line += std::string(" ") + key + (on ? " ON" : " off");
        h.active += on;
        ++h.total;
      },
      &hot);
  REXLOG_INFO("[enhancements] " BANJO_BUILD_FLAVOR "; cpu master {}; relaxed compare-and-swap {}, split fences {}, critical-section "
              "owner {}, idle signals skipped {}; {} of {} native copies on{}",
              REXCVAR_GET(banjo_cpu_enhancements) ? "on" : "OFF", REXCVAR_GET(blur_guest_cas_relaxed),
              REXCVAR_GET(blur_guest_fences_split), rex::cvar::GetFlagByName("kernel_critsec_pcr_owner"),
              rex::cvar::GetFlagByName("thread_signal_skip_idle"), hot.active, hot.total, hot.line);
  FormsSelfCheck();
}

}  // namespace banjo

namespace banjo::renut_gpu {
uint64_t g_ab_draws = 0;  // the in-run A/B's draw count: this port's renderer has none
}  // namespace banjo::renut_gpu
namespace renut::frame_stats {
void OnGameThreadWait(double, int) {}  // Renut's frame statistics
}  // namespace renut::frame_stats

// sdk/src/graphics/graphics_system.cpp (linked whole, never created here: deko3d_graphics.cpp has its own vblank thread) reads these
// two; the base defines them in its renderer. Same defaults.
REXCVAR_DEFINE_BOOL(banjo_vblank_from_display, false, "GPU", "Unused by this port's renderer")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
namespace rex::graphics {
extern uint64_t (*g_display_refresh_wait)(uint64_t seen, uint64_t timeout_ns);
uint64_t (*g_display_refresh_wait)(uint64_t seen, uint64_t timeout_ns) = nullptr;
}  // namespace rex::graphics
