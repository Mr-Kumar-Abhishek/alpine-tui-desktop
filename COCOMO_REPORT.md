# COCOMO Engineering Report — `alpine-tui-desktop`

Estimated software development effort, schedule, team size, and cost for **`alpine-tui-desktop` (`os-desktop`)** — a native C11 `ncursesw`/`panelw` full-OS terminal desktop environment for Alpine Linux.

---

## Methodology

All models compute development effort in **person-months** ($\text{PM}$), schedule in **months** ($T$), average team size ($P$), and estimated cost ($C$) from thousands of source lines of code ($\text{KSLOC} = \text{SLOC} / 1000$):

| Model | Effort ($\text{PM}$) | Schedule ($T$, months) | Avg. Team Size ($P$) |
| :--- | :--- | :--- | :--- |
| **Basic COCOMO 81 (Organic)** | $E = 2.4 \times \text{KSLOC}^{1.05}$ | $T = 2.5 \times E^{0.38}$ | $P = E / T$ |
| **Basic COCOMO 81 (Semi-Detached)** *(best fit for C11 / POSIX PTY / `ncursesw`)* | $E = 3.0 \times \text{KSLOC}^{1.12}$ | $T = 2.5 \times E^{0.35}$ | $P = E / T$ |
| **COCOMO II (Post-Architecture Nominal)** | $E = 2.94 \times \text{KSLOC}^{1.0997}$ | $T = 3.67 \times E^{0.3179}$ | $P = E / T$ |

**Cost Formula (`scc` / `sloccount` standard baseline):**

$$
\text{Cost} = \frac{E}{12} \times S_{\text{annual}} \times F_{\text{overhead}}
$$

where $S_{\text{annual}} = 56{,}286\ \text{USD/yr}$ and $F_{\text{overhead}} = 2.4$, yielding $135{,}086\ \text{USD/yr}$ ($\approx 11{,}257\ \text{USD/PM}$).

- **Exclusions:** `.git/` metadata and compiled build artifacts (`*.o`, `os-desktop`).

---

## Source Lines of Code (SLOC) Breakdown

| Language / Category | Files | Total Lines | Blank | Comments | SLOC |
| :--- | ---: | ---: | ---: | ---: | ---: |
| C / Header (`.c`, `.h`) | 13 | 4,483 | 395 | 69 | **4,019** |
| Man Pages (`roff`: `.1`, `.5`) | 3 | 508 | 0 | 0 | **508** |
| Makefile | 1 | 51 | 9 | 0 | **42** |
| Markdown (`README.md`) | 1 | 40 | 6 | 0 | **34** |
| Dotfile (`.gitignore`) | 1 | 9 | 1 | 2 | **6** |
| **Total (All Tracked Text)** | **19** | **5,091** | **411** | **71** | **4,609** |
| **Code & Build Only (`C/H`, `Makefile`, `.gitignore`)** | **15** | **4,543** | **405** | **71** | **4,067** |

---

## COCOMO Estimates

### 1. Code & Build Only (`4,067 SLOC` / `4.067 KSLOC`) *(Recommended Engineering View)*

| Model | Effort (Person-Months) | Schedule (Months) | Avg. Team Size | Estimated Cost |
| :--- | ---: | ---: | ---: | ---: |
| Basic COCOMO 81 — Organic | 10.47 PM | 6.10 mo | 1.72 | $117,864 |
| **Basic COCOMO 81 — Semi-Detached** | **14.44 PM** | **6.36 mo** | **2.27** | **$162,532** |
| COCOMO II — Post-Architecture Nominal | 13.75 PM | 8.44 mo | 1.63 | $154,809 |

### 2. All Tracked Text Including Man Pages & Docs (`4,609 SLOC` / `4.609 KSLOC`)

| Model | Effort (Person-Months) | Schedule (Months) | Avg. Team Size | Estimated Cost |
| :--- | ---: | ---: | ---: | ---: |
| Basic COCOMO 81 — Organic | 11.94 PM | 6.42 mo | 1.86 | $134,409 |
| **Basic COCOMO 81 — Semi-Detached** | **16.61 PM** | **6.68 mo** | **2.48** | **$186,978** |
| COCOMO II — Post-Architecture Nominal | 15.78 PM | 8.82 mo | 1.79 | $177,642 |

