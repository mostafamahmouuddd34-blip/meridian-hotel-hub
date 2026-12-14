cmake_minimum_required(VERSION 3.21)
project(MeridianHub VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Sql PrintSupport Test)
qt_standard_project_setup()

# ---- domain + application + data: a library so tests can link it ----
add_library(meridian_core STATIC
    src/domain/Entities.h
    src/domain/Entities.cpp
    src/domain/Permissions.h
    src/domain/Permissions.cpp
    src/domain/Pricing.h
    src/domain/Pricing.cpp
    src/domain/Scoring.h
    src/domain/Scoring.cpp
    src/domain/Repositories.h
    src/application/Session.h
    src/application/Session.cpp
    src/application/Services.h
    src/application/Services.cpp
    src/application/GtbedsImport.h
    src/application/GtbedsImport.cpp
    src/data/Database.h
    src/data/Database.cpp
    src/data/PgRepositories.h
    src/data/PgRepositories.cpp
)
target_include_directories(meridian_core PUBLIC src)
target_link_libraries(meridian_core PUBLIC Qt6::Core Qt6::Sql)

# ---- Qt Widgets views (a library so the UI smoke test can open every page) ----
add_library(meridian_ui STATIC
    src/ui/Theme.h
    src/ui/Theme.cpp
    src/ui/Widgets.h
    src/ui/Widgets.cpp
    src/ui/TableModels.h
    src/ui/TableModels.cpp
    src/ui/LoginDialog.h
    src/ui/LoginDialog.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/pages/NoAccessPage.h
    src/ui/pages/NoAccessPage.cpp
    src/ui/pages/SendEventPage.h
    src/ui/pages/SendEventPage.cpp
    src/ui/pages/OpsDashboardPage.h
    src/ui/pages/OpsDashboardPage.cpp
    src/ui/pages/AddOptionsPage.h
    src/ui/pages/AddOptionsPage.cpp
    src/ui/pages/BookingPage.h
    src/ui/pages/BookingPage.cpp
    src/ui/pages/SalesDashboardPage.h
    src/ui/pages/SalesDashboardPage.cpp
    src/ui/pages/QuotationPage.h
    src/ui/pages/QuotationPage.cpp
    src/ui/pages/ConfirmDealPage.h
    src/ui/pages/ConfirmDealPage.cpp
    src/ui/pages/FinancePage.h
    src/ui/pages/FinancePage.cpp
    src/ui/pages/TeamPage.h
    src/ui/pages/TeamPage.cpp
    src/ui/pages/AccessPage.h
    src/ui/pages/AccessPage.cpp
    src/ui/CreateAccountDialog.h
    src/ui/CreateAccountDialog.cpp
    src/ui/PasswordDialogs.h
    src/ui/PasswordDialogs.cpp
)
target_link_libraries(meridian_ui PUBLIC meridian_core Qt6::Widgets Qt6::PrintSupport)

# ---- the desktop app ----
qt_add_executable(MeridianHub WIN32
    src/main.cpp
    resources/resources.qrc
)
# Windows exe icon: compiled on its own so windres never sees include paths with spaces
add_library(app_icon OBJECT resources/app.rc)
target_sources(MeridianHub PRIVATE $<TARGET_OBJECTS:app_icon>)
target_link_libraries(MeridianHub PRIVATE meridian_ui)
target_compile_definitions(MeridianHub PRIVATE APP_VERSION="${PROJECT_VERSION}")
set_target_properties(MeridianHub PROPERTIES OUTPUT_NAME "Meridian Hotel Operations Hub")

# ---- tests ----
enable_testing()
qt_add_executable(unit_tests tests/tst_unit.cpp)
target_link_libraries(unit_tests PRIVATE meridian_core Qt6::Test)
add_test(NAME unit_tests COMMAND unit_tests)

qt_add_executable(db_security_tests tests/tst_db_security.cpp)
target_link_libraries(db_security_tests PRIVATE meridian_core Qt6::Test)
target_compile_definitions(db_security_tests PRIVATE
    MERIDIAN_DEV_CREDENTIALS="${CMAKE_SOURCE_DIR}/database/dev-credentials.local.ini")
add_test(NAME db_security_tests COMMAND db_security_tests)

qt_add_executable(ui_smoke_tests tests/tst_ui_smoke.cpp resources/resources.qrc)
target_link_libraries(ui_smoke_tests PRIVATE meridian_ui Qt6::Test)
target_compile_definitions(ui_smoke_tests PRIVATE
    MERIDIAN_DEV_CREDENTIALS="${CMAKE_SOURCE_DIR}/database/dev-credentials.local.ini"
    MERIDIAN_SHOTS_DIR="${CMAKE_BINARY_DIR}/screenshots")
add_test(NAME ui_smoke_tests COMMAND ui_smoke_tests)
