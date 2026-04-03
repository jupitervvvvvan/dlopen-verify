/*
 * macOS dlopen / dlsym / dlclose / dlerror / dladdr verification program.
 * Build: make
 * Run: ./dlopen-ver (from a directory containing libtest.dylib, or set DYLD_LIBRARY_PATH)
 */
#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <mach-o/dyld.h>

#define OK()  pass(__func__, __LINE__)
#define FAIL(msg) fail(__func__, __LINE__, (msg))

static int g_pass;
static int g_fail;

static void pass(const char *fn, int line) {
  g_pass++;
  printf("  OK %s:%d\n", fn, line);
}

static void fail(const char *fn, int line, const char *msg) {
  g_fail++;
  printf("  FAIL %s:%d — %s\n", fn, line, msg ? msg : "?");
}

static const char *dlerr_str(void) {
  const char *e = dlerror();
  return e ? e : "(null)";
}

/* Symbol in main executable for dlsym(main_handle) tests */
int main_program_symbol_for_dlsym = 0xdeadbeef;

static bool path_exists(const char *p) {
  return access(p, R_OK) == 0;
}

static void test_dlerror_clears(void) {
  (void)dlerror();
  void *bad = dlopen("/nonexistent/path/___no_such_lib___.dylib", RTLD_NOW);
  if (bad != NULL) {
    FAIL("dlopen should fail");
    return;
  }
  const char *e1 = dlerror();
  if (e1 == NULL || strlen(e1) == 0) {
    FAIL("dlerror should be set after failure");
    return;
  }
  const char *e2 = dlerror();
  if (e2 != NULL) {
    FAIL("second dlerror should be NULL (consumed)");
    return;
  }
  OK();
}

static void test_dlopen_main_executable(void) {
  void *h = dlopen(NULL, RTLD_NOW | RTLD_GLOBAL);
  if (h == NULL) {
    FAIL(dlerr_str());
    return;
  }
  int *p = (int *)dlsym(h, "main_program_symbol_for_dlsym");
  if (p == NULL || *p != (int)0xdeadbeef) {
    FAIL("dlsym failed for main program symbol");
    dlclose(h);
    return;
  }
  if (dlclose(h) != 0) {
    FAIL("dlclose(NULL handle) unexpected");
    return;
  }
  OK();
}

static void test_dlsym_rtld_default(void) {
  int *p = (int *)dlsym(RTLD_DEFAULT, "main_program_symbol_for_dlsym");
  if (p == NULL || *p != (int)0xdeadbeef) {
    FAIL("RTLD_DEFAULT did not find main program symbol");
    return;
  }
  OK();
}

static void test_dlsym_rtld_self(void) {
  /* Resolve symbol from caller image (global in main executable) */
  int *p = (int *)dlsym(RTLD_SELF, "main_program_symbol_for_dlsym");
  if (p == NULL || *p != (int)0xdeadbeef) {
    FAIL("RTLD_SELF did not find main program symbol");
    return;
  }
  OK();
}

static void test_dlopen_lazy_vs_now(const char *libpath) {
  void *h_lazy = dlopen(libpath, RTLD_LAZY | RTLD_LOCAL);
  if (h_lazy == NULL) {
    FAIL(dlerr_str());
    return;
  }
  dlclose(h_lazy);

  void *h_now = dlopen(libpath, RTLD_NOW | RTLD_LOCAL);
  if (h_now == NULL) {
    FAIL(dlerr_str());
    return;
  }
  dlclose(h_now);
  OK();
}

static void test_dlopen_global_local(const char *libpath) {
  void *h1 = dlopen(libpath, RTLD_NOW | RTLD_LOCAL);
  if (h1 == NULL) {
    FAIL(dlerr_str());
    return;
  }
  dlclose(h1);

  void *h2 = dlopen(libpath, RTLD_NOW | RTLD_GLOBAL);
  if (h2 == NULL) {
    FAIL(dlerr_str());
    return;
  }
  dlclose(h2);
  OK();
}

