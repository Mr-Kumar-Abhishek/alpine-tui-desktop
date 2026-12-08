# COCOMO Engineering Report — `alpine-tui-desktop`

## 1. Project Overview & Scope

| Attribute | Value |
| :--- | :--- |
| **Project** | `alpine-tui-desktop` (`os-desktop`) |
| **Description** | Native C11 `ncursesw`/`panelw` full-OS terminal desktop environment for Alpine Linux |
| **Repository** | https://github.com/Mr-Kumar-Abhishek/alpine-tui-desktop |
| **Author** | Abhishek Kumar (`mr.kumar.abhishek@outlook.in`) |
| **Excluded From SLOC** | `.git/` metadata, compiled artifacts (`*.o`, `os-desktop`) |
| **Exchange Rate Used** | 85 INR per 1 USD *(indicative)* |

---

## 2. Methodology & LaTeX/MathJax Formulas

### A. Model Equations

| Model | Effort $E$ (Person-Months) | Schedule $T$ (Months) | Avg. Team Size $P$ | Best Fit |
| :--- | :--- | :--- | :--- | :--- |
| **Basic COCOMO 81 (Organic)** | $E = 2.4 \cdot K^{1.05}$ | $T = 2.5 \cdot E^{0.38}$ | $P = E / T$ | Small cohesive teams |
| **Basic COCOMO 81 (Semi-Detached)** | $E = 3.0 \cdot K^{1.12}$ | $T = 2.5 \cdot E^{0.35}$ | $P = E / T$ | **C11 / POSIX PTY / `ncursesw` systems** |
| **COCOMO II (Post-Architecture Nominal)** | $E = 2.94 \cdot K^{1.0997}$ | $T = 3.67 \cdot E^{0.3179}$ | $P = E / T$ | Modern post-architecture baseline |

### B. Derived Financial, Depreciation & Efficiency Equations

```math
\begin{aligned}
K &= \frac{\mathrm{SLOC}}{1000} \\[6pt]
C_{\mathrm{COCOMO}} &= \frac{E}{12} \times S_{\mathrm{annual}} \times F_{\mathrm{overhead}} \\[6pt]
D_{\mathrm{monthly}} &= \frac{C_{\mathrm{HW}}}{L_{\mathrm{months}}} = \frac{30{,}000 + 50{,}000}{36} = 2{,}222\ \mathrm{INR/mo} \\[6pt]
C_{\mathrm{direct}}(m) &= C_{\mathrm{LLM}} + \left(D_{\mathrm{monthly}} \times m\right) \\[6pt]
R_{\mathrm{leverage}} &= \frac{C_{\mathrm{COCOMO}}}{C_{\mathrm{direct}}}
\end{aligned}
```

### C. Parameter Definitions

| Symbol | Meaning | Value / Unit |
| :--- | :--- | :--- |
| $K$ | Thousands of source lines of code ($\mathrm{KSLOC}$) | $\mathrm{SLOC} / 1000$ |
| $E$ | Estimated engineering effort | Person-Months ($\mathrm{PM}$) |
| $T$ | Estimated calendar schedule | Months ($\mathrm{mo}$) |
| $P$ | Average staffing level | Engineers ($E / T$) |
| $S_{\mathrm{annual}}$ | Standard annual developer salary (`scc` / `sloccount`) | 56,286 USD/yr |
| $F_{\mathrm{overhead}}$ | Standard organizational overhead factor | 2.40 |
| $S_{\mathrm{loaded}}$ | Loaded annual engineering rate (salary × overhead) | 135,086 USD/yr (11,257 USD/PM) |
| $C_{\mathrm{LLM}}$ | Total Pro LLM tool spend *(shared across both projects)* | 30,000 INR (353 USD) |
| $C_{\mathrm{HW}}$ | Combined CapEx of 2 laptops (30,000 + 50,000 INR) | 80,000 INR (941 USD) |
| $L_{\mathrm{months}}$ | Standard IT hardware straight-line useful life (0% salvage) | 36 months (3 years) |
| $m$ | Project horizon in months | 1.00 / 6.36 / 36.00 mo |

---

## 3. Source Lines of Code (SLOC) Breakdown

| Language / Category | Files | Total Lines | Blank | Comments | SLOC | Share of All SLOC |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| C / Header (`.c`, `.h`) | 13 | 4,483 | 395 | 69 | **4,019** | 87.2% |
| Man Pages (`roff`: `.1`, `.5`) | 3 | 508 | 0 | 0 | **508** | 11.0% |
| Makefile | 1 | 51 | 9 | 0 | **42** | 0.9% |
| Markdown (`README.md`) | 1 | 40 | 6 | 0 | **34** | 0.7% |
| Dotfile (`.gitignore`) | 1 | 9 | 1 | 2 | **6** | 0.1% |
| **Total (All Tracked Text)** | **19** | **5,091** | **411** | **71** | **4,609** | **100.0%** |
| **Code & Build Only (`C/H`, `Makefile`, `.gitignore`)** | **15** | **4,543** | **405** | **71** | **4,067** | **88.2%** |

