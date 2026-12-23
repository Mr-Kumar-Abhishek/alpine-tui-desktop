# COCOMO II.2000 & COCOMO 81 Engineering Report — `alpine-tui-desktop`

## 1. Project Overview & Scope

| Attribute | Value |
| :--- | :--- |
| **Project** | `alpine-tui-desktop` (`os-desktop` **v1.3.1** + `tui`) |
| **Description** | Native C11 `ncursesw`/`panelw` full-OS terminal desktop environment for Alpine Linux with Return-to-TUI-from-Bash (`Ctrl+B`, `SIGUSR1`, `exit`/`Ctrl+D`, `--resume`), 6 PTY color schemes, 16/256/TrueColor SGR, UTF-8 block rendering (`chafa`/`timg`/`mpv`), GNU `screen`, & Python PTY TDD |
| **Repository** | https://github.com/Mr-Kumar-Abhishek/alpine-tui-desktop |
| **Latest Release** | [`v1.3.1`](https://github.com/Mr-Kumar-Abhishek/alpine-tui-desktop/releases/tag/v1.3.1) |
| **Author** | Abhishek Kumar (`mr.kumar.abhishek@outlook.in`) |
| **Excluded From SLOC** | `.git/` metadata, `__pycache__/`, compiled artifacts (`*.o`, `os-desktop`), `COCOMO_REPORT.md` |
| **Exchange Rate Used** | 85 INR per 1 USD *(all cost & hardware tables reported in both **USD** and **INR**)* |

---

## 2. Methodology & LaTeX/MathJax Formulas

### A. Model Equations (Boehm et al., 1981 & COCOMO II.2000 Post-Architecture)

| Model | Effort $E$ (Person-Months) | Schedule $T$ (Months) | Avg. Team Size $P$ | Best Fit |
| :--- | :--- | :--- | :--- | :--- |
| **Basic COCOMO 81 (Organic)** | $E = 2.4 \cdot K^{1.05}$ | $T = 2.5 \cdot E^{0.38}$ | $P = E / T$ | Small cohesive teams |
| **Basic COCOMO 81 (Semi-Detached)** | $E = 3.0 \cdot K^{1.12}$ | $T = 2.5 \cdot E^{0.35}$ | $P = E / T$ | C11 / POSIX PTY / `ncursesw` systems |
| **COCOMO II.2000 — Nominal** | $E = 2.94 \cdot K^{1.0997}$ | $T = 3.67 \cdot E^{0.31794}$ | $P = E / T$ | Post-Architecture uncalibrated baseline |
| **COCOMO II.2000 — Classical Calibrated** | $E = 2.94 \cdot K^{1.0256} \cdot 0.464095$ | $T = 3.67 \cdot E^{0.30312}$ | $P = E / T$ | Experienced systems/C11 engineer |
| **COCOMO II.2000 — AI-Tools Calibrated** | $E = 2.94 \cdot K^{0.9622} \cdot 0.205543$ | $T = 3.67 \cdot E^{0.29044}$ | $P = E / T$ | **Solo AI-assisted engineering (`TOOL = Very High`)** |

### B. COCOMO II.2000 Calibration Drivers

| Calibration Tier | Scale Factors ($SF_j$) | $\sum SF_j$ | $E_{\text{exp}}$ | Effort Multipliers ($EM_i \neq 1.0$) | $\mathrm{EAF}$ |
| :--- | :--- | ---: | ---: | :--- | ---: |
| **Nominal** | All Nominal | 18.97 | 1.0997 | All `1.00` | `1.000000` |
| **Classical Calibrated** | `PREC=H (2.48)`, `FLEX=H (2.03)`, `RESL=H (2.83)`, `TEAM=VH (1.10)`, `PMAT=H (3.12)` | 11.56 | 1.0256 | `ACAP=0.85`, `PCAP=0.88`, `APEX=0.88`, `PLEX=0.91`, `LTEX=0.91`, `TOOL=0.90`, `SITE=0.86`, `RELY=1.10` | `0.464095` |
| **AI-Tools Calibrated** | `PREC=VH (1.24)`, `FLEX=VH (1.01)`, `RESL=VH (1.41)`, `TEAM=XH (0.00)`, `PMAT=VH (1.56)` | 5.22 | 0.9622 | `ACAP=0.71`, `PCAP=0.76`, `APEX=0.81`, `PLEX=0.91`, `LTEX=0.91`, `TOOL=0.78`, `SITE=0.80`, `DOCU=0.91` | `0.205543` |

### C. Derived Financial, Depreciation & Efficiency Equations

```math
\begin{aligned}
K &= \frac{\mathrm{SLOC}}{1000}, \qquad E_{\mathrm{exp}} = 0.91 + 0.01 \sum_{j=1}^{5} SF_j, \qquad F_{\mathrm{sched}} = 0.28 + 0.2\,(E_{\mathrm{exp}} - 0.91) \\[6pt]
C_{\mathrm{COCOMO,USD}} &= \frac{E}{12} \times S_{\mathrm{annual}} \times F_{\mathrm{overhead}} = E \times 11{,}257.20\ \mathrm{USD}, \qquad \mathrm{Hours} = E \times 152 \\[6pt]
D_{\mathrm{monthly}} &= \frac{C_{\mathrm{HW}}}{L_{\mathrm{months}}} = \frac{\$941}{36} = \$26.14/\mathrm{mo}\ \left(\frac{80{,}000\ \mathrm{INR}}{36} = 2{,}222\ \mathrm{INR/mo}\right) \\[6pt]
C_{\mathrm{direct}}(m) &= C_{\mathrm{LLM}} + \left(D_{\mathrm{monthly}} \times m\right), \qquad R_{\mathrm{leverage}} = \frac{C_{\mathrm{COCOMO,USD}}}{C_{\mathrm{direct,USD}}}
\end{aligned}
```

---

## 3. Source Lines of Code (SLOC) Breakdown (`v1.3.1`)

| Language / Category | Files | Total Lines | Blank | Comments | SLOC | Share of All SLOC |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| C / Header (`.c`, `.h`) | 13 | 5,072 | 438 | 70 | **4,564** | 83.3% |
| Python PTY TDD (`tests/test_tui_return.py`) | 1 | 260 | 24 | 1 | **235** | 4.3% |
| Makefile | 1 | 52 | 9 | 0 | **43** | 0.8% |
| Shell (`scripts/tui`) | 1 | 17 | 2 | 4 | **11** | 0.2% |
| Dotfile (`.gitignore`) | 1 | 9 | 1 | 2 | **6** | 0.1% |
| Man Pages (`roff`: `.1`, `.5`) | 3 | 578 | 0 | 0 | **578** | 10.6% |
| Markdown (`README.md`) | 1 | 47 | 7 | 0 | **40** | 0.7% |
| **Total (All Tracked Text)** | **21** | **6,035** | **481** | **77** | **5,477** | **100.0%** |
| **Code, Build & Tests Only** | **17** | **5,410** | **474** | **77** | **4,859** | **88.7%** |

---

## 4. COCOMO II.2000 & COCOMO 81 Estimates (USD & INR)

### A. Code, Build & Tests Only ($K = 4.859$) *(Recommended Engineering View)*

| Model | $K$ ($\mathrm{KSLOC}$) | Effort $E$ ($\mathrm{PM}$) | Hours (@152 h/PM) | Schedule $T$ ($\mathrm{mo}$) | Team $P$ | Est. Cost (USD) | Est. Cost (INR) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Basic COCOMO 81 — Organic | 4.859 | 12.62 | 1,918.4 | 6.55 | 1.93 | **$142,074** | 1,20,76,325 |
| Basic COCOMO 81 — Semi-Detached | 4.859 | 17.62 | 2,678.5 | 6.82 | 2.58 | **$198,374** | 1,68,61,767 |
| **COCOMO II.2000 — Nominal** | 4.859 | 16.72 | 2,542.1 | 8.99 | 1.86 | **$188,267** | 1,60,02,663 |
| **COCOMO II.2000 — Classical Calibrated** | 4.859 | 6.90 | 1,049.3 | 6.59 | 1.05 | **$77,715** | 66,05,809 |
| **COCOMO II.2000 — AI-Tools Calibrated** | **4.859** | **2.77** | **420.4** | **4.93** | **0.56** | **$31,137** | **26,46,639** |

### B. All Tracked Text Including Man Pages & Docs ($K = 5.477$)

| Model | $K$ ($\mathrm{KSLOC}$) | Effort $E$ ($\mathrm{PM}$) | Hours (@152 h/PM) | Schedule $T$ ($\mathrm{mo}$) | Team $P$ | Est. Cost (USD) | Est. Cost (INR) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Basic COCOMO 81 — Organic | 5.477 | 14.31 | 2,175.3 | 6.87 | 2.08 | **$161,106** | 1,36,94,003 |
| Basic COCOMO 81 — Semi-Detached | 5.477 | 20.15 | 3,062.9 | 7.15 | 2.82 | **$226,840** | 1,92,81,394 |
| **COCOMO II.2000 — Nominal** | 5.477 | 19.08 | 2,899.8 | 9.37 | 2.04 | **$214,760** | 1,82,54,590 |
| **COCOMO II.2000 — Classical Calibrated** | 5.477 | 7.81 | 1,186.4 | 6.84 | 1.14 | **$87,869** | 74,68,837 |
| **COCOMO II.2000 — AI-Tools Calibrated** | **5.477** | **3.10** | **471.8** | **5.10** | **0.61** | **$34,939** | **29,69,786** |

---

## 5. Pro LLM Tool Cost & Laptop Depreciation (USD & INR)

### A. Hardware Depreciation Schedule (3-Year Straight-Line, 0% Salvage)

| Asset | CapEx (USD) | CapEx (INR) | Annual Depr. (USD/yr) | Annual Depr. (INR/yr) | Monthly Depr. (USD/mo) | Monthly Depr. (INR/mo) | Daily Depr. (USD/day) | Daily Depr. (INR/day) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Laptop 1 | **$353** | 30,000 | $118 | 10,000 | $9.80 | 833 | $0.33 | 28 |
| Laptop 2 | **$588** | 50,000 | $196 | 16,667 | $16.34 | 1,389 | $0.54 | 46 |
| **Combined (2 Laptops)** | **$941** | **80,000** | **$314** | **26,667** | **$26.14** | **2,222** | **$0.87** | **74** |

### B. Pro LLM Allocation Across Companion Projects

| Project | Unique Code/Build/Test SLOC | Allocation Share | Allocated LLM (USD) | Allocated LLM (INR) |
| :--- | ---: | ---: | ---: | ---: |
| **`alpine-tui-desktop`** (`v1.3.1`) | **4,859** | **55.8%** | **$197** | **16,734** |
| `alpine-os-ss-ranked` *(`v3.0-iso`, unique)* | 3,852 | 44.2% | $156 | 13,266 |
| **Combined Deduplicated Total** | **8,711** | **100.0%** | **$353** | **30,000** |

### C. Direct Spend vs. COCOMO II.2000 Benchmarks (Code, Build & Tests, $K = 4.859$)

| Cost Scenario | LLM Share (USD / INR) | HW Depr. (USD / INR) | Total Direct (USD) | Total Direct (INR) | vs. Classical ($77,715 / 66,05,809 INR) | vs. AI-Tools ($31,137 / 26,46,639 INR) | Direct Savings (vs. AI-Tools) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **1-Month Actual Sprint** *(55.8% pro-rata HW)* | $197 / 16,734 | $15 / 1,240 | **$211** | 17,974 | **368x** | **147x** | 99.32% |
| **COCOMO II.2000 AI-Tools** *(4.93 mo, full 2 laptops)* | $197 / 16,734 | $129 / 10,959 | **$326** | 27,693 | **239x** | **96x** | 98.95% |
| **COCOMO II.2000 Classical** *(6.59 mo, full 2 laptops)* | $197 / 16,734 | $172 / 14,649 | **$369** | 31,383 | **210x** | **84x** | 98.81% |
| **Full 100% CapEx Upper Bound** *(55.8% of $941 / 80,000 INR)* | $197 / 16,734 | $525 / 44,624 | **$722** | 61,358 | **108x** | **43x** | 97.68% |

---

## 6. Executive Summary

| Key Metric | Code, Build & Tests Only | All Tracked Text |
| :--- | ---: | ---: |
| **Codebase Size** | **4,859 SLOC** (`17` files) | **5,477 SLOC** (`21` files) |
| **COCOMO II.2000 — Nominal** | **16.72 PM** · 8.99 mo · **$188,267** (`1,60,02,663 INR`) | 19.08 PM · 9.37 mo · **$214,760** (`1,82,54,590 INR`) |
| **COCOMO II.2000 — Classical Calibrated** | **6.90 PM** · 6.59 mo · **$77,715** (`66,05,809 INR`) | 7.81 PM · 6.84 mo · **$87,869** (`74,68,837 INR`) |
| **COCOMO II.2000 — AI-Tools Calibrated** | **2.77 PM** · 4.93 mo · **$31,137** (`26,46,639 INR`) | 3.10 PM · 5.10 mo · **$34,939** (`29,69,786 INR`) |
| **1-Month Direct Spend (LLM + Laptop Depr.)** | **$211** (`17,974 INR`) | **$211** (`17,974 INR`) |
| **Leverage ($R$, 1-Mo vs. AI-Tools / Classical)** | **147x** / **368x** | **165x** / **415x** |

<!-- BEGIN_BRAIN_DATA_ADDENDUM -->

---

## Antigravity Brain Data & AI Session Telemetry (`COCOMO II.2000 AI-Tools Calibrated Addendum`)

> Measured from `/home/userland/.gemini/antigravity-cli/brain` across **19** attributed AI session(s) and enriched via `gh` for `Mr-Kumar-Abhishek/alpine-tui-desktop`.

| Metric | Value |
| :--- | ---: |
| **GitHub Repository (`gh`)** | [`Mr-Kumar-Abhishek/alpine-tui-desktop`](https://github.com/Mr-Kumar-Abhishek/alpine-tui-desktop) (Public, `172 KB` on GitHub) |
| **Primary Language (`gh`)** | `C` |
| **Attributed AI Sessions** | **19** |
| **Deduplicated Brain Data** | **5.21 MB** (`5,333.4 KB`) |
| **Raw Brain On-Disk Footprint** | 11.73 MB (`12,007.6 KB`) |
| **Estimated AI Tokens (`chars / 4`)** | **489,668** tokens |
| **Recorded Tool Calls** | 0 |
| **Brain Density (`KB / Code SLOC`)** | `1.10 KB/SLOC` (`101.1 tokens/SLOC`) |
| **Brain-to-GitHub Repo Size Ratio** | `31.01x` |
| **COCOMO II.2000 AI-Tools Calibrated Cost** | **$31,032** (`26,37,729 INR`, `2.76 PM`) |
| **Brain-Weighted Pro LLM Allocation (6.12% share)** | **$22** (`1,837 INR`) |

### Brain Data Category Breakdown (Deduplicated)

| Brain Category | Size (KB) | Size (MB) | Share |
| :--- | ---: | ---: | ---: |
| Transcripts (`transcript_full.jsonl`) | 3,100.2 KB | 3.03 MB | 58.1% |
| Steps, Tasks & Messages | 967.5 KB | 0.94 MB | 18.1% |
| Scratch Scripts (`scratch/`) | 834.9 KB | 0.82 MB | 15.7% |
| Artifacts & Media (`.md`, `.png`, `.jpg`) | 430.8 KB | 0.42 MB | 8.1% |

<!-- END_BRAIN_DATA_ADDENDUM -->
