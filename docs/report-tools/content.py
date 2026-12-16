# Shared text for the project report (PDF) and the presentation (PPTX).
# Everything here describes what the code in src/ actually does.

APP = "Sobih Operation"
TAGLINE = "Hotel operations desk for event accommodation"
VERSION = "1.0.0"

INTRO = [
    "Sobih Operation is a standalone Windows desktop application for a company that provides hotel "
    "accommodation to event organisers, exhibition companies, conference organisers and summit agencies.",
    "The company does not book hotels inside this application. Hotel searches, availability, prices and real "
    "reservations happen in the GTBeds B2B platform. Sobih Operation is the internal system where staff record "
    "what they find and do in GTBeds, quote their clients, and keep track of the money.",
    "Three teams use the same application, each with its own pages: the Manager, who sends new events and "
    "controls finance and staff; Operations, who source and book hotels in GTBeds; and Sales, who quote the "
    "client and confirm the deal. Every person signs in with a personal account, and their role decides what "
    "they can see and do.",
]

PROBLEM = [
    "Before this system, event requests, hotel options, quotes and bookings were passed around in emails and "
    "spreadsheets. It was hard to know who had to act next, whether a hotel had really been booked, whether a "
    "booking cost more than what was quoted, and how much profit each event made.",
]

OBJECTIVES = [
    "Give each team a clear to-do list, so every event moves from one team to the next without being forgotten.",
    "Keep one shared record of every event, hotel option, quotation, booking and payment.",
    "Protect sensitive data: Operations never sees selling prices or profit, and Sales never sees what was "
    "actually paid to GTBeds.",
    "Calculate client rates, totals, profit and margin automatically from net rates and markup.",
    "Warn when a hotel was booked above the quoted net rate, and when payments are overdue.",
    "Show the Manager how each staff member is performing.",
    "Run on several office computers with the same shared data.",
]

FEATURES = [
    ("Role-based sign-in", "Personal accounts in three roles (Manager, Operations, Sales). The sidebar shows only the pages that role may open."),
    ("Event hand-off", "The Manager sends an event to Operations with dates, rooms, budget, star rating and distance limits."),
    ("To-do lists", "Operations and Sales each get an automatic to-do list, with urgent items marked and sorted first."),
    ("Hotel options from GTBeds", "Operations types in each hotel found in GTBeds, edits drafts, then submits them to Sales."),
    ("Quotation builder", "Sales picks hotels, sets rooms and markup per hotel, and sees live totals, profit and margin."),
    ("Client proposal", "A client-facing proposal without net rates or markup, which can be copied or saved as PDF."),
    ("Deal confirmation", "When the client accepts, the deal goes to the Manager (invoice) and Operations (booking) at once."),
    ("Per-hotel dates", "Each hotel in a deal can have its own rooms and check-in / check-out dates within the event."),
    ("GTBeds booking record", "Operations records references, booked net rate, deadlines and guest names, or marks a hotel not available."),
    ("Cost alerts", "If a hotel is booked above the quoted net rate, alerts appear for Operations and the Manager."),
    ("Finance", "Receivables, GTBeds payables, payments in and out, and profit and margin per event."),
    ("Team performance", "Activity timeline, pending and overdue tasks, key numbers, a 7-day chart and a score out of 100."),
    ("Access and roles", "The Manager adds staff, changes roles, switches access off, resets passwords and deletes accounts."),
    ("Security in two layers", "Every permission is checked in the application and again inside PostgreSQL."),
    ("Office network", "One computer holds the database; other office computers connect to it over the local network."),
]

ROLES_TABLE = [
    ["Capability", "Operations", "Sales", "Manager"],
    ["Send events to Operations", "No", "No", "Yes"],
    ["Operations dashboard and to-do", "Yes", "No", "Yes"],
    ["Add and submit hotel options", "Yes", "No", "Yes"],
    ["Record GTBeds bookings", "Yes", "No", "Yes"],
    ["Sales dashboard and to-do", "No", "Yes", "Yes"],
    ["Quotations and confirm deals", "No", "Yes", "Yes"],
    ["Finance, payments, profit", "No", "No", "Yes"],
    ["Team performance", "No", "No", "Yes"],
    ["Access and roles", "No", "No", "Yes"],
]