static void test_rtld_noload(const char *libpath) {
  (void)dlerror();
  void *not_loaded = dlopen(libpath, RTLD_NOW | RTLD_NOLOAD);
  if (not_loaded != NULL) {
    FAIL("RTLD_NOLOAD should not succeed when not loaded");
    dlclose(not_loaded);
    return;
  }
  if (dlerror() == NULL) {
    FAIL("dlerror should be set when RTLD_NOLOAD fails");
    return;
  }

  void *h = dlopen(libpath, RTLD_NOW);
  if (h == NULL) {
    FAIL(dlerr_str());
    return;
  }

  (void)dlerror();
  void *again = dlopen(libpath, RTLD_NOW | RTLD_NOLOAD);
  if (again == NULL) {
    FAIL(dlerr_str());
    dlclose(h);
    return;
  }
  if (again != h) {
    FAIL("RTLD_NOLOAD should return the same handle");
    dlclose(h);
    return;
  }
  dlclose(h);
  OK();
}

static void test_dlsym_from_handle(const char *libpath) {
  void *h = dlopen(libpath, RTLD_NOW | RTLD_LOCAL);
  if (h == NULL) {
    FAIL(dlerr_str());
    return;
  }
  int (*get_magic)(void) = (int (*)(void))dlsym(h, "testlib_get_magic");
  const char *(*strfn)(void) = (const char *(*)(void))dlsym(h, "testlib_string");
  if (get_magic == NULL || strfn == NULL) {
    FAIL("dlsym did not resolve functions");
    dlclose(h);
    return;
  }
  if (strcmp(strfn(), "testlib.dylib") != 0) {
    FAIL("testlib_string return value unexpected");
    dlclose(h);
    return;
  }
  /* constructor should have set testlib_exported_value to 0x4c494256 */
  if (get_magic() != (int)0x4c494256) {
    FAIL("constructor or testlib_get_magic unexpected");
    dlclose(h);
    return;
  }
  dlclose(h);
  OK();
}

static void test_dladdr_on_function(void) {
  Dl_info info;
  memset(&info, 0, sizeof(info));
  if (dladdr((void *)test_dladdr_on_function, &info) == 0) {
    FAIL("dladdr should succeed for function address");
    return;
  }
  if (info.dli_fname == NULL || info.dli_sname == NULL) {
    FAIL("dladdr should fill fname / sname");
    return;
  }
  OK();
}

static void test_duplicate_dlopen_refcount(const char *libpath) {
  void *a = dlopen(libpath, RTLD_NOW | RTLD_LOCAL);
  void *b = dlopen(libpath, RTLD_NOW | RTLD_LOCAL);
  if (a == NULL || b == NULL) {
    FAIL(dlerr_str());
    if (a) dlclose(a);
    if (b) dlclose(b);
    return;
  }
  if (a != b) {
    FAIL("duplicate dlopen should return same handle");
    dlclose(a);
    dlclose(b);
    return;
  }
  if (dlclose(a) != 0 || dlclose(b) != 0) {
    FAIL("dlclose failed");
    return;
  }
  OK();
}

static void test_dlopen_invalid_file(void) {
  char tmpl[] = "/tmp/dlopen-ver-XXXXXX";
  int fd = mkstemp(tmpl);
  if (fd < 0) {
    FAIL("mkstemp");
    return;
  }
  const char junk[] = "not a mach-o";
  if (write(fd, junk, sizeof(junk) - 1) != (ssize_t)(sizeof(junk) - 1)) {
    FAIL("write");
    close(fd);
    unlink(tmpl);
    return;
  }
  close(fd);

  (void)dlerror();
  void *h = dlopen(tmpl, RTLD_NOW);
  unlink(tmpl);
  if (h != NULL) {
    FAIL("invalid file should not load");
    dlclose(h);
    return;
  }
  if (dlerror() == NULL) {
    FAIL("invalid file should have dlerror");
    return;
  }
  OK();
}

