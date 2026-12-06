#include "test_framework.hpp"

int main() {
    int failed_cases = 0;
    for (const auto& t : cgrtest::registry()) {
        const int before = cgrtest::failures();
        try {
            t.fn();
        } catch (const std::exception& e) {
            ++cgrtest::failures();
            std::cerr << "    EXCEPTION: " << e.what() << "\n";
        }
        const bool ok = cgrtest::failures() == before;
        if (!ok) ++failed_cases;
        std::cout << (ok ? "[ OK ] " : "[FAIL] ") << t.name << "\n";
    }
    std::cout << "\n" << cgrtest::registry().size() - failed_cases << "/" << cgrtest::registry().size()
              << " test cases passed\n";
    return failed_cases == 0 ? 0 : 1;
}
