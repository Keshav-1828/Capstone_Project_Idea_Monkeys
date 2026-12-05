# Disaster Relief Resource Distribution System

> **Capstone Project Using C** — An offline C11 console application for managing disaster relief camps, affected families, volunteers, resource stock, and validated supply dispatches.

---

## 1. Team Details

| Field | Details |
| :--- | :--- |
| **Team Name** | Idea Monkey |
| **Batch No.** | 16 |
| **Team Members** | Keshav Mittal, Avinash Singh |

---

## 2. Problem Statement

During disaster relief operations, camp coordinators and stock operators need an accurate, reliable way to track which families are waiting for supplies, what quantities remain in stock, and how much has already been distributed. Without linked validation, operators risk over-issuing limited stock, losing track of partial deliveries, or corrupting saved records during power/session interruptions.

This C11 console system solves the problem offline by linking camps, families, volunteers, resource inventories, family requirements, and a transaction ledger in a single menu-driven terminal program.

---

## 3. Objectives & Features

### Objectives
- Maintain a structured, validated registry of relief camps, affected families, and assigned volunteers.
- Prevent stock over-allocation and over-delivery by validating every dispatch against both available stock and remaining family need.
- Support partial deliveries so unfulfilled requirements remain open until restocked.
- Persist all records safely across sessions using atomic file writes and referential integrity checks.

### Key Features
1. **Camp, Family & Volunteer Management:** Create camps with location and contact info, register affected families (with automatic per-camp family counts), and assign volunteers to valid camps.
2. **Resource Stock Management:** Register resources with unique codes, categories (`Food`, `Water`, `Medical`, `Shelter`, `Clothing`, `Other`), and units. Entering an existing code restocks that item with overflow protection.
3. **Requirement Logging & Validated Dispatch:** Log family requests by ID, validate every delivery against both stock and pending balance, keep partial requests open, and record each successful dispatch in a transaction ledger.
4. **Pending List, Camp Reports & Shortage Dashboard:** View all pending requests, export camp or all-camp summary reports to `relief_report.txt`, and rank camps by open requirements alongside per-resource shortfalls.
5. **Atomic 6-File Persistence:** Saves and loads `camps.txt`, `families.txt`, `volunteers.txt`, `resources.txt`, `distribution.txt`, and `transactions.txt` using `.tmp` staging, `.bak` backups, a `.relief-save.lock` lockfile, and full cross-reference validation on load.

---

## 4. Algorithm & Flowchart

### Program Algorithm
1. **Load Saved Snapshot:** At startup, load all six data files if present. Start empty if none exist; if the saved set is incomplete or invalid, stop without overwriting existing files.
2. **Register Entities & Stock:** Register camps, affected families, and volunteers. Add new resources or restock existing resource codes. Record family requirements referencing valid families and resources.
3. **Select Requirement:** For a delivery, look up the requirement by ID, validate its camp/family/resource references, and compute `pending = requestedQuantity - distributedQuantity`.
4. **Validate & Dispatch:** Read the delivery quantity and verify it is positive and within both `pending` and `availableQuantity`. Reserve ledger memory (`Transaction`) before deducting stock, updating `distributedQuantity`, and incrementing the static dispatch counter.
5. **Review, Export & Save:** Inspect stock, pending requests, camp reports (`relief_report.txt`), or the shortage dashboard. Save and export via Option 10, or save and exit via Option 11.

### Dispatch Flowchart

```mermaid
flowchart TD
    A([Start dispatch]) --> B[/Read the requirement ID/]
    B --> C{Valid requirement\nwith pending need?}
    C -- No --> D[/Reject dispatch;\nleave stock unchanged/]
    C -- Yes --> E[/Read quantity; check pending and stock/]
    E --> F{Positive quantity within\nboth limits?}
    F -- No --> D
    F -- Yes --> G[Reserve ledger space. On success:\ndeduct stock, update delivered quantity,\nappend transaction and report balance.]
    D --> H([Return to menu])
    G --> H
```

> If ledger memory cannot be reserved, the dispatch is aborted without deducting stock.

---

## 5. C Programming Concepts Used

- **Structures (`struct`) & Enumerations (`enum`):** Models `Camp`, `Family`, `Volunteer`, `Resource`, `Distribution`, `Transaction`, `State`, and `Category`.
- **Pointers & Dynamic Memory Allocation:** Uses `realloc` via `appendItem()` to grow dynamic arrays safely with overflow checks and clean `freeState()` teardown.
- **Modular Multi-File Architecture:** Shared declarations in `relief.h` implemented across `main.c`, `camp.c`, `resources.c`, `distribution.c`, `reports.c`, `dashboard.c`, and `file_handler.c`.
- **Safe String & Input Handling:** Bounded `fgets` input parsing (`readLine`, `readInt`, `readUInt`) using `strtoimax` / `strtoumax` instead of unsafe `scanf` calls.
- **Unsigned Quantities & Overflow Guards:** Prevents integer underflow/overflow on stock and demand totals (`UINT_MAX`, `UINTMAX_MAX`).
- **Static Counter:** Tracks total dispatch operations across the session (`static size_t distributionCounter`), rebased from the loaded transaction ledger.
- **Text-File Handling & Atomic Saves:** Tab-separated serialization with escape sequences, staging `.tmp` files, `.bak` rollback, and `.relief-save.lock`.
- **Sorting (`qsort`):** Ranks camps by open requirements (with lower camp ID breaking ties).

