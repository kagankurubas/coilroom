// CoilroomRender: DI kaydini her amp modelinden gecirip Renders/ altina yazar.
//
//   CoilroomRender <di.wav> [--out <klasor>] [--ir <cab_ir.wav>] [--no-cab]

#include "RenderCore.h"

#include <iostream>

namespace
{
    void printUsage()
    {
        std::cout << "Kullanim: CoilroomRender <di.wav> [--out <klasor>] [--ir <cab_ir.wav>] [--no-cab]\n"
                     "  --out     cikti klasoru (varsayilan: ./Renders)\n"
                     "  --ir      varsayilan kabin (1x12 SM57) yerine bu cab IR'i (mono WAV/AIFF/FLAC, en fazla 1 sn)\n"
                     "  --no-cab  sadece amp (cab yok)\n";
    }
}

int main (int argc, char* argv[])
{
    // MessageManager yok: dosya/DSP islemleri icin gerekmiyor; JUCE'un
    // statik nesneleri icin ScopedJuceInitialiser_GUI'ye de gerek yok.
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (juce::String::fromUTF8 (argv[i]));

    if (args.isEmpty() || args.contains ("--help") || args.contains ("-h"))
    {
        printUsage();
        return args.isEmpty() ? 1 : 0;
    }

    const auto cwd = juce::File::getCurrentWorkingDirectory();
    OfflineRender::Options options;
    options.outputDirectory = cwd.getChildFile ("Renders");

    for (int i = 0; i < args.size(); ++i)
    {
        const auto& arg = args[i];
        auto nextValue = [&] () -> juce::String
        {
            if (i + 1 >= args.size()) { std::cout << arg << " bir deger bekliyor.\n"; std::exit (1); }
            return args[++i];
        };

        if (arg == "--out")         options.outputDirectory = cwd.getChildFile (nextValue());
        else if (arg == "--ir")     options.settings.impulseResponse = cwd.getChildFile (nextValue());
        else if (arg == "--no-cab") options.settings.useCab = false;
        else if (arg.startsWith ("--"))
        {
            std::cout << "Bilinmeyen secenek: " << arg << "\n";
            printUsage();
            return 1;
        }
        else if (options.input == juce::File())
            options.input = cwd.getChildFile (arg);
        else
        {
            std::cout << "Birden fazla giris dosyasi verildi: " << arg << "\n";
            return 1;
        }
    }

    if (options.input == juce::File())
    {
        printUsage();
        return 1;
    }

    juce::String summary;
    const auto result = OfflineRender::run (options, summary);
    if (result.failed())
    {
        std::cout << "HATA: " << result.getErrorMessage() << "\n";
        return 1;
    }

    std::cout << summary;
    return 0;
}