---

## 4. COCOMO Effort, Schedule & Cost Estimates

### A. Code & Build Only ($K = 4.067$) *(Recommended Engineering View)*

| Model | $K$ ($\mathrm{KSLOC}$) | Effort $E$ ($\mathrm{PM}$) | Schedule $T$ ($\mathrm{mo}$) | Team Size $P$ | Est. Cost (USD) | Est. Cost (INR) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| Basic COCOMO 81 — Organic | 4.067 | 10.47 | 6.10 | 1.72 | 117,864 | 1,00,18,440 |
| **Basic COCOMO 81 — Semi-Detached** | **4.067** | **14.44** | **6.36** | **2.27** | **162,532** | **1,38,15,220** |
| COCOMO II — Post-Architecture Nominal | 4.067 | 13.75 | 8.44 | 1.63 | 154,809 | 1,31,58,765 |

### B. All Tracked Text Including Man Pages & Docs ($K = 4.609$)

| Model | $K$ ($\mathrm{KSLOC}$) | Effort $E$ ($\mathrm{PM}$) | Schedule $T$ ($\mathrm{mo}$) | Team Size $P$ | Est. Cost (USD) | Est. Cost (INR) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| Basic COCOMO 81 — Organic | 4.609 | 11.94 | 6.42 | 1.86 | 134,409 | 1,14,24,765 |
| **Basic COCOMO 81 — Semi-Detached** | **4.609** | **16.61** | **6.68** | **2.48** | **186,978** | **1,58,93,130** |
| COCOMO II — Post-Architecture Nominal | 4.609 | 15.78 | 8.82 | 1.79 | 177,642 | 1,50,99,570 |

---

## 5. Pro LLM Tool Cost & Laptop Depreciation

### A. Hardware Depreciation Schedule (3-Year Straight-Line, 0% Salvage)

| Asset | CapEx (INR) | CapEx (USD) | Annual Depr. (INR/yr) | Monthly Depr. (INR/mo) | Monthly Depr. (USD/mo) | Daily Depr. (INR/day) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| Laptop 1 | 30,000 | 353 | 10,000 | 833 | 9.80 | 28 |
| Laptop 2 | 50,000 | 588 | 16,667 | 1,389 | 16.34 | 46 |
| **Combined (2 Laptops)** | **80,000** | **941** | **26,667** | **2,222** | **26.14** | **74** |

### B. Pro LLM Allocation Across Companion Projects

| Project | Unique Code/Config SLOC | Allocation Share | Allocated LLM Cost (INR) | Allocated LLM Cost (USD) |
| :--- | ---: | ---: | ---: | ---: |
| **`alpine-tui-desktop`** | **4,067** | **53.4%** | **16,010** | **188** |
| `alpine-os-ss-ranked` *(unique)* | 3,554 | 46.6% | 13,990 | 165 |
| **Combined Total** | **7,621** | **100.0%** | **30,000** | **353** |

### C. Direct Spend vs. COCOMO 81 Semi-Detached Benchmark (Code & Build)

| Cost Scenario | LLM Share (INR) | Hardware Depr. (INR) | Total Direct (INR) | Total Direct (USD) | COCOMO + Direct (USD) | Leverage $R$ | Direct Savings |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **1-Month Actual Sprint** *(53.4% share)* | 16,010 | 1,186 | **17,196** | **202** | 162,734 | **803x** | 99.88% |
| **COCOMO Schedule** *(6.36 mo, full 2 laptops)* | 16,010 | 14,143 | **30,153** | **355** | 162,887 | **458x** | 99.78% |
| **Full 100% CapEx Upper Bound** *(53.4% of 80k)* | 16,010 | 42,693 | **58,703** | **691** | 163,223 | **235x** | 99.58% |

---

## 6. Executive Summary

| Key Metric | Code & Build Only | All Tracked Text |
| :--- | ---: | ---: |
| **SLOC** | 4,067 | 4,609 |
| **COCOMO 81 Semi-Detached Effort** | 14.44 PM | 16.61 PM |
| **COCOMO 81 Semi-Detached Schedule** | 6.36 mo (~2.3 engineers) | 6.68 mo (~2.5 engineers) |
| **Traditional COCOMO Cost Benchmark** | 162,532 USD (1,38,15,220 INR) | 186,978 USD (1,58,93,130 INR) |
| **Actual Direct Cost (1-Mo Sprint: LLM + 2-Laptop Depr.)** | 17,196 INR (202 USD) | 17,196 INR (202 USD) |
| **Direct Cost Leverage ($R$)** | **803x** | **924x** |