---

## Pro LLM Tool Cost, Hardware Depreciation & AI-Assisted Efficiency

Actual direct tooling and hardware costs across both companion projects (`alpine-tui-desktop` + `alpine-os-ss-ranked`) consist of:

1. **Pro LLM Tooling:** **₹30,000 INR** (≈ \$353 USD at an indicative rate of ₹85/USD)
2. **Hardware Depreciation (2 Laptops):** Laptop 1 (**₹30,000 INR**) + Laptop 2 (**₹50,000 INR**) = **₹80,000 INR** (≈ \$941 USD) combined CapEx, depreciated straight-line over a standard **3-year (36-month)** IT useful life (0% salvage value):

$$
D_{\text{monthly}} = \frac{30{,}000 + 50{,}000}{36} = 2{,}222\ \text{INR/mo}\ (\approx 26\ \text{USD/mo}), \qquad D_{\text{annual}} = 26{,}667\ \text{INR/yr}\ (\approx 314\ \text{USD/yr})
$$

$$
C_{\text{direct}}(m) = C_{\text{LLM}} + \left(D_{\text{monthly}} \times m\right), \qquad \text{Efficiency Ratio} = \frac{\text{Cost}_{\text{COCOMO}}}{C_{\text{direct}}}
$$

### Hardware Depreciation Breakdown (3-Year Straight-Line)

| Asset | Purchase Price (INR) | Annual Depreciation (INR/yr) | Monthly Depreciation (INR/mo) | Monthly Approx. USD |
| :--- | ---: | ---: | ---: | ---: |
| Laptop 1 | ₹30,000 | ₹10,000 | ₹833 | \$9.80 |
| Laptop 2 | ₹50,000 | ₹16,667 | ₹1,389 | \$16.34 |
| **Combined (2 Laptops)** | **₹80,000** | **₹26,667** | **₹2,222** | **\$26.14** |

### Total Cost Comparison (`alpine-tui-desktop`, 57.7% SLOC Share)

| Cost Scenario | LLM Share (INR) | Hardware Depr. (INR) | Total Direct Spend (INR) | Approx. USD (₹85/USD) | COCOMO 81 Semi-Detached (Code) + Direct | Cost Leverage ($\text{Cost}_{\text{COCOMO}} / C_{\text{direct}}$) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| **1-Month Actual Sprint** *(allocated 57.7%)* | ₹17,316 | ₹1,283 | **₹18,599** | **\$219** | \$162,751 | **~743x** *(99.87% savings)* |
| **COCOMO Schedule Equivalent** *(6.36 mo full 2 laptops)* | ₹17,316 | ₹14,133 | **₹31,449** | **\$370** | \$162,902 | **~439x** *(99.77% savings)* |
| **Full 100% CapEx Upper Bound** *(allocated 57.7% of ₹80k)* | ₹17,316 | ₹46,177 | **₹63,493** | **\$747** | \$163,279 | **~218x** *(99.54% savings)* |

---

## Summary

Under **Basic COCOMO 81 Semi-Detached**, the `4.067 KSLOC` native C11 codebase represents an estimated **14.44 person-months** (~6.4 months with ~2–3 systems engineers, ~\$163k) — or **16.61 person-months** (~\$187k) when including the accompanying `man-db` manual pages (`os-desktop(1)`, `desktop-tui(1)`, `os-desktop.conf(5)`) and documentation. Including both the **₹30,000 INR** total Pro LLM spend and **3-year straight-line depreciation on two laptops (₹30,000 + ₹50,000 = ₹80,000 CapEx → ₹2,222/month)**, the allocated direct cost for `alpine-tui-desktop` is **₹18,599 INR** (≈ \$219 USD) for a 1-month sprint — or **₹31,449 INR** (≈ \$370 USD) over the full 6.36-month COCOMO-equivalent schedule — representing **>99.5% lower direct spend** than the traditional COCOMO benchmark.
