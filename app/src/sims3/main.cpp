// Sims 3 Switch port on the renut ultimate base: app entry.
//
// Game files go in <folder of the .nro>/game (the extracted disc, default.xex at its top), title update 1 in
// <folder of the .nro>/update.
//
// The code generation's entrypoint is Sims3.xex (nearly all of the game's code: the base's whole-program passes run on the
// entrypoint's tree). The console starts default.xex, a small loader, which then loads Sims3.xex. So the two swap places here:
// the loader's recompiled code, linked in as the module "renut_default" (rexglue_switch_link_module), is the image the runtime
// starts with, and the entrypoint's tree is registered as the module "sims3_main" that LoadUserModule finds for sims3.xex.
#include "generated/renut_init.h"

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>
#include <rex/system/function_dispatcher.h>
#include <rex/system/gpu_plugin.h>
#include <rex/system/kernel_state.h>

#include "banjo_pgo.h"
#include "cpu/banjo_enhancements.h"
#include "profiler/profiler.h"
#include "sims3/deko3d_graphics.h"
#include "sims3/sims3_build.h"
#if defined(SIMS3_BUILTIN_CONFIG)
#include "sims3_builtin_config.h"  // from app/sims3_switch_defaults.toml and app/sims3_switch.toml (CMake)
#endif

namespace blur::small_alloc {
void Enable();  // src/blur_small_alloc.cpp
}
namespace renut {
void RegisterBranchThunks();  // src/renut_branch_thunks.cpp
}
extern "C" const char* RexAppBuildStamp(void);  // src/build_stamp.cpp

void renut_RegisterFunctions(rex::runtime::IModuleRegistrar* registrar);  // generated/renut_register.cpp: Sims3.xex
extern "C" const rex::PPCImageInfo* ReXModule_GetImageInfo_renut_default();  // the loader's, renamed by the module link
extern "C" void RexSwitchRegisterStaticModule(const char* name, void* register_fn, void* image_info_fn);

extern "C" void Sims3Main_Register(rex::runtime::IModuleRegistrar* registrar) { renut_RegisterFunctions(registrar); }
extern "C" const rex::PPCImageInfo* Sims3Main_GetImageInfo() { return &PPCImageConfig; }

// The SDK's Switch loader expects the Xenos GPU plugin linked in. This port supplies its own graphics system and never asks for
// it: version 0 makes that path fail cleanly if it is reached.
extern "C" uint32_t rex_gpu_abi_version(void) { return 0; }
extern "C" rex::system::IGraphicsSystem* rex_gpu_create(uint32_t, const rex::system::GpuCreateInfo*) { return nullptr; }

namespace {

void RegisterSims3Module(rex::system::KernelState* kernel_state) {
  kernel_state->RegisterRecompiledModule("Sims3.xex", "sims3.xex", "sims3_main");
}

rex::PPCImageInfo LoaderImage() {
  rex::PPCImageInfo info = *ReXModule_GetImageInfo_renut_default();
  info.register_modules = &RegisterSims3Module;
  return info;
}

class Sims3App final : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    RexSwitchRegisterStaticModule("sims3_main", reinterpret_cast<void*>(&Sims3Main_Register),
                                  reinterpret_cast<void*>(&Sims3Main_GetImageInfo));
    return std::unique_ptr<Sims3App>(new Sims3App(ctx, "sims3", LoaderImage()));
  }

#if defined(SIMS3_BUILTIN_CONFIG)
  std::string_view BuiltInConfig() const override { return kSims3BuiltInConfig; }
#endif

 protected:
  void OnPreSetup(rex::RuntimeConfig& config) override {
    banjo::ApplyMasterSwitches();
    config.graphics = sims3::CreateDeko3dGraphicsSystem();
  }

  void OnConfigurePaths(rex::PathConfig& paths) override {
    const auto root = rex::filesystem::GetExecutableFolder();
    paths.config_path = root / "sims3.toml";
    if (paths.game_data_root.empty()) paths.game_data_root = root / "game";
#if SIMS3_TITLE_UPDATE
    // globalpatch.idx, GameplayRelease/ and the update's Sims3.xexp and PrivLoader.xexp, mounted as update:.
    if (paths.update_data_root.empty()) paths.update_data_root = root / "update";
#endif
  }

  void OnPreLaunchModule() override { renut::RegisterBranchThunks(); }

  void OnPostSetup() override {
    REXLOG_INFO("[build] {}", RexAppBuildStamp());
    blur::small_alloc::Enable();
    banjo::LogEnhancements();
    banjo::profiler::Start();
    banjo::pgo::Start();
  }
};

}  // namespace

REX_DEFINE_APP(sims3, Sims3App::Create)
