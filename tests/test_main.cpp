// Runs every registered unit test. Usage: bminor_tests [name-filter]
#include <cstring>

#include "test_framework.hpp"

int main(int argc, char** argv) {
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int run = 0;
    int failedTests = 0;
    for (const auto& t : testing::registry()) {
        if (filter && !std::strstr(t.name, filter)) continue;
        int before = testing::failures();
        try {
            t.fn();
        } catch (const std::exception& e) {
            testing::reportFailure(t.name, 0, std::string("uncaught exception: ") + e.what());
        } catch (...) {
            testing::reportFailure(t.name, 0, "uncaught non-standard exception");
        }
        ++run;
        bool ok = testing::failures() == before;
        if (!ok) ++failedTests;
        std::cout << (ok ? "[ OK ] " : "[FAIL] ") << t.name << '\n';
    }
    std::cout << '\n' << run - failedTests << '/' << run << " tests passed, " << testing::failures()
              << " failed check(s)\n";
    return failedTests == 0 ? 0 : 1;
}
