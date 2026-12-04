# COCOMO Engineering Report — `alpine-tui-desktop`

Estimated software development effort, schedule, team size, and cost for **`alpine-tui-desktop` (`os-desktop`)** — a native C11 `ncursesw`/`panelw` full-OS terminal desktop environment for Alpine Linux.

---

## Methodology

- **Basic COCOMO 81 (Organic):** $\text{Effort} = 2.4 \times \text{KSLOC}^{1.05}$, $\text{Schedule} = 2.5 \times \text{Effort}^{0.38}$
- **Basic COCOMO 81 (Semi-Detached):** $\text{Effort} = 3.0 \times \text{KSLOC}^{1.12}$, $\text{Schedule} = 2.5 \times \text{Effort}^{0.35}$ *(best fit for native C11 / POSIX PTY / `ncursesw` systems programming)*
- **COCOMO II (Post-Architecture Nominal):** $\text{Effort} = 2.94 \times \text{KSLOC}^{1.0997}$, $\text{Schedule} = 3.67 \times \text{Effort}^{0.3179}$
- **Cost Baseline (`scc` / `sloccount` standard):** $\$56{,}286/\text{yr} \times 2.4\text{ overhead} = \$135{,}086/\text{yr}$ ($\$11{,}257/\text{person-month}$)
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

## Summary

Under **Basic COCOMO 81 Semi-Detached**, the `4.067 KSLOC` native C11 codebase represents an estimated **14.44 person-months (~6.4 months with ~2–3 systems engineers, ~$163k)** — or **16.61 person-months (~$187k)** when including the accompanying `man-db` manual pages (`os-desktop(1)`, `desktop-tui(1)`, `os-desktop.conf(5)`) and documentation.
