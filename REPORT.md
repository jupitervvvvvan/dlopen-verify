# dlopen Capability Verification Report

This document summarizes the dynamic-linker checks performed by the `dlopen-ver` harness: which APIs and flags were exercised, the build environment used to produce this run, and the observed test outcome.

## Build environment

| Item | Value |
|------|--------|
| **Compiler** | Apple clang 17.0.0 (clang-1700.6.3.2) |
| **Compiler target** | arm64-apple-darwin25.3.0 |
| **Toolchain** | Command Line Tools (`/Library/Developer/CommandLineTools/usr/bin`) |
| **Build flags (executable)** | `clang -Wall -Wextra -O2 -g -o dlopen-ver main.c` |
| **Build flags (dylib)** | `clang -Wall -Wextra -O2 -g -dynamiclib -o libtest.dylib testlib.c -install_name @loader_path/libtest.dylib` |

To reproduce toolchain details on your machine:

```bash
clang --version
```

## Test platform

| Item | Value |
|------|--------|
| **OS** | macOS 26.3 (Build 25D125) |
| **Kernel** | Darwin 25.3.0 — `RELEASE_ARM64_T8103` |
| **Architecture** | arm64 |

To reproduce platform details:

```bash
uname -a
sw_vers
```

## APIs and behaviors under test

The program focuses on `<dlfcn.h>` (`dlopen`, `dlsym`, `dlclose`, `dlerror`, `dladdr`) plus a small set of `<mach-o/dyld.h>` introspection calls. The dylib `libtest.dylib` provides exported symbols and a constructor to validate load/init ordering.

| # | Area | What is verified |
|---|------|------------------|
| 1 | **`dlerror`** | After a failed `dlopen`, `dlerror` returns a message; a second call returns `NULL` (single-consumption semantics). |
| 2 | **`dlopen(NULL, …)`** | Opens the main executable; `dlsym` on that handle resolves a global in the main binary. |
| 3 | **`dlsym(RTLD_DEFAULT, …)`** | Resolves the same main-program symbol. |
| 4 | **`dlsym(RTLD_SELF, …)`** | Resolves the symbol from the caller’s image. |
| 5 | **`dlopen` flags** | **`RTLD_LAZY` vs `RTLD_NOW`** (with `RTLD_LOCAL`): both can load `libtest.dylib` successfully. |
| 6 | **`dlopen` flags** | **`RTLD_LOCAL` vs `RTLD_GLOBAL`**: both load paths succeed for the test library. |
| 7 | **`RTLD_NOLOAD`** | Fails with `dlerror` when the library is not loaded; after a normal `dlopen`, `RTLD_NOLOAD` returns the **same** handle. |
| 8 | **`dlsym(handle, …)`** | From a dylib handle: resolves `testlib_string` / `testlib_get_magic`; constructor has set the expected magic value. |
| 9 | **`dladdr`** | On a function address: succeeds and fills `dli_fname` / `dli_sname`. |
| 10 | **Reference count** | Two `dlopen` calls on the same path yield the **same** handle; paired `dlclose` calls succeed. |
| 11 | **Invalid image** | `dlopen` on a non–Mach-O temp file fails and sets `dlerror`. |
| 12 | **`RTLD_FIRST`** | If the macro is defined, `dlopen` with `RTLD_FIRST` loads the test library and closes cleanly. |
| 13 | **`RTLD_NODELETE`** | If the macro is defined, `dlopen` with `RTLD_NODELETE` and subsequent `dlclose` behave without error in this harness. |
| 14 | **Dyld introspection** | `_dyld_image_count()` is non-zero; `_dyld_get_image_name(0)` returns a non-empty path. |

**Note:** `RTLD_FIRST` and `RTLD_NODELETE` are compiled only when the corresponding macros exist on the platform; otherwise those tests are no-ops that still count as passed.

## Test results

**Run date (local):** 2026-04-03  

**Summary:** **14 passed, 0 failed**

**Full console output:**

```
=== macOS dlopen verification ===
Library: ./libtest.dylib

[dlerror consumption semantics]
  OK test_dlerror_clears:60
[dlopen(NULL) and main executable symbols]
  OK test_dlopen_main_executable:79
[dlsym(RTLD_DEFAULT)]
  OK test_dlsym_rtld_default:88
[dlsym(RTLD_SELF)]
  OK test_dlsym_rtld_self:98
[RTLD_LAZY / RTLD_NOW]
  OK test_dlopen_lazy_vs_now:115
[RTLD_LOCAL / RTLD_GLOBAL]
  OK test_dlopen_global_local:132
[RTLD_NOLOAD]
  OK test_rtld_noload:167
[dlsym(handle): symbols from dylib]
  OK test_dlsym_from_handle:195
[dladdr]
  OK test_dladdr_on_function:209
[duplicate dlopen refcount]
  OK test_duplicate_dlopen_refcount:231
[invalid Mach-O file]
  OK test_dlopen_invalid_file:262
[RTLD_FIRST]
  OK test_rtld_first:273
[RTLD_NODELETE]
  OK test_rtld_nodelete:290
[_dyld_image_count / _dyld_get_image_name]
  OK test_dyld_apis:307

=== Result: 14 passed, 0 failed ===
```

### How to re-run

```bash
make clean && make && ./dlopen-ver
```

Optional: pass an explicit path to `libtest.dylib` as the first argument.

---

*This report was generated for the environment above; re-run the commands in **Build environment** and **Test platform** if you need values for another machine.*
