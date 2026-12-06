#pragma once

#include <cmath>

// Asimetrik tanh soft clipper, ADAA (antiderivative anti-aliasing) ile.
//
//   f(x) = tanh(x + bias) - tanh(bias)      (f(0) = 0; bias != 0 -> cift harmonikler)
//
// ADAA: f her ornekte tek noktada degil, bir onceki ornekle arasindaki
// ortalamasi olarak hesaplanir:  y = (F(x[n]) - F(x[n-1])) / (x[n] - x[n-1]),
// F = f'nin integrali. Clipping'in urettigi ve Nyquist'ten geri katlanan
// (aliasing) yuksek armonikleri buyuk olcude bastirir. Oversampling ile
// birlikte kullanilir. Amp ve Drive ortak kullanir.
class AdaaClipper
{
public:
    explicit AdaaClipper (float biasToUse = 0.0f) noexcept
        : bias (biasToUse), biasOffset (std::tanh (biasToUse)) {}

    float shape (float x) const noexcept { return std::tanh (x + bias) - biasOffset; }

    // 'previous': cagiranin tuttugu, bu kanal/stage icin bir onceki giris.
    float process (float x, float& previous) const noexcept
    {
        const auto difference = (double) x - (double) previous;
        float y;

        // Ardisik ornekler cok yakinsa bolme sayisal olarak bozulur; o zaman
        // ortalama noktadaki deger ayni sonucu verir.
        if (std::abs (difference) < 1.0e-5)
            y = shape (0.5f * (x + previous));
        else
            y = (float) ((integral (x) - integral (previous)) / difference);

        previous = x;
        return y;
    }

private:
    // F(x) = log(cosh(x + bias)) - tanh(bias) * x.
    // log(cosh(u)) tasmasin diye: |u| + log(1 + e^(-2|u|)) - log(2).
    // double: F'ler buyuk ve birbirine yakin; farklari float'ta kaybolurdu.
    double integral (double x) const noexcept
    {
        const auto u = std::abs (x + (double) bias);
        return u + std::log1p (std::exp (-2.0 * u)) - 0.69314718055994531 - (double) biasOffset * x;
    }

    float bias, biasOffset;
};
