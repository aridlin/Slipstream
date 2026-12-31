#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <iterator>
namespace bank {
// USD cross rates, 2026-12-30. Source and snapshot details in README.
struct Tender {
    const char *code;
    double perDollar;
};
inline constexpr Tender currencies[] = {
    {"USD", 1},
    {"PLN", 4.17002776},
    {"RUB", 81.99883066},
    {"MXN", 19.91134862},
    {"UAH", 45.16031616},
    {"EUR", 0.94096165},
    {"GBP", 0.78547924},
    {"AED", 3.6725},
    {"JPY", 162.53099928},
    {"AUD", 1.53981032},
    {"CAD", 1.44173441},
    {"NZD", 1.86135063},
    {"CHF", 0.86717972},
    {"BRL", 5.67414273},
    {"PHP", 64.27515555},
    {"ARS", 1629.47905902},
    {"CLP", 1025.89292944},
    {"COP", 3420.83256676},
    {"DOP", 61.17876075},
    {"UYU", 41.50525399},
    {"CNY", 6.6642666},
    {"DKK", 7.03419198},
    {"SEK", 10.56588834},
    {"NOK", 10.0065567},
    {"KRW", 1334.02926849},
    {"INR", 93.63777824},
    {"TWD", 33.0578076},
    {"THB", 33.93113378},
    {"IDR", 18494.12795366},
    {"VND", 26050.85758598},
    {"KHR", 4090.26197632},
    {"LAK", 22721.19752468},
    {"MNT", 3628.58396568},
    {"KZT", 451.8875691},
    {"UZS", 12263.69117386},
    {"TJS", 9.2190343},
    {"BDT", 125.57180735},
    {"NPR", 149.89067351},
    {"BTN", 93.63777824},
    {"LKR", 334.19508415},
    {"PKR", 277.55316358},
    {"AFN", 66.53789505},
    {"GEL", 2.58081692},
    {"AMD", 357.21294662},
    {"AZN", 1.70009975},
    {"BYN", 3.02050947},
    {"MDL", 18.78785143},
    {"RSD", 110.53007461},
    {"CZK", 23.04547962},
    {"HUF", 343.20370597},
    {"RON", 5.03375486},
    {"TRY", 51.70133003},
    {"ISK", 127.22039088},
    {"ALL", 83.884541},
    {"MKD", 57.87366591},
    {"BAM", 1.84036102},
    {"BHD", 0.376},
    {"LYD", 6.58043993},
    {"GHS", 11.84147795},
    {"KES", 130.01602437},
    {"XOF", 617.23037992},
    {"XAF", 617.23037992},
    {"XPF", 112.28659287},
    {"XCD", 2.70591146},
    {"XCG", 1.80547828},
    {"BOB", 11.68693957},
    {"PYG", 6189.41973268},
    {"PEN", 3.50677405},
    {"BZD", 2.01247329},
    {"GTQ", 7.66227886},
    {"NIO", 36.86557711},
    {"HNL", 26.87951301},
    {"PAB", 1},
    {"CRC", 444.85166632},
    {"BBD", 2},
    {"BSD", 1},
    {"JMD", 158.88619342},
    {"TTD", 6.79932257},
    {"GYD", 210.49416544},
    {"SRD", 37.45677119},
    {"KYD", 0.83195417},
    {"AWG", 1.79},
    {"FKP", 0.78547924},
    {"BMD", 1},
    {"HTG", 131.71944187},
    {"ILS", 3.31698936},
    {"JOD", 0.709},
    {"QAR", 3.64},
    {"KWD", 0.31176524},
    {"OMR", 0.3848507},
    {"SAR", 3.75},
    {"LBP", 90185.01162508},
    {"IQD", 1522.55585815},
    {"EGP", 53.79221105},
    {"MAD", 10.29555365},
    {"NGN", 1391.48461837},
    {"ETB", 162.0532564},
    {"BWP", 14.51859137},
    {"UGX", 4322.5619003},
    {"ZAR", 17.88029426},
    {"ZMW", 22.8509014},
    {"GMD", 74.46226355},
    {"DJF", 178.39335382},
    {"TZS", 2811.23343406},
    {"RWF", 1481.76131212},
    {"MUR", 47.73355836},
    {"MGA", 4632.23276138},
    {"SCR", 14.38351094},
    {"SLE", 23.68507727},
    {"LSL", 17.88029426},
    {"SZL", 17.88029426},
    {"NAD", 17.88029426},
    {"STN", 23.17583343},
    {"KMF", 462.92278494},
    {"CVE", 103.75984096},
    {"BIF", 3015.78757393},
    {"GNF", 8985.11239539},
    {"CDF", 2316.88181251},
    {"SOS", 573.73289066},
    {"ERN", 15},
    {"FJD", 2.32353493},
    {"PGK", 4.54538838},
    {"SBD", 8.20515568},
    {"VUV", 123.40593456},
    {"WST", 2.84142185},
    {"TOP", 2.41808836},
    {"MVR", 15.44240518},
    {"BND", 1.30071117},
    {"SGD", 1.30071117},
    {"MYR", 4.15763452},
    {"HKD", 7.84105163},
    {"MOP", 8.07628318},
    {"KGS", 87.45941057},
};
// The wallet has a single settlement currency. Lock the PLN rate to
// whole grosz per dollar so converting the entire wallet is reversible.
constexpr int groszPerDollar = []() constexpr {
    for (auto &c : currencies)
        if (std::string_view(c.code) == "PLN")
            return int(c.perDollar * 100 + .5);
    return 0;
}();
static_assert(groszPerDollar > 0);

inline std::string decimal(long long minor, int digits) {
    auto text = std::to_string(minor);
    if (!digits)
        return text;
    if (int(text.size()) <= digits)
        text.insert(0, digits + 1 - text.size(), '0');
    text.insert(text.size() - digits, ".");
    return text;
}
inline constexpr size_t currencyIndex(uint32_t ticket) {
    return (ticket * 2654435761u) % std::size(currencies);
}
inline std::string price(uint32_t ticket, int n, int change = 0) {
    auto &c = currencies[currencyIndex(ticket)];
    std::string unit = c.code;
    long long grosz = 1LL * n * groszPerDollar + change;
    if (unit == "PLN")
        return decimal(grosz, 2) + " zł";
    // Keep prices in local minor units. A tiny fractional balance can
    // round up to the next whole shop unit. Mark that case explicitly.
    const std::string_view zero[] = {"BIF", "CLP", "DJF", "GNF", "ISK", "JPY", "KMF", "KRW",
                                     "PYG", "RWF", "UGX", "VND", "VUV", "XAF", "XOF", "XPF"};
    const std::string_view three[] = {"BHD", "IQD", "JOD", "KWD", "LYD", "OMR"};
    int digits = 2;
    for (auto id : zero)
        if (id == unit)
            digits = 0;
    for (auto id : three)
        if (id == unit)
            digits = 3;
    constexpr int scale[] = {1, 10, 100, 1000};
    const double minor = c.perDollar * scale[digits];
    auto amount = std::llround(minor * grosz / groszPerDollar);
    bool below = change && (amount == std::llround(minor * (n + 1)) || !amount);
    if (below && !amount)
        amount = 1;
    auto label = decimal(amount, digits);
    return (below ? "<" : "") + (unit == "USD" ? "$" + label : label + " " + unit);
}
} // namespace bank
