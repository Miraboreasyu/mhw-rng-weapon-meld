#include "test_support.h"

namespace wm::test {
int checks = 0;
std::ofstream transcript;
} // namespace wm::test

using namespace wm::test;

int main(int argc, char** argv) {
    if (argc == 2) {
        transcript.open(argv[1], std::ios::binary);
        CHECK(transcript.good());
    }
    testSelection();
    runDllScenarios();
    std::printf(
        "PASS %d checks: scalar/weighted parity, actual DLL, 3 melding routes, 14 name tables, "
        "recipe-first zh/en CLI, quotas/cross-batch/races and RNG controls. No game or save opened.\n",
        checks);
}
