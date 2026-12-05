// Tum test siniflari kendilerini statik olarak kaydeder; burada hepsi calisir.
#include <juce_core/juce_core.h>
#include <iostream>

int main()
{
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runAllTests();

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        const auto* result = runner.getResult (i);
        failures += result->failures;

        std::cout << (result->failures == 0 ? "[ OK ] " : "[FAIL] ")
                  << result->unitTestName << " / " << result->subcategoryName
                  << "  (" << result->passes << " passed, " << result->failures << " failed)\n";

        for (const auto& message : result->messages)
            std::cout << "       " << message << "\n";
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
