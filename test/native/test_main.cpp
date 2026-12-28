#include "test.h"

int main() {
  int failedTests = 0;
  for (size_t i = 0; i < testRegistry().size(); i++) {
    int before = testFailures();
    testRegistry()[i].fn();
    bool ok = testFailures() == before;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", testRegistry()[i].name);
    if (!ok) failedTests++;
  }
  printf("\n%d tests, %d failed\n", (int)testRegistry().size(), failedTests);
  return failedTests ? 1 : 0;
}