#if defined(RTLD_FIRST)
static void test_rtld_first(const char *libpath) {
  void *h = dlopen(libpath, RTLD_NOW | RTLD_FIRST);
  if (h == NULL) {
    FAIL(dlerr_str());
    return;
  }
  dlclose(h);
  OK();
}
#else
static void test_rtld_first(const char *libpath) { (void)libpath; OK(); }
#endif

#if defined(RTLD_NODELETE)
static void test_rtld_nodelete(const char *libpath) {
  void *h = dlopen(libpath, RTLD_NOW | RTLD_NODELETE);
  if (h == NULL) {
    FAIL(dlerr_str());
    return;
  }
  if (dlclose(h) != 0) {
    FAIL("dlclose");
    return;
  }
  OK();
}
#else
static void test_rtld_nodelete(const char *libpath) { (void)libpath; OK(); }
#endif

static void test_dyld_apis(void) {
  uint32_t n = _dyld_image_count();
  if (n == 0) {
    FAIL("_dyld_image_count");
    return;
  }
  const char *name = _dyld_get_image_name(0);
  if (name == NULL || name[0] == '\0') {
    FAIL("_dyld_get_image_name(0)");
    return;
  }
  OK();
}

static void print_usage(const char *argv0) {
  fprintf(stderr,
          "Usage: %s [path to libtest.dylib]\n"
          "If omitted, tries: ./libtest.dylib, build/libtest.dylib, ../lib/libtest.dylib\n",
          argv0);
}

int main(int argc, char **argv) {
  char libpath[4096];

  if (argc > 2) {
    print_usage(argv[0]);
    return 2;
  }

  if (argc == 2) {
    if (strlen(argv[1]) >= sizeof(libpath)) {
      fprintf(stderr, "path too long\n");
      return 2;
    }
    strcpy(libpath, argv[1]);
  } else {
    const char *candidates[] = {"./libtest.dylib", "build/libtest.dylib", "../lib/libtest.dylib"};
    libpath[0] = '\0';
    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
      if (path_exists(candidates[i])) {
        strcpy(libpath, candidates[i]);
        break;
      }
    }
    if (libpath[0] == '\0') {
      fprintf(stderr,
              "Could not find libtest.dylib. Run make first, or pass the path explicitly:\n"
              "  %s ./libtest.dylib\n",
              argv[0]);
      return 1;
    }
  }

  if (!path_exists(libpath)) {
    fprintf(stderr, "File does not exist or is not readable: %s\n", libpath);
    return 1;
  }

  printf("=== macOS dlopen verification ===\n");
  printf("Library: %s\n\n", libpath);

  printf("[dlerror consumption semantics]\n");
  test_dlerror_clears();

  printf("[dlopen(NULL) and main executable symbols]\n");
  test_dlopen_main_executable();

  printf("[dlsym(RTLD_DEFAULT)]\n");
  test_dlsym_rtld_default();

  printf("[dlsym(RTLD_SELF)]\n");
  test_dlsym_rtld_self();

  printf("[RTLD_LAZY / RTLD_NOW]\n");
  test_dlopen_lazy_vs_now(libpath);

  printf("[RTLD_LOCAL / RTLD_GLOBAL]\n");
  test_dlopen_global_local(libpath);

  printf("[RTLD_NOLOAD]\n");
  test_rtld_noload(libpath);

  printf("[dlsym(handle): symbols from dylib]\n");
  test_dlsym_from_handle(libpath);

  printf("[dladdr]\n");
  test_dladdr_on_function();

  printf("[duplicate dlopen refcount]\n");
  test_duplicate_dlopen_refcount(libpath);

  printf("[invalid Mach-O file]\n");
  test_dlopen_invalid_file();

  printf("[RTLD_FIRST]\n");
  test_rtld_first(libpath);

  printf("[RTLD_NODELETE]\n");
  test_rtld_nodelete(libpath);

  printf("[_dyld_image_count / _dyld_get_image_name]\n");
  test_dyld_apis();

  printf("\n=== Result: %d passed, %d failed ===\n", g_pass, g_fail);
  return g_fail > 0 ? 1 : 0;
}
