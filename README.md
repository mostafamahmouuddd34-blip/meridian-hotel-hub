# Sobih Operation — hotel operations system for event accommodation

A Windows desktop app (C++17, Qt 6 Widgets, PostgreSQL) for an event-accommodation company that sources and books hotels through **GTBeds B2B**. Staff record what they find and book in GTBeds, quote clients, and track the money here.

## Workflow
1. **Manager** sends an event to Operations (Manager only).
2. **Operations** searches GTBeds B2B, adds hotel options with net prices (by hand or by importing a GTBeds CSV export), attaches files, and submits them to Sales.
3. **Sales** builds a quotation (hotels, rooms, markup), marks it sent, and confirms the deal. That sends it to the Manager (invoice) and Operations (to book).
4. **Operations** books in GTBeds and records the references, or marks a hotel "not available" so Sales can offer an alternative. If a booking costs more than the quote, the app raises an alert.
5. **Manager** tracks client invoices, GTBeds payables, payments both ways, profit per event, team performance, and staff access.

## Roles (enforced by PostgreSQL itself and by the app)
| | Operations | Sales | Manager |
|---|---|---|---|
| Send events | No | No | Yes |
| Operations pages, hotel options, GTBeds bookings | Yes | No | Yes |
| Sales pages, quotations, confirm deals | No | Yes | Yes |
| Finance, Team performance, Access and roles | No | No | Yes |

Operations never sees selling prices, markup or profit. Sales sees net rates only for submitted options, and never sees GTBeds booking costs or payments.

---

## Run it on this PC (step by step)

Everything is already installed on drive D: (Qt 6.10.3, MinGW, CMake, Ninja, Qt Creator, PostgreSQL 18).

**1. Start the database** (after every restart of the PC)
Open PowerShell in this folder and type:
```powershell
powershell -ExecutionPolicy Bypass -File scripts\start-db.ps1
```

**2. (First time only, or to reset to sample data) create the database**
```powershell
powershell -ExecutionPolicy Bypass -File scripts\setup-db.ps1
```
This creates the sample staff. Their passwords are written to `database\dev-credentials.local.ini`. Open that file in Notepad to see them. It is never uploaded to GitHub.

**3. Open the app**
Double-click the **Sobih Operation** icon on the desktop (it opens the newest version in `D:\Apps\SobihOperation`)
Sign in with a name from the table below and its password from the ini file.

| Sign-in name | Person | Role |
|---|---|---|
| ahmed | Ahmed Mostafa | Manager |
| nour, karim | Nour Adel, Karim Fathy | Operations |
| salma, youssef, mariam | Salma Hassan, Youssef Samir, Mariam Ali | Sales |

To use a database on another computer, press **Ctrl+Shift+S** on the sign-in window to show the server settings.

On the sign-in window, **Create a new account** and **Forgot password?** both need a Manager to approve with their own sign-in name and password. The Manager can also reset any password on **Access and roles**.

## For developers

```powershell
cmake --preset mingw-debug
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```
(Run them with `D:\Qt\Tools\CMake_64\bin`, `D:\Qt\Tools\Ninja`, `D:\Qt\Tools\mingw1310_64\bin` and `D:\Qt\6.10.3\mingw_64\bin` on PATH. Or open `CMakeLists.txt` in Qt Creator and pick the *mingw-debug* preset.)

- **Tests**
  - `unit_tests` covers pricing, permissions, scoring, GTBeds CSV import, validation, and role checks in services.
  - `db_security_tests` signs in to `meridian_test` as each role, checks that PostgreSQL blocks forbidden reads and writes, and runs the whole workflow end to end.
  - `ui_smoke_tests` opens every page as every role and saves screenshots to `D:\Builds\MeridianHub\debug\screenshots`.
- **Packaging**: `scripts\package.ps1` builds the Release version and runs `windeployqt`. It also copies `libpq` and its DLLs, and produces a folder plus a zip in `D:\Builds\MeridianHub\package`.

### Layout
```
src/domain       entities, permission matrix, pricing, scoring, repository interfaces (no SQL, no UI)
src/application  session + services: every permission check, to-do lists, GTBeds CSV import
src/data         PostgreSQL repositories (reads app.* tables, writes via SECURITY DEFINER functions)
src/ui           Qt Widgets: theme (QSS + Schibsted Grotesk), table models, sign-in, main window, pages
database         schema.sql (roles, RLS, GRANTs, functions), seed.sql (sample data)
scripts          setup-db, start-db, package
tests            unit, database security, UI smoke tests
```

### Database security
Each employee has their own PostgreSQL login in one group role: `ops_team`, `sales_team` or `manager_team`.
- Staff can only read tables, and Row Level Security limits what each team sees.
- All changes go through `app.*` SECURITY DEFINER functions. Each one checks the caller's team and writes to `activity_log`.

## Other folders
- `Design screens/`: the approved design screens.
- `Working app/`: an older browser prototype, kept for reference only.

Sample data only. Companies, hotels, people and GTBeds references are fictional.

## Using Sobih Operation on other office computers
The database runs on the main computer (this one); the other computers connect to it over the office network.
1. On the main computer run `scripts\package.ps1`. It also makes `D:\Builds\MeridianHub\package\Sobih-Operation-for-office-computers.zip` (and a copy on the desktop), whose `server.ini` names this computer by its network name (with its network address as a backup).
2. Copy that zip to the other computer, right-click it, choose **Extract All**, and pick a folder such as `C:\SobihOperation`.
3. In the extracted folder double-click **Add desktop icon.cmd**, then open Sobih Operation from the desktop icon and sign in.
The main computer must be switched on, with the database running, while others work. Office computers find it by its network name; if that fails they try the saved address. To point them elsewhere, edit `host=` in `server.ini` (or press Ctrl+Shift+S on the sign-in screen).
Network access is limited to the 192.168.1.x office network (PostgreSQL `pg_hba.conf` and the Windows Firewall rule "Meridian database (office network)"); the `postgres` admin account cannot sign in from the network.
The database runs as the Windows service **MeridianPostgreSQL** (starts automatically with Windows, restarts itself if it stops).
