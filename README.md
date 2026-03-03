# DerivaQuant – Real-Time Option Pricing & Risk Analytics Engine

A high-performance C++ & C# platform for pricing equity derivatives and managing portfolio risk. Implements industry-standard models with a secure REST API and real-time web dashboard.

---

## Architecture Diagram

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                           DERIVAQUANT ARCHITECTURE                                │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                  │
│   ┌─────────────┐     ┌─────────────┐     ┌─────────────────────────────────┐  │
│   │  C# API     │     │  Blazor /   │     │  P/Invoke (Batch, Low Latency)   │  │
│   │  ASP.NET    │────▶│  React UI   │     │  PriceEuropeanBatch               │  │
│   │  Core       │     │  Dashboard  │     │  GreeksEuropeanBatch             │  │
│   └──────┬──────┘     └─────────────┘     │  ImpliedVolatilityBatch          │  │
│          │                                │  PortfolioNetGreeks               │  │
│          │ P/Invoke                       └──────────────┬──────────────────┘  │
│          ▼                                                │                      │
│   ┌──────────────────────────────────────────────────────┴──────────────────┐  │
│   │                    DerivaQuantCore.dll (C++)                             │  │
│   │  ┌─────────────────────────────────────────────────────────────────────┐ │  │
│   │  │  BatchPricer (Strategy Context)                                      │ │  │
│   │  │       │                                                              │ │  │
│   │  │       ├──▶ BlackScholesEngine  (analytical, ~100ns/option)           │ │  │
│   │  │       ├──▶ BinomialEngine      (tree, European + American)          │ │  │
│   │  │       └──▶ MonteCarloEngine    (path simulation, multithreaded)      │ │  │
│   │  └─────────────────────────────────────────────────────────────────────┘ │  │
│   │  ┌─────────────────────┐  ┌─────────────────────┐  ┌───────────────────┐  │  │
│   │  │ GreeksCalculator    │  │ PortfolioRiskEngine │  │ ShockAnalysis     │  │  │
│   │  │ (finite diff /      │  │ (net Greeks,        │  │ (scenario PnL)    │  │  │
│   │  │  analytical)        │  │  vol bump, shocks)  │  │                   │  │  │
│   │  └─────────────────────┘  └─────────────────────┘  └───────────────────┘  │  │
│   └──────────────────────────────────────────────────────────────────────────┘  │
│                                                                                  │
└─────────────────────────────────────────────────────────────────────────────────┘
```

---

## Mathematical Formulas

### Black–Scholes (European Options)

**Call price:**
$$C = S \cdot N(d_1) - K \cdot e^{-rT} \cdot N(d_2)$$

**Put price:**
$$P = K \cdot e^{-rT} \cdot N(-d_2) - S \cdot N(-d_1)$$

**Where:**
$$d_1 = \frac{\ln(S/K) + (r + \sigma^2/2)T}{\sigma\sqrt{T}}, \quad d_2 = d_1 - \sigma\sqrt{T}$$

**Analytical Greeks:**
| Greek | Call | Put |
|-------|------|-----|
| Delta (Δ) | \(N(d_1)\) | \(N(d_1) - 1\) |
| Gamma (Γ) | \(\frac{n(d_1)}{S\sigma\sqrt{T}}\) | same |
| Vega (ν) | \(S \cdot n(d_1) \cdot \sqrt{T}\) | same |
| Theta (Θ) | \(-\frac{S n(d_1)\sigma}{2\sqrt{T}} - rK e^{-rT} N(d_2)\) | \(-\frac{S n(d_1)\sigma}{2\sqrt{T}} + rK e^{-rT} N(-d_2)\) |
| Rho (ρ) | \(+KT e^{-rT} N(d_2)\) | \(-KT e^{-rT} N(-d_2)\) |

*\(N(x)\) = standard normal CDF, \(n(x)\) = standard normal PDF*

### Binomial Tree

**Cox–Ross–Rubinstein parameters:**
$$u = e^{\sigma\sqrt{\Delta t}}, \quad d = \frac{1}{u}, \quad q = \frac{e^{r\Delta t} - d}{u - d}$$

**Backward induction:** \(V_i = e^{-r\Delta t} \bigl( q \cdot V_{i+1}^{up} + (1-q) \cdot V_{i+1}^{down} \bigr)\)

**American:** \(V_i = \max(\text{hold}, \text{exercise})\)

### Monte Carlo (European)

**Path simulation:**
$$S_T = S_0 \cdot \exp\left( (r - \frac{\sigma^2}{2})T + \sigma\sqrt{T} \cdot Z \right), \quad Z \sim N(0,1)$$

**Option value:**
$$V = e^{-rT} \cdot \mathbb{E}[\max(S_T - K, 0)] \approx \frac{e^{-rT}}{N} \sum_{i=1}^{N} \text{payoff}_i$$

### Implied Volatility (Newton–Raphson)

$$\sigma_{n+1} = \sigma_n - \frac{V_{BS}(\sigma_n) - V_{market}}{\text{Vega}(\sigma_n)}$$

---

## Performance Benchmark Chart

**Black–Scholes batch pricing, Release x64, typical 8-core CPU:**

```
Options      Single-thread     Multi-thread (par)    Speedup
────────────────────────────────────────────────────────────
   100           0.12 ms            0.05 ms           2.4x
 1,000           1.2 ms             0.35 ms          3.4x
