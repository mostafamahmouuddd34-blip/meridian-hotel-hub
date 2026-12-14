# Meridian Hotel Operations Hub — project brief for Claude Code

The owner is not a developer: explain steps simply, one at a time, and say exactly what to click or type on Windows.

## What we are building
A **standalone Windows desktop application** (not a website) for an international company that provides hotel accommodation to event organisers, exhibition companies, conference organisers and summit agencies.

The company does NOT book hotels inside this app. All hotel searches, availability, prices and real reservations happen in **GTBeds B2B**. This app is the internal system where staff record what they find and do in GTBeds, quote clients, and track money.

## Required stack
- Language: **C++ (C++17 or later)**
- Framework: **Qt 6** — UI with **Qt Widgets** (QML optional later)
- Database: **PostgreSQL** (via Qt's QPSQL driver; needs libpq.dll on Windows)
- Build: **CMake**, opened in Qt Creator
- Architecture: **Clean Architecture / MVC**
  - `domain/` entities + repository interfaces, no Qt SQL or UI
  - `application/` use cases / services, where every permission check happens
  - `data/` PostgreSQL repositories implementing the domain interfaces
  - `ui/` Qt Widgets views; table data via `QAbstractTableModel` models; views call services, never SQL
- Deploy with `windeployqt`; later an installer (e.g. Qt Installer Framework or Inno Setup)

## Workflow (the core of the app)
1. **Manager sends an event to Operations**: client, event name, city, venue, check-in/out, rooms needed, room type, star rating, budget per night, max distance to venue, date options are needed, notes. ONLY the Manager can do this.
2. **Operations** receives the event in their **to-do list**, searches GTBeds B2B, and adds **hotel options** for it: hotel, stars, distance, room type, board (RO/BB/HB/FB), **net rate per night**, rooms available, rate valid until, GTBeds reference, cancellation policy. They can also attach GTBeds export files (PDF/Excel/screenshot). Then they **submit the options to Sales**.
3. **Sales** sees the event in their **to-do list** with every option Operations submitted. They build a **quotation**: pick hotels, rooms per hotel, markup % per line → client rate. They mark it sent, and when the client accepts they **confirm the deal**, which sends it to **both the Manager and Operations**.
4. **Operations** books the confirmed hotels in GTBeds and records: GTBeds booking reference, hotel confirmation number, net rate actually booked (alert if above the quoted net), rooms, free-cancellation deadline, date GTBeds must be paid, guest names. Or marks it "not available in GTBeds" so Sales can offer an alternative.
5. **Manager** tracks finance: what clients owe (invoices from accepted quotes, payment due X days before arrival), what is owed to GTBeds, payments recorded both ways, profit and margin per event, and alerts when a booking cost more than quoted.

## Roles and permissions (must be enforced in the database AND the application layer)
| | Operations | Sales | Manager |
|---|---|---|---|
| Send events to Operations | No | No | **Yes (Manager only)** |
| Operations dashboard / to-do | Yes | No | Yes |
| Add + submit hotel options | Yes | No | Yes |
| Record GTBeds bookings | Yes | No | Yes |
| Sales dashboard / to-do | No | Yes | Yes |
| Quotations, confirm deals | No | Yes | Yes |
| Finance, payments, profit | No | No | Yes |
| Team performance | No | No | Yes |
| Access and roles (staff, role changes) | No | No | Yes |

Data rules: Operations never sees selling prices, markup or profit. Sales sees net rates only of submitted options, never GTBeds booking costs or payments. Sales only sees an event after Operations submits its options.
Suggested enforcement: one PostgreSQL login per employee, granted one of three group roles (`ops_team`, `sales_team`, `manager_team`); Row Level Security + GRANTs on tables; multi-step actions (e.g. submit options, confirm deal) as SECURITY DEFINER functions that check the caller's group. The app's login dialog signs in with that employee's PostgreSQL credentials.

## Team performance (Manager)
Staff: 2 Operations, 3 Sales (sample names: Nour Adel, Karim Fathy / Salma Hassan, Youssef Samir, Mariam Ali; Manager: Ahmed Mostafa). Per person: today's activity timeline, completed tasks, pending tasks (overdue in red), key numbers (Ops: options submitted, bookings recorded, avg time to submit, % on time; Sales: quotes sent, deals confirmed, win rate, value won), 7-day completed-tasks chart, and a score out of 100. Needs an `activity_log` table written by every action.

## Data model (starting point)
`clients`, `events` (status: sent → options_submitted → quoted → deal_confirmed → booked / cancelled), `hotel_options`, `quotations` + `quotation_lines` (rooms, markup %, client rate), `bookings` (to_book / confirmed / failed / cancelled), `payments` (from_client / to_gtbeds), `activity_log`, staff/roles.

## Design
The approved screens are in `Design screens/` (Claude Design files; the live canvas is https://claude.ai/artifact/2muPTLJTyMR4tvUFj91W97). Match them in Qt Widgets via a Qt Style Sheet:
- Colours: sidebar night blue `#0F2236`, panel `#1C3350`, page ground `#EEF2F6`, lines `#D9E0E8`, muted text `#4A5A6E`, brass accent for GTBeds data `#9C6F12` / `#D9B45A`, coral for urgent only `#D6453D`, green `#0F7B55`, red text `#B3261E`.
- Font: Schibsted Grotesk (bundle the .ttf), numbers tabular.
- Layout: left sidebar showing ONLY the signed-in role's pages (Manager sees all, grouped Manager / Operations / Sales), "Signed in as" box with Sign out, content pages with to-do lists, tables and forms.
Screens: Sign in, No access, Manager: Send event, Finance, Team performance, Access and roles; Operations dashboard (to-do + hotel options by event + submit), Add hotel options from GTBeds (upload + editable table), Record GTBeds booking; Sales dashboard (to-do + events with options), Quotation builder (event picker, include/rooms/markup per hotel, live totals, client-facing proposal), Confirm deal (send to Manager and Operations).

## Build order (milestones)
1. Project skeleton (CMake, layers, theme), PostgreSQL schema + roles + security, Sign in, role-based sidebar, No access.
2. Manager: send event. Operations: to-do, add/edit/remove options, submit to Sales. Sales: to-do with submitted options.
3. Quotation builder, mark sent, confirm deal → Manager + Operations.
4. Record GTBeds booking / not available; cost-above-quote alerts.
5. Finance: receivables, GTBeds payables, payments, profit by event.
6. Team performance and Access and roles (create staff, change role).
7. Windows packaging with windeployqt + installer.

## Files already here
- `Working app/Hotel Operations Hub.html` — an older browser prototype (earlier flow), for reference only.
- `Design screens/` — the latest approved design.
- `README.md` — overview.