---

## 6. Instructions to Compile and Execute

Requires GCC (C11 standard). Run from the repository root in a clean working directory.

### Windows (PowerShell)
```powershell
gcc -std=c11 -Wall -Wextra -Wpedantic Capstone_project_Final\main.c Capstone_project_Final\camp.c Capstone_project_Final\resources.c Capstone_project_Final\distribution.c Capstone_project_Final\reports.c Capstone_project_Final\dashboard.c Capstone_project_Final\file_handler.c -o relief.exe
.\relief.exe
```

### Linux / macOS
```sh
gcc -std=c11 -Wall -Wextra -Wpedantic Capstone_project_Final/main.c Capstone_project_Final/camp.c Capstone_project_Final/resources.c Capstone_project_Final/distribution.c Capstone_project_Final/reports.c Capstone_project_Final/dashboard.c Capstone_project_Final/file_handler.c -o relief
./relief
```

### Using `make`
```sh
make
```

### Reproducing the Two-Run Demo
```sh
# Linux / macOS
./relief < demo/01_setup_and_partial.txt
./relief < demo/02_reload_and_fulfill.txt
```
```cmd
:: Windows Command Prompt
relief.exe < demo\01_setup_and_partial.txt
relief.exe < demo\02_reload_and_fulfill.txt
```

---

## 7. Sample Test Cases (Expected vs. Actual)

Verified with strict GCC C11 compilation (`-std=c11 -Wall -Wextra -Wpedantic`), undefined-behavior sanitizer builds, and scripted console runs:

| Test Case | Expected Output | Actual Output | Result |
| :--- | :--- | :--- | :--- |
| **Partial delivery and shortage** | Stock 10 L, request 15 L, send 6 L: stock 4 L, pending 9 L, shortage 5 L. | Stock 4 L; pending 9 L; shortage 5 L. One delivery saved. | **Pass** |
| **Over-distribution** | Reject 11 L when stock is 10 L; leave records unchanged. | Rejected. Subsequent valid dispatch still saw 10 L available. | **Pass** |
| **Invalid input** | Reject negative quantities and a nonnumeric requirement ID. | No invalid dispatch logged. A later valid 3 L delivery succeeded. | **Pass** |
| **Restock and fulfill** | After first session, restock 5 L; send 9 L to finish; reject repeat. | Balance reached zero, dispatch numbered #2, and repeat rejected. | **Pass** |
| **Camp report and reload** | Report reflects the family's need; keep volunteers and delivery history. | Family report showed 6 L sent and 9 L pending. Volunteer saved; next session retained delivery history. | **Pass** |
| **Incomplete or old files** | Refuse startup; do not overwrite the files. | Legacy files stayed byte-for-byte unchanged; missing file was not recreated. | **Pass** |

---

## 8. Demo & Screenshots

Live terminal execution of `./relief` demonstrating camp registration, resource management, input validation, volunteer assignment, shortage dashboard ranking, stock display, report export, and safe exit:

1. **Launch & Add Camp (Option 1 → 1)**  
   ![Launch and Add Camp](screenshots/01_launch_and_add_camp.jpg)

2. **Add Resource to Stock (Option 2)**  
   ![Add Resource](screenshots/02_add_resource.png)

3. **Camp Lookup Validation & Relief Dashboard Summary (Options 7 & 9)**  
   ![Camp Validation and Dashboard](screenshots/03_camp_validation_and_dashboard.png)

4. **Dashboard Camp Ranking & Register Volunteer (Options 9 & 8)**  
   ![Dashboard Ranking and Add Volunteer](screenshots/04_dashboard_ranking_and_add_volunteer.png)

5. **Updated Dashboard with Registered Volunteer (Option 9)**  
   ![Updated Dashboard](screenshots/05_updated_dashboard.jpg)

6. **Display Current Resource Stock & Full Dashboard (Options 5 & 9)**  
   ![Display Stock and Dashboard](screenshots/06_display_stock_and_dashboard.jpg)

7. **Save All 6 Record Files & Export Summary Report (Option 10 → 1)**  
   ![Save and Export Report](screenshots/07_save_and_export_report.jpg)

8. **Save & Clean Exit (Option 11)**  
   ![Save and Exit](screenshots/08_save_and_exit.png)

---

## 9. Repository Contents

- [`Idea_Monkey.pdf`](Idea_Monkey.pdf) — Complete working C11 modules compiled into a single PDF document.
- [`Idea_Monkey.pptx`](Idea_Monkey.pptx) — Project presentation covering problem statement, solution, logic, implementation, sample outputs, and conclusion.
- [`Capstone_project_Final/`](Capstone_project_Final/) — Modular C11 source files (`relief.h`, `main.c`, `camp.c`, `resources.c`, `distribution.c`, `reports.c`, `dashboard.c`, `file_handler.c`) and full demo PDF.
- [`demo/`](demo/) — Scripted test inputs (`01_setup_and_partial.txt`, `02_reload_and_fulfill.txt`).
- [`docs/`](docs/) — Supporting project documentation (`Idea_Monkey_Disaster_Relief_Final(1).pdf`).
- [`screenshots/`](screenshots/) — Terminal execution screenshots of the running program.
- [`Makefile`](Makefile) & [`LICENSE`](LICENSE) — Build automation and MIT License.
