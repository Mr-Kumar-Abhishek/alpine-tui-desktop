# COCOMO II.2000 & COCOMO 81 Engineering Report — `alpine-tui-desktop`

## 1. Project Overview & Scope

| Attribute | Value |
| :--- | :--- |
| **Project** | `alpine-tui-desktop` (`os-desktop` **v1.3.2** + `tui`) |
| **Description** | Native C11 `ncursesw`/`panelw` full-OS terminal desktop environment for Alpine Linux with 9 workspaces (including `9:Help` 12-topic interactive user guide), Return-to-TUI-from-Bash (`Ctrl+B`, `SIGUSR1`, `exit`/`Ctrl+D`, `--resume`), 6 PTY color schemes, 16/256/TrueColor SGR, UTF-8 block rendering (`chafa`/`timg`/`mpv`), & Python PTY TDD |
| **Repository** | https://github.com/Mr-Kumar-Abhishek/alpine-tui-desktop |
| **Latest Release** | [`v1.3.2`](https://github.com/Mr-Kumar-Abhishek/alpine-tui-desktop/releases/tag/v1.3.2) |
| **Author** | Abhishek Kumar (`mr.kumar.abhishek@outlook.in`) |
| **Excluded From SLOC** | `.git/` metadata, `__pycache__/`, `*.pyc`, compiled artifacts (`*.o`, `os-desktop`), `COCOMO_REPORT.md` |
| **Currency** | **USD only** ($11,257.20 per Person-Month) |

---

## 2. Methodology & LaTeX/MathJax Formulas

### A. Model Equations (Boehm et al., 1981 & COCOMO II.2000 Post-Architecture)

| Model | Effort $E$ (Person-Months) | Schedule $T$ (Months) | Avg. Team Size $P$ | Best Fit |
| :--- | :--- | :--- | :--- | :--- |
| **Basic COCOMO 81 (Organic)** | $E = 2.4 \cdot K^{1.05}$ | $T = 2.5 \cdot E^{0.38}$ | $P = E / T$ | Small cohesive teams |
| **Basic COCOMO 81 (Semi-Detached)** | $E = 3.0 \cdot K^{1.12}$ | $T = 2.5 \cdot E^{0.35}$ | $P = E / T$ | C11 / POSIX PTY / `ncursesw` systems |
| **COCOMO II.2000 — Nominal** | $E = 2.94 \cdot K^{1.0997}$ | $T = 3.67 \cdot E^{0.31794}$ | $P = E / T$ | Post-Architecture uncalibrated baseline |
| **COCOMO II.2000 — Classical Calibrated** | $E = 2.94 \cdot K^{1.0256} \cdot 0.464095$ | $T = 3.67 \cdot E^{0.30312}$ | $P = E / T$ | Experienced systems/C11 engineer |

### B. COCOMO II.2000 Calibration Drivers

| Calibration Tier | Scale Factors ($SF_j$) | $\sum SF_j$ | $E_{\text{exp}}$ | Effort Multipliers ($EM_i \neq 1.0$) | $\mathrm{EAF}$ |
| :--- | :--- | ---: | ---: | :--- | ---: |
| **Nominal** | All Nominal | 18.97 | 1.0997 | All `1.00` | `1.000000` |
| **Classical Calibrated** | `PREC=H (2.48)`, `FLEX=H (2.03)`, `RESL=H (2.83)`, `TEAM=VH (1.10)`, `PMAT=H (3.12)` | 11.56 | 1.0256 | `ACAP=0.85`, `PCAP=0.88`, `APEX=0.88`, `PLEX=0.91`, `LTEX=0.91`, `TOOL=0.90`, `SITE=0.86`, `RELY=1.10` | `0.464095` |

### C. Cost & Schedule Equations

```math
\begin{aligned}
K &= \frac{\mathrm{SLOC}}{1000}, \qquad E_{\mathrm{exp}} = 0.91 + 0.01 \sum_{j=1}^{5} SF_j, \qquad F_{\mathrm{sched}} = 0.28 + 0.2\,(E_{\mathrm{exp}} - 0.91) \\[6pt]
C_{\mathrm{COCOMO,USD}} &= E \times \$11{,}257.20\ \mathrm{USD}, \qquad \mathrm{Hours} = E \times 152
\end{aligned}
```

---

## 3. Source Lines of Code (SLOC) Breakdown (`v1.3.2`)

| Language / Category | Files | Total Lines | Blank | Comments | SLOC | Share of All SLOC |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| C / Header (`.c`, `.h`) | 14 | 5,653 | 475 | 70 | **5,108** | 83.9% |
| Python PTY TDD (`tests/test_tui_return.py`) | 1 | 302 | 27 | 1 | **274** | 4.5% |
| Makefile | 1 | 53 | 9 | 0 | **44** | 0.7% |
| Shell (`scripts/tui`) | 1 | 17 | 2 | 5 | **10** | 0.2% |
| Dotfile (`.gitignore`) | 1 | 11 | 1 | 2 | **8** | 0.1% |
| Man Pages (`roff`: `.1`, `.5`) | 3 | 602 | 0 | 0 | **602** | 9.9% |
| Markdown (`README.md`) | 1 | 49 | 7 | 0 | **42** | 0.7% |
| **Total (All Tracked Text)** | **22** | **6,687** | **521** | **78** | **6,088** | **100.0%** |
| **Code, Build & Tests Only** | **18** | **6,036** | **514** | **78** | **5,444** | **89.4%** |

---

## 4. COCOMO II.2000 & COCOMO 81 Estimates (USD)

### A. Code, Build & Tests Only ($K = 5.444$) *(Recommended Engineering View)*

| Model | $K$ ($\mathrm{KSLOC}$) | Effort $E$ ($\mathrm{PM}$) | Hours (@152 h/PM) | Schedule $T$ ($\mathrm{mo}$) | Team $P$ | Est. Cost (USD) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| Basic COCOMO 81 — Organic | 5.444 | 14.22 | 2,161.6 | 6.86 | 2.07 | **$160,087** |
| Basic COCOMO 81 — Semi-Detached | 5.444 | 20.01 | 3,042.2 | 7.14 | 2.81 | **$225,310** |
| **COCOMO II.2000 — Nominal** | 5.444 | 18.95 | 2,880.6 | 9.35 | 2.03 | **$213,337** |
| **COCOMO II.2000 — Classical Calibrated** | **5.444** | **7.76** | **1,179.1** | **6.83** | **1.14** | **$87,326** |

### B. All Tracked Text Including Man Pages & Docs ($K = 6.088$)

| Model | $K$ ($\mathrm{KSLOC}$) | Effort $E$ ($\mathrm{PM}$) | Hours (@152 h/PM) | Schedule $T$ ($\mathrm{mo}$) | Team $P$ | Est. Cost (USD) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| Basic COCOMO 81 — Organic | 6.088 | 15.99 | 2,430.8 | 7.17 | 2.23 | **$180,028** |
| Basic COCOMO 81 — Semi-Detached | 6.088 | 22.68 | 3,448.1 | 7.45 | 3.04 | **$255,366** |
| **COCOMO II.2000 — Nominal** | 6.088 | 21.43 | 3,257.4 | 9.72 | 2.20 | **$241,248** |
| **COCOMO II.2000 — Classical Calibrated** | **6.088** | **8.70** | **1,322.4** | **7.07** | **1.23** | **$97,936** |

---

## 5. Sanitization & Test Verification (`v1.3.2`)

| Check | Scope | Result |
| :--- | :--- | :--- |
| **`gitleaks detect --no-git`** | Full repository (`274.33 KB` scanned) | **0 leaks found** |
| **Git Tree Sanitization** | `git ls-files` against `is_forbidden_path()` | **0 forbidden paths** (`__pycache__/` & `*.pyc` untracked) |
| **Real-PTY TDD Suite** | `python3 -m unittest tests/test_tui_return.py -v` | **14 / 14 passed** |

---

## 6. Executive Summary

| Key Metric | Code, Build & Tests Only | All Tracked Text |
| :--- | ---: | ---: |
| **Codebase Size** | **5,444 SLOC** (`18` files) | **6,088 SLOC** (`22` files) |
| **COCOMO II.2000 — Nominal** | **18.95 PM** · 9.35 mo · **$213,337** | **21.43 PM** · 9.72 mo · **$241,248** |
| **COCOMO II.2000 — Classical Calibrated** | **7.76 PM** · 6.83 mo · **$87,326** | **8.70 PM** · 7.07 mo · **$97,936** |