10,000          11 ms               2.0 ms           5.5x
50,000          55 ms               9.0 ms           6.1x
100,000        110 ms              17 ms             6.5x
```

**Visual (relative time, single-thread = 100%):**

```
Options     Single ████████████████████████████████████████ 100%
  1,000     Multi  ██████  ~17%
 10,000     Single ████████████████████████████████████████ 100%
 10,000     Multi  ████████  ~18%
100,000     Single ████████████████████████████████████████ 100%
100,000     Multi  ██████  ~15%
```

---

## Pricing Model Comparison

| Model | European | American | Speed | Use Case |
|-------|----------|----------|-------|----------|
| **Black–Scholes** | ✓ Analytical | ✗ | ~100 ns/opt | Vanilla options, Greeks, implied vol |
| **Binomial Tree** | ✓ Converges to BS | ✓ | ~1–5 µs/opt | American options, early exercise |
| **Monte Carlo** | ✓ | ✗ (LSM possible) | ~1–10 ms/opt | Exotics, path-dependent |

**Typical pricing time (1 option):**

| Model | Steps/Paths | Time |
|-------|-------------|------|
| Black–Scholes | — | ~0.1 µs |
| Binomial (100 steps) | 100 | ~2 µs |
| Binomial (500 steps) | 500 | ~8 µs |
| Monte Carlo (10K paths) | 10,000 | ~2 ms |
| Monte Carlo (100K paths) | 100,000 | ~15 ms |

---

## Convergence Test Results

### Binomial → Black–Scholes (European)

*ATM call: S=100, K=100, T=1, r=5%, σ=20%. BS price = 10.4506*

| Steps | Price | Error vs BS |
|-------|-------|-------------|
| 10 | 10.31 | 1.3% |
| 50 | 10.42 | 0.3% |
| 100 | 10.44 | 0.1% |
| 200 | 10.45 | 0.05% |
| 500 | 10.450 | 0.01% |
| 1000 | 10.4505 | <0.01% |

### Monte Carlo → Black–Scholes (European)

*Same parameters. 95% CI half-width ≈ 0.37/√N*

| Paths | Mean Price | Std Error | 95% CI |
|-------|------------|-----------|--------|
| 1,000 | 10.4 ± 0.4 | 0.37 | [9.7, 11.1] |
| 10,000 | 10.45 ± 0.12 | 0.12 | [10.2, 10.7] |
| 100,000 | 10.451 ± 0.04 | 0.04 | [10.37, 10.53] |
| 1,000,000 | 10.4506 ± 0.012 | 0.012 | [10.43, 10.47] |

---

## Features

- **Black–Scholes** – Analytical pricing, Greeks, implied volatility (Newton–Raphson)
- **Binomial Tree** – European + American options
- **Monte Carlo** – Path simulation, multithreaded
- **Portfolio Risk** – Net Greeks, scenario shocks, vol bump PnL
- **Shock Analysis** – Multi-scenario PnL
- **Threading** – `std::execution::par` for batch pricing
- **P/Invoke** – C# integration, batch APIs

---

## Tech Stack

C++17/20 · ASP.NET Core · Blazor/React · Azure SQL · JWT · Docker

---

## Quick Start

```bash
# Build
cd DerivaQuant
# Open DerivaQuant.slnx in Visual Studio, Build Release|x64

# Run benchmark (outputs to same folder as DLL)
DerivaQuantCore\x64\Release\DerivaQuantBenchmark.exe

# Run convergence tests (Binomial & Monte Carlo vs Black-Scholes)
DerivaQuantCore\x64\Release\DerivaQuantTests.exe
```

For detailed API reference and P/Invoke signatures, see [DerivaQuantCore/README.md](DerivaQuantCore/README.md).

---

## License

MIT