DATA_RULES = [
    "Operations never sees selling prices, markup or profit.",
    "Sales sees net rates only for options that Operations has submitted, and never sees GTBeds booking costs or payments.",
    "Sales only sees an event after Operations submits its options.",
]

WORKFLOW = [
    ("Manager", "Send the event",
     "The Manager fills in the event (client, city, venue, dates, rooms, room type, stars, budget, distance, due date) "
     "and sends it. It appears at once in the Operations to-do list. Status: New, waiting for options."),
    ("Operations", "Submit hotel options",
     "Operations searches GTBeds B2B and adds each hotel with its net rate, rooms, validity and GTBeds reference. "
     "Drafts can be edited or removed. Submitting sends them to Sales and locks them. Status: Options submitted."),
    ("Sales", "Build and send the quotation",
     "Sales includes hotels, sets rooms and markup per hotel and saves the quotation. The client proposal is copied "
     "or saved as PDF and sent by the salesperson; then it is marked as sent. Status: Quoted."),
    ("Sales", "Confirm the deal",
     "When the client accepts, Sales can still adjust hotels, rooms and dates, then confirms. This creates the client "
     "invoice for the Manager and a booking task for Operations. Status: Deal confirmed."),
    ("Operations", "Book in GTBeds",
     "Operations books each hotel in GTBeds and records the booking reference, hotel confirmation, booked net rate, "
     "cancellation and payment deadlines and guest names, or marks the hotel not available. Status: Booked."),
    ("Manager", "Settle the money",
     "The Manager records client payments and payments to GTBeds, follows what is owed both ways, and watches profit, "
     "margin and cost-above-quote alerts."),
]

STATUS_FLOW = ["New, waiting for options", "Options submitted", "Quoted", "Deal confirmed", "Booked"]

TECH = [
    ("Language", "C++17"),
    ("Framework", "Qt 6.10 with Qt Widgets (desktop user interface)"),
    ("Database", "PostgreSQL 18, connected through Qt's QPSQL driver (libpq)"),
    ("Build system", "CMake with Ninja, MinGW 13.1 compiler; project opens in Qt Creator or VS Code"),
    ("Styling", "Qt Style Sheet (theme.qss) with the bundled Schibsted Grotesk font"),
    ("Testing", "Qt Test: 17 unit tests, 12 database security tests, 10 user-interface tests"),
    ("Packaging", "windeployqt; a zip for this computer and a zip for other office computers"),
    ("Version control", "Git, with the code stored on GitHub"),
    ("Server", "PostgreSQL runs as an automatic Windows service on the main office computer"),
]

ARCH = [
    ("domain/", "Entities (events, hotel options, quotations, bookings, payments, staff), the permission rules, "
                "pricing (client rate, totals, margin) and the performance score. No database or screen code."),
    ("application/", "Services and use cases (events, options, quotations, bookings, finance, team, access). "
                     "Every permission check happens here before anything is saved."),
    ("data/", "PostgreSQL repositories that implement the domain interfaces, plus the database connection."),
    ("ui/", "Qt Widgets windows, pages and dialogs. Tables use QAbstractTableModel models. Pages call services, "
            "never SQL."),
]

DB_TABLES = [
    ("staff", "Each employee, their sign-in name, role and whether they can sign in"),
    ("clients", "Event organisers, with payment terms (days before arrival)"),
    ("events", "The event request and its status from sent to booked or cancelled"),
    ("hotel_options", "Hotels Operations found in GTBeds, with net rates, draft or submitted"),
    ("option_files", "Space for GTBeds export files linked to an event (kept in the database; hotels are now typed in on screen)"),
    ("quotations", "A quotation per event, draft or sent"),
    ("quotation_lines", "Hotels in a quotation: rooms, markup, client rate and dates"),
    ("bookings", "Hotels to book: to book, booked, not available or cancelled"),
    ("invoices", "Client invoices created when a deal is confirmed, with a due date"),
    ("payments", "Money received from clients and paid to GTBeds"),
    ("activity_log", "Every action, written by the system, used for timelines and performance"),
]

