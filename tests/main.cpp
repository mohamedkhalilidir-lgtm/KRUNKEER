// tests/main.cpp — synthetic suite runner.
// Pulls in every test_*.cpp via translation units; nothing else here.

#include "TestHarness.h"

#if defined(_DEBUG)
#include <crtdbg.h>

// Debug runs enable the CRT leak checker and route its report to stdout, so
// "shutdown without leaks" is observable in CI output rather than only in a
// debugger window. Any object still alive at exit prints a block list here.
static void enableLeakReporting() {
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDOUT);
}
#endif

int main() {
#if defined(_DEBUG)
    enableLeakReporting();
#endif
    return krk::test::runAll();
}
