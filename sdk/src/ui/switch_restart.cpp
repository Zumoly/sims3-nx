/*
 * Sims3-NX (2026-12-25): a title that starts itself again (XamLoaderLaunchTitle: The Sims 3 goes back to its main menu that
 * way), or leaves, through the system instead of the homebrew loader.
 *
 * Port 205 returned to the loader with envSetNextLoad. Forwarders made by sphaira 1.0 (and Switch Launcher's) read the next
 * NRO into a buffer as large as the whole heap, and the kernel refuses such a buffer (0xD401) while any page of the heap is
 * still lent out: the paused threads' stacks, the audio's transfer memory, the GPU's buffers. The report of 2026-12-26
 * 11:07:37 is that one (hbl + 0x4044, 2001-0106, the NRO already unmapped). Nothing in this process can give all of those
 * back, so the process ends and the system starts the program again: a clean heap, a clean GPU channel.
 *
 * Which program: the one running, when its RomFS names this NRO (a forwarder of its own); otherwise (started from a launcher
 * or from hbmenu) the forwarder this NRO was last started from (forwarder_id.txt beside it); otherwise the launcher itself.
 * A retail title that hbmenu took over is never started: the program ends, and the next start finds relaunch.bin.
 */
#ifdef __SWITCH__
#include <switch.h>

#include <cstdio>
#include <cstring>
#include <strings.h>

extern "C" unsigned int RexSwitchPauseOtherThreads(void);  // switch_perf.cpp

namespace {

const char* WithoutDevice(const char* path) {
  const char* colon = strchr(path, ':');
  return colon ? colon + 1 : path;
}

u64 ProgramId() {
  u64 id = 0;
  return R_SUCCEEDED(svcGetInfo(&id, InfoType_ProgramId, CUR_PROCESS_HANDLE, 0)) ? id : 0;
}

/* The running program's own RomFS (not the NRO's) says which NRO it starts: sphaira's forwarders, and those of its kind. */
bool ProgramStartsThisNro(const char* nro) {
  if (!nro[0]) return false;  // no loader (an emulator: one aborts on the call below)
  if (R_FAILED(romfsMountFromCurrentProcess("program"))) return false;
  char path[FS_MAX_PATH] = {};
  if (FILE* f = fopen("program:/nextNroPath", "rb")) {
    const size_t n = fread(path, 1, sizeof(path) - 1, f);
    path[n] = 0;
    fclose(f);
  }
  romfsUnmount("program");
  path[strcspn(path, "\r\n")] = 0;
  return path[0] && strcasecmp(WithoutDevice(path), WithoutDevice(nro)) == 0;
}

bool ForwarderFile(const char* nro, char* out, size_t size) {
  const char* bar = strrchr(nro, '/');
  if (!bar) return false;
  const int n = snprintf(out, size, "%s%.*sforwarder_id.txt", strchr(nro, ':') ? "" : "sdmc:", int(bar - nro + 1), nro);
  return n > 0 && size_t(n) < size;
}

u64 SavedForwarder(const char* nro) {
  char path[FS_MAX_PATH];
  unsigned long long id = 0;
  if (!ForwarderFile(nro, path, sizeof(path))) return 0;
  if (FILE* f = fopen(path, "r")) {
    if (fscanf(f, "%16llx", &id) != 1) id = 0;
    fclose(f);
  }
  return id;
}

bool IsApplication() {
  const AppletType type = appletGetAppletType();
  return type == AppletType_Application || type == AppletType_SystemApplication;
}

/* Every other thread stopped, then the system asked to end the program (ISelfController::Exit): no service is closed under a
 * thread still using it, and no lock one of them may hold is taken. */
[[noreturn]] void Leave(bool started) {
  if (started) {
    for (int i = 0; i < 50; ++i) svcSleepThread(100000000LL);  // the system ends this process for the one it starts
  }
  serviceDispatch(appletGetServiceSession_SelfController(), 0);
  for (int i = 0; i < 100; ++i) svcSleepThread(100000000LL);
  svcExitProcess();
  __builtin_unreachable();
}

}  // namespace

/* Once a start: the forwarder made for this NRO, for a later restart from a launcher. Returns its id, or 0. */
extern "C" unsigned long long RexSwitchRememberForwarder(const char* nro) {
  if (!nro || !nro[0] || !IsApplication() || !ProgramStartsThisNro(nro)) return 0;
  const u64 id = ProgramId();
  char path[FS_MAX_PATH];
  if (id && SavedForwarder(nro) != id && ForwarderFile(nro, path, sizeof(path))) {
    if (FILE* f = fopen(path, "w")) {
      fprintf(f, "%016llx\n", static_cast<unsigned long long>(id));
      fclose(f);
    }
  }
  return id;
}

/*
 * What a restart starts: 0 = nothing (the program only ends). *own is set when it is the program running now.
 */
extern "C" unsigned long long RexSwitchRestartTarget(const char* nro, bool* own) {
  const u64 id = ProgramId();
  *own = true;
  if (ProgramStartsThisNro(nro)) return id;
  if (const u64 saved = SavedForwarder(nro); saved && saved != id) {
    *own = false;
    return saved;
  }
  return (id >> 56) == 0x05 ? id : 0;  // a launcher's forwarder (05...); a retail title taken over is left alone
}

/* 1 when the system runs this as an application (it can be asked for a restart), 0 in an applet. */
extern "C" int RexSwitchCanAskSystem(void) { return IsApplication() ? 1 : 0; }

/*
 * Ends the program, starting `target` first (0: nothing). Everything to keep is written before this. Returns only when the
 * system refused the start (its result), with nothing changed.
 */
extern "C" unsigned int RexSwitchLeaveThroughSystem(unsigned long long target) {
  appletLockExit();  // the process stays until the others are stopped
  if (target) {
    const Result rc = appletRequestLaunchApplication(target, nullptr);
    if (R_FAILED(rc)) {
      appletUnlockExit();
      return rc;
    }
  }
  svcSleepThread(200000000LL);  // the log writer has a thread of its own: the last lines reach the card
  RexSwitchPauseOtherThreads();
  appletUnlockExit();
  Leave(target != 0);
}

/* Test automation (xam_relaunch_test): `call` on a thread of its own after some seconds. Once; 0 or the kernel's result. */
extern "C" unsigned int RexSwitchCallAfter(int seconds, void (*call)()) {
  static Thread thread;
  static struct { int seconds; void (*call)(); } job;
  job = {seconds, call};
  const Result rc = threadCreate(
      &thread,
      [](void*) {
        svcSleepThread(s64(job.seconds) * 1000000000LL);
        job.call();
      },
      nullptr, nullptr, 0x40000, 0x2C, -2);
  return R_FAILED(rc) ? rc : threadStart(&thread);
}

#endif  // __SWITCH__