SECURITY = [
    "Each employee has their own PostgreSQL login. The application signs in with that login, so the database "
    "always knows who is acting.",
    "Each login belongs to one group role: ops_team, sales_team or manager_team. Table permissions (GRANTs) are "
    "given to these groups, so for example only manager_team can read invoices and payments.",
    "Row Level Security on the events table limits which events each team can see.",
    "Multi-step actions (submit options, save a quotation, confirm a deal, record a booking and others) run as 26 "
    "SECURITY DEFINER functions that check the caller's group before changing anything.",
    "The application layer repeats the same checks, so a page a role cannot open is refused even before the "
    "database is asked.",
    "On the office network only the 192.168.1.x range can connect, the admin account cannot sign in remotely, and "
    "passwords are checked with scram-sha-256.",
]

# ---- Every screen ---------------------------------------------------------------------------
# image: file in the shots folder; crop: max height in pixels of the picture to show
PAGES = [
    dict(
        key="signin", title="Sign in", role="Everyone", image="Sign in.png",
        purpose="The first window. Every person signs in with their own sign-in name and password before any page opens.",
        components=[
            "Logo and the name Sobih Operation",
            "Sign-in name field (remembered for next time) and Password field",
            "Forgot password? and Create a new account links",
            "Close and Sign in buttons; a red message line for problems",
            "Hidden server settings (Server, Port, Database), shown with Ctrl+Shift+S",
        ],
        how=[
            "Sign in connects to PostgreSQL with that person's own database login, so a wrong password is refused by the database itself.",
            "On an office computer the server address comes from server.ini next to the program; otherwise the last server used, or this computer.",
            "After a successful sign-in the main window opens with the pages for that person's role.",
            "Only one copy of the app can run at a time; starting it again brings the open copy to the front.",
        ],
    ),
    dict(
        key="create", title="Create a new account", role="Everyone (Manager approves)", image="Create a new account.png",
        purpose="Lets a new staff member create their account from the sign-in window, with a Manager's approval on the spot.",
        components=[
            "New person: full name, sign-in name, email (optional), role, password and password again",
            "Manager approval: the Manager's sign-in name and password",
            "Back to sign in and Create account buttons",
        ],
        how=[
            "The form checks that the name and sign-in name are filled, the password has at least 8 characters and both passwords match.",
            "The app signs in separately as the approving person and only continues if that person is a Manager.",
            "The account is created with the chosen role; the sign-in window is then filled with the new sign-in name.",
        ],
    ),
    dict(
        key="forgot", title="Forgot password", role="Everyone (Manager approves)", image="Forgot password.png",
        purpose="Lets a person choose a new password when they forget theirs, without anyone else being able to take over the account.",
        components=[
            "Your sign-in name, New password and Type it again",
            "Manager approval: Manager sign-in name and password",
            "Back to sign in and Change password buttons",
        ],
        how=[
            "The new password must have at least 8 characters and be typed the same twice.",
            "A Manager must approve with their own sign-in; the change is refused if the approver is not a Manager.",
            "After the change the person signs in with the new password.",
        ],
    ),
    dict(
        key="main", title="Main window and sidebar", role="Everyone", image="mustafa - window.png",
        purpose="The frame around every page: a dark sidebar on the left and the selected page on the right.",
        components=[
            "Brand at the top: Sobih Operation, Event stays desk",
            "Signed in as box: name, role, email and a Sign out button",
            "Navigation buttons for the pages this role may open; the Manager sees all of them, grouped Manager / Operations / Sales",
            "Brass GTBeds tags on pages that use GTBeds data",
            "A note at the bottom saying what this role can access",
        ],
        how=[
            "The list of pages comes from the permission rules for the signed-in role, so Operations and Sales never see each other's pages.",
            "Each page is loaded the first time it is opened and refreshed every time it is shown.",
            "Buttons on dashboards and to-do items can jump straight to another page and select the right event.",
            "Sign out closes the window and returns to the sign-in window.",
        ],
    ),
    dict(
        key="noaccess", title="No access", role="Account without a role", image="No access.png",
        purpose="Shown when an account can sign in but has no role, or its access was switched off.",
        components=[
            "Sidebar with the person's name, \"No team\" and Sign out",
            "A card: Ask the Manager to give you a role, with an explanation",
        ],
        how=[
            "No pages are listed in the sidebar, so nothing can be opened.",
            "The Manager fixes it on the Access and roles page; the person then signs out and signs in again.",
        ],
    ),
    dict(
        key="send", title="Send event to Operations", role="Manager only", image="mustafa - Send event to Operations.png",
        purpose="Where the Manager creates a new event request and sends it to Operations. Only the Manager can do this.",
        components=[
            "Form: client (pick or type a new one), event name, city, venue",
            "Check-in and check-out dates, rooms needed, room type, star rating",
            "Budget per night (EUR), maximum distance to the venue (km), options needed by (date)",
            "Optional Operations person and Sales person; notes for Operations",
            "Send to Operations button",
            "Events sent table: event, client, city, dates, rooms, options due and status",
            "Cancel selected event button",
        ],
        how=[
            "The form is checked before sending, and problems are shown in a message next to the button.",
            "When sent, the event is saved with status \"New, waiting for options\" and appears at once in the Operations to-do list.",
            "An options due date that has passed is shown in red while the event is still waiting.",
            "Cancelling asks for a reason; hotels that are not yet booked for that event are cancelled too.",
        ],
    ),
    dict(
        key="opsdash", title="Operations dashboard", role="Operations and Manager", image="nour - Operations dashboard.png", crop=1500,
        purpose="The Operations home page: what to do next and the hotel options of every open event.",
        components=[
            "Today's date with the number of new events to source and confirmed deals to book",
            "A five-step strip of the whole workflow, with the Operations steps highlighted",
            "Operations to-do list, with urgent items marked by a red dot",
            "Latest activity timeline",
            "Hotel options by event: one card per event with its options table and a state label",
            "Buttons per event: Deal confirmed, book now / Add or edit options / Submit N option(s) to Sales",
        ],
        how=[
            "The to-do list is built automatically: new events from the Manager, draft options not yet submitted, confirmed deals to book, and GTBeds rates that expire within 2 days on events still being sold (\"Recheck\").",
            "Urgent items come first, then by due date. Clicking an item opens the right page with that event selected.",
            "In the options table net rates and GTBeds references are shown in brass, and rates about to expire in red.",
            "Submitting asks for confirmation, because submitted options can no longer be edited.",
        ],
    ),
    dict(
        key="addopt", title="Add hotel options from GTBeds", role="Operations and Manager", image="nour - Add hotel options.png",
        purpose="Where Operations types in each hotel found in GTBeds B2B for an event, then submits the options to Sales.",
        components=[
            "Event picker with a summary line (client, venue, dates, rooms, distance limit, due date, notes)",
            "Add a hotel form: hotel name, stars, distance to venue, room type, board (RO, BB, HB, FB)",
            "Net rate per night (GTBeds), rooms available, rate valid until, GTBeds reference, cancellation policy",
            "Add hotel / Save changes, Cancel editing and Clear form",
            "Hotel options for this event table, with State Draft or Submitted",
            "Edit selected, Remove selected and Submit options to Sales",
        ],
        how=[
            "Each hotel is saved as a draft. A draft can be edited (button or double-click) or removed.",
            "Submitted hotels are locked: they cannot be edited or removed.",
            "Submit to Sales sends all drafts at once and moves the event to \"Options submitted\"; it then appears on the Sales dashboard.",
            "Net rate means what GTBeds charges the company, before any markup.",
        ],
    ),
    dict(
        key="booking", title="Record GTBeds booking", role="Operations and Manager", image="nour - GTBeds bookings.png",
        purpose="After a deal is confirmed, Operations books each hotel in GTBeds and records the result here.",
        components=[
            "Cost above quote alerts at the top",
            "Hotels from confirmed deals table: event, hotel, room, rooms, nights, quoted net, booked net, status, GTBeds reference, pay GTBeds by",
            "Show booked and closed too checkbox",
            "Booking form for the selected hotel: GTBeds booking reference, hotel confirmation number, net rate booked, rooms booked",
            "Free cancellation until, pay GTBeds by, guest names",
            "Not available in GTBeds and Record booking / Update booking buttons",
        ],
        how=[
            "Selecting a row fills the form with the hotel, dates, nights and quoted net rate.",
            "If the booked net rate is above the quoted net, a red alert shows the difference per night and over the stay; the Manager sees it too.",
            "Not available in GTBeds asks what GTBeds showed; Sales then gets a to-do to offer an alternative hotel.",
            "A pay-by date that has passed is highlighted.",
        ],
    ),
    dict(
        key="salesdash", title="Sales dashboard", role="Sales and Manager", image="salma - Sales dashboard.png", crop=1500,
        purpose="The Sales home page: what needs Sales now and every event that has hotel options.",
        components=[
            "Today's date and how many items need Sales",
            "Sales to-do list and Latest activity timeline",
            "Events with hotel options: one card per event with a status label",
            "Options table: hotel, room and board, distance, net per night, rooms available, rate valid until, cancellation",
            "Booking progress line for confirmed deals",
            "Build quotation / Edit quotation and Confirm deal buttons",
        ],
        how=[
            "The to-do list shows events whose options are ready to quote (due 2 days after submission), quotes to follow up, and hotels Operations could not book.",
            "Sales only sees events after Operations has submitted options, and only submitted options.",
            "For confirmed deals each hotel shows whether it is being booked, booked or not available.",
        ],
    ),
    dict(
        key="quote", title="Quotation builder", role="Sales and Manager", image="salma - Quotations.png",
        purpose="Where Sales builds the price for the client from the hotels Operations submitted.",
        components=[
            "Event picker, quotation status chip and event summary",
            "Hotels table: include checkbox, hotel, room, board and distance, net per night, rooms, markup, client rate, line total",
            "Set every markup to ... Apply",
            "Live totals: rooms, client total, net cost (GTBeds), profit, margin",
            "Proposal notes, Save quotation and Mark as sent to client",
            "Client-facing proposal with Copy text and Save as PDF...",
        ],
        how=[
            "Client rate = net rate x (1 + markup %). Line total = client rate x rooms x nights.",
            "Totals, profit and margin update as rooms and markup change; a negative profit is shown in red.",
            "The proposal shows hotels and client rates only, never net rates or markup.",
            "Mark as sent saves the quotation and moves the event to \"Quoted\". The salesperson sends the proposal by email or PDF.",
        ],
    ),
    dict(
        key="confirm", title="Confirm deal", role="Sales and Manager", image="salma - Confirm deals.png",
        purpose="When the client accepts, Sales confirms the deal so it goes to the Manager and Operations.",
        components=[
            "Quoted event picker and quotation summary",
            "Lines table: hotel, room and board, dates, rooms, client rate, markup, line total, and the client total",
            "Edit hotels, rooms or dates and Confirm deal, send to Manager and Operations",
            "Hotels Operations could not book, with Offer alternative",
            "Booking progress of confirmed deals",
        ],
        how=[
            "Confirming creates the client invoice for the Manager and a booking task for every hotel for Operations.",
            "The invoice due date is the first check-in minus the client's payment days (30 by default), never earlier than today.",
            "If a hotel could not be booked, Sales picks another submitted hotel and markup; Operations is asked to book it.",
            "Dates that differ from the event are shown in brass.",
        ],
    ),
    dict(
        key="editdeal", title="Edit the deal", role="Sales and Manager", image="salma - Edit the deal.png",
        purpose="A window opened from Confirm deal, for when the client takes only some hotels, fewer rooms or different days.",
        components=[
            "One row per submitted hotel: include checkbox, rooms (of the available), check-in, check-out, markup",
            "Client rate and line total per row, and the overall rooms and client total",
            "Cancel and Save changes",
        ],
        how=[
            "Each hotel can have its own rooms and dates, but only within the event's dates.",
            "Totals are recalculated live from the nights of each hotel.",
            "At least one hotel must be ticked and check-out must be after check-in; then the quotation is saved and the deal can be confirmed.",
        ],
    ),
    dict(
        key="finance", title="Finance", role="Manager only", image="mustafa - Finance.png",
        purpose="The Manager's view of money: what clients owe, what is owed to GTBeds, payments, and profit per event.",
        components=[
            "Four tiles: clients owe us, we owe GTBeds, profit of all confirmed deals, average margin",
            "Alerts: cost above quote and overdue client payments",
            "Tabs: Profit by event, Clients owe us, We owe GTBeds, Payments",
            "Record a payment form: direction (received from client or paid to GTBeds), event, amount, date, method, reference",
        ],
        how=[
            "Client invoices come from confirmed quotations; GTBeds costs come from the bookings Operations records.",
            "Profit = client total minus GTBeds cost; margin = profit as a percentage of the client total.",
            "Recording a payment updates the amounts owed straight away; the amount must be more than zero and an event must be chosen.",
        ],
    ),
    dict(
        key="team", title="Team performance", role="Manager only", image="mustafa - Team performance.png", crop=1500,
        purpose="Shows how each Operations and Sales person is doing, built from every action recorded in the system.",
        components=[
            "One card per person, grouped Operations and Sales, with a score out of 100",
            "Operations numbers: options submitted, bookings recorded, average time to submit, percent on time",
            "Sales numbers: quotes sent, deals confirmed, win rate, value won",
            "Today's activity, pending tasks (overdue in red) and a chart of completed tasks in the last 7 days",
        ],
        how=[
            "Every action writes a line to the activity log; this page reads it.",
            "Score = 40 for quality (on-time % for Operations, win rate for Sales) + 30 for output (10 tasks in 7 days gives full marks) + 30 for backlog (each overdue task lowers it; 5 overdue gives zero).",
            "The score is green, brass or red depending on how high it is.",
        ],
    ),
    dict(
        key="access", title="Access and roles", role="Manager only", image="mustafa - Access and roles.png",
        purpose="Where the Manager manages staff accounts and roles.",
        components=[
            "Staff table: name, sign-in name, email, role, access (can sign in or switched off)",
            "For the selected person: role picker with Change role, Switch off / Restore access, Reset password, Delete",
            "Add a staff member form: full name, sign-in name, email, role, first password (with a New password generator)",
        ],
        how=[
            "Changing a role takes effect the next time that person signs in.",
            "Switching off access stops the person signing in but keeps their history; deleting keeps their past work in the records.",
            "The Manager cannot change their own role, switch off or delete their own account.",
            "Passwords must have at least 8 characters and should be given to the person privately.",
        ],
    ),
]

CONCLUSION = [
    "Sobih Operation turns the company's event accommodation work into one clear flow: the Manager sends an event, "
    "Operations sources hotels in GTBeds, Sales quotes and confirms, Operations books, and the Manager settles the money.",
    "Each team sees its own to-do list and only the data it is allowed to see, enforced both in the application and in "
    "the PostgreSQL database. Prices, totals, profit and alerts are calculated automatically, and the Manager can follow "
    "finance and team performance in real time.",
    "The application is built in C++ with Qt 6 and PostgreSQL, follows a layered Clean Architecture, is covered by "
    "automated tests, and is packaged to run on several computers in the office with the same shared data.",
]

FUTURE = [
    "An installer (for example Inno Setup) instead of a zip file.",
    "Sending the client proposal by email directly from the application.",
    "Automatic database backups on a schedule.",
]
