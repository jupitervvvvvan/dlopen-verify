/*
 * Dynamic library for dlopen tests: exported symbols and init hooks.
 */
#include <stdio.h>

int testlib_exported_value = 0x54455354; /* "TEST" */

__attribute__((constructor))
static void testlib_ctor(void) {
  testlib_exported_value = 0x4c494256; /* "LIBV" */
}

__attribute__((destructor))
static void testlib_dtor(void) {
  /* Avoid printing here; keeps test output order clean vs. main exit */
}

int testlib_get_magic(void) {
  return testlib_exported_value;
}

const char *testlib_string(void) {
  return "testlib.dylib";
}
