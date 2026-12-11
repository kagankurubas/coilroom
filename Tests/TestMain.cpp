// Tum test siniflari kendilerini statik olarak kaydeder; burada hepsi calisir.
// Tek kategori: CoilroomTests <kategori>  (or. Robustness, Preset, Tools)
#include <juce_core/juce_core.h>
#include <iostream>

int main (int argc, char* argv[])
{
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    if (argc > 1)
        runner.runTestsInCategory (argv[1]);
    else
        runner.runAllTests();

    if (runner.getNumResults() == 0)
    {
        std::cout << "Test bulunamadi. Kategoriler: " << juce::UnitTest::getAllCategories().joinIntoString (", ") << std::endl;
        return 1;
    }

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
