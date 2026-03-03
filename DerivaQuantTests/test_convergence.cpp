/**
 * Convergence tests for DerivaQuant pricing engines.
 * Verifies Binomial and Monte Carlo prices converge to Black-Scholes as steps/paths increase.
 *
 * Run from output directory (same folder as DerivaQuantCore.dll).
 */

#include "types.hpp"
#include <iostream>
#include <cmath>
#include <iomanip>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

using namespace DerivaQuant;

typedef void (*PriceBatchExFn)(const OptionSpec*, int, int, int, int, int, double*);

static PriceBatchExFn g_priceBatchEx = nullptr;

static bool loadDll() {
#ifdef _WIN32
    HMODULE dll = LoadLibraryA("DerivaQuantCore.dll");
    if (!dll) return false;
    g_priceBatchEx = (PriceBatchExFn)GetProcAddress(dll, "PriceBatchEx");
    return g_priceBatchEx != nullptr;
#else
    void* dll = dlopen("libDerivaQuantCore.so", RTLD_LAZY);
    if (!dll) return false;
    g_priceBatchEx = (PriceBatchExFn)dlsym(dll, "PriceBatchEx");
    return g_priceBatchEx != nullptr;
#endif
}

static double priceWithModel(const OptionSpec& spec, int model,
    int binomialSteps, int mcPaths, int mcThreads) {
    double price = 0.0;
    g_priceBatchEx(&spec, 1, model, binomialSteps, mcPaths, mcThreads, &price);
    return price;
}

/** Reference: European Call S=100, K=100, T=1, r=5%, sigma=20% -> BS ~10.4506 */
static OptionSpec makeTestSpec() {
    OptionSpec spec = {};
    spec.spot = 100.0;
    spec.strike = 100.0;
    spec.timeToExpiry = 1.0;
    spec.riskFreeRate = 0.05;
    spec.volatility = 0.2;
    spec.optionType = 0;  // Call
    spec.exerciseStyle = 0;  // European
    return spec;
}

/** Binomial convergence: price should approach BS as steps increase. */
static bool testBinomialConvergence(double bsPrice, const OptionSpec& spec) {
    const double tol = 0.01;  // Within 1 cent of BS for large steps
    const int steps[] = { 50, 100, 200, 500, 1000, 2000 };
    const int n = sizeof(steps) / sizeof(steps[0]);

    std::cout << "\n=== Binomial Convergence (European Call) ===\n";
    std::cout << "BS reference: " << std::fixed << std::setprecision(4) << bsPrice << "\n";
    std::cout << std::setw(10) << "Steps" << std::setw(12) << "Price" << std::setw(12) << "Error" << "  Status\n";
    std::cout << std::string(45, '-') << "\n";

    bool allPass = true;
    for (int i = 0; i < n; ++i) {
        double p = priceWithModel(spec, 1, steps[i], 0, 0);
        double err = std::abs(p - bsPrice);
        bool pass = (steps[i] >= 500) ? (err < tol) : (err < 0.05);  // Looser for small steps
        if (!pass) allPass = false;
        std::cout << std::setw(10) << steps[i] << std::setw(12) << std::setprecision(4) << p
            << std::setw(12) << std::setprecision(4) << err
            << "  " << (pass ? "PASS" : "FAIL") << "\n";
    }
    return allPass;
}

/** Monte Carlo convergence: price should approach BS as paths increase. */
static bool testMonteCarloConvergence(double bsPrice, const OptionSpec& spec) {
    const double tol = 0.10;  // MC has sampling noise; 10 cent tolerance for 100k paths
    const int paths[] = { 1000, 5000, 10000, 50000, 100000 };
    const int n = sizeof(paths) / sizeof(paths[0]);

    std::cout << "\n=== Monte Carlo Convergence (European Call) ===\n";
    std::cout << "BS reference: " << std::fixed << std::setprecision(4) << bsPrice << "\n";
    std::cout << std::setw(10) << "Paths" << std::setw(12) << "Price" << std::setw(12) << "Error" << "  Status\n";
    std::cout << std::string(45, '-') << "\n";

    bool allPass = true;
    for (int i = 0; i < n; ++i) {
        double p = priceWithModel(spec, 2, 0, paths[i], 0);
        double err = std::abs(p - bsPrice);
        bool pass = (paths[i] >= 50000) ? (err < tol) : (err < 0.30);  // Looser for few paths
        if (!pass) allPass = false;
        std::cout << std::setw(10) << paths[i] << std::setw(12) << std::setprecision(4) << p
            << std::setw(12) << std::setprecision(4) << err
            << "  " << (pass ? "PASS" : "FAIL") << "\n";
    }
    return allPass;
}

int main() {
    std::cout << "DerivaQuant Convergence Tests\n";
    std::cout << "=============================\n";

    if (!loadDll()) {
        std::cerr << "Failed to load DerivaQuantCore.dll. Run from output directory.\n";
        return 1;
    }

    OptionSpec spec = makeTestSpec();
    double bsPrice = priceWithModel(spec, 0, 0, 0, 0);

    bool binOk = testBinomialConvergence(bsPrice, spec);
    bool mcOk = testMonteCarloConvergence(bsPrice, spec);

    std::cout << "\n=============================\n";
    std::cout << "Binomial: " << (binOk ? "PASS" : "FAIL") << "\n";
    std::cout << "Monte Carlo: " << (mcOk ? "PASS" : "FAIL") << "\n";
    return (binOk && mcOk) ? 0 : 1;
}
