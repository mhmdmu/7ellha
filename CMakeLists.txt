cmake_minimum_required(VERSION 3.16)
# SQLite's amalgamation is a C file, so the project declares both languages (PRD §14).
project(hellha LANGUAGES C CXX VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Executables land in build/ on every platform, including Visual Studio (multi-config) generators,
# so the PRD commands work: ./build/hellha_service_tests --case <name>   (.\build\...exe on Windows)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
foreach(cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${cfg} ${CMAKE_BINARY_DIR})
endforeach()
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(HELLHA_USE_FTXUI "Build the FTXUI terminal UI (OFF = plain console menu)" ON)

# ---- third party (vendored; nothing is downloaded at configure or build time) ----
add_library(sqlite3 STATIC third_party/sqlite/sqlite3.c)
target_include_directories(sqlite3 PUBLIC third_party/sqlite)
target_compile_definitions(sqlite3 PRIVATE SQLITE_THREADSAFE=0 SQLITE_OMIT_LOAD_EXTENSION)

if(HELLHA_USE_FTXUI)
  set(FTXUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(FTXUI_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
  set(FTXUI_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
  set(FTXUI_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
  add_subdirectory(third_party/ftxui EXCLUDE_FROM_ALL)
endif()

# ---- our code ----
if(MSVC)
  set(HELLHA_WARNINGS /W4 /utf-8)
else()
  set(HELLHA_WARNINGS -Wall -Wextra)
endif()

# Embed database/schema.sql in the program, so the app does not need the file at run time.
file(READ ${CMAKE_SOURCE_DIR}/database/schema.sql HELLHA_SCHEMA_SQL)
configure_file(cmake/schema_sql.hpp.in ${CMAKE_BINARY_DIR}/generated/hellha/db/schema_sql.hpp @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/database/schema.sql)

# Core: domain, services, repositories, persistence (UI-independent). Add new .cpp files here.
add_library(hellha_core STATIC
  src/db/Database.cpp
  src/db/SqliteTransactionRunner.cpp
  src/core/Sha256PasswordHasher.cpp
  src/core/SystemClock.cpp
  src/db/SqliteUserRepository.cpp
  src/app/AppContext.cpp
  src/app/SeedData.cpp
  src/db/SqliteHistoryRepository.cpp
  src/db/SqliteTicketRepository.cpp
  src/service/AuthService.cpp
  src/service/UserService.cpp
  src/service/TicketService_create.cpp
  src/service/TicketService_assign.cpp
  src/db/SqliteCommentRepository.cpp
  src/service/CommentService.cpp
  src/service/HistoryService.cpp
  src/service/DashboardService.cpp
  src/service/TicketService_status.cpp
  src/service/TicketService_search.cpp
)
target_include_directories(hellha_core PUBLIC include ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(hellha_core PUBLIC sqlite3)
target_compile_options(hellha_core PRIVATE ${HELLHA_WARNINGS})
target_compile_definitions(hellha_core PUBLIC HELLHA_SCHEMA_PATH="${CMAKE_SOURCE_DIR}/database/schema.sql")

# UI toolkit API: backend-independent (no FTXUI). Screens are written against it and tests link it,
# so screen logic can be tested without a terminal (see tests/FakeToolkit.hpp).
add_library(hellha_ui_api STATIC src/ui/Toolkit.cpp)
target_include_directories(hellha_ui_api PUBLIC include)
target_compile_options(hellha_ui_api PRIVATE ${HELLHA_WARNINGS})

# Screens and navigation: written only against the toolkit API, so tests link them without a backend.
add_library(hellha_screens STATIC
  src/ui/screens/Navigation.cpp
  src/ui/screens/Comments.cpp
  src/ui/screens/History.cpp
  src/ui/screens/TicketScreens.cpp
  src/ui/screens/UserScreens.cpp
)
target_link_libraries(hellha_screens PUBLIC hellha_core hellha_ui_api)
target_compile_options(hellha_screens PRIVATE ${HELLHA_WARNINGS})

# Exactly one UI implementation per configuration (PRD §14). Add new screens to the shared list.
set(HELLHA_UI_SOURCES src/ui/App.cpp src/ui/Factory.cpp)
if(HELLHA_USE_FTXUI)
  add_library(hellha_ui STATIC ${HELLHA_UI_SOURCES} src/ui/tui/FtxuiToolkit.cpp)
  target_link_libraries(hellha_ui PUBLIC hellha_screens hellha_core hellha_ui_api ftxui::screen ftxui::dom ftxui::component)
  target_compile_definitions(hellha_ui PUBLIC HELLHA_UI_FTXUI=1)
else()
  add_library(hellha_ui STATIC ${HELLHA_UI_SOURCES} src/ui/console/ConsoleToolkit.cpp)
  target_link_libraries(hellha_ui PUBLIC hellha_screens hellha_core hellha_ui_api)
endif()
target_include_directories(hellha_ui PRIVATE src/ui)
target_compile_options(hellha_ui PRIVATE ${HELLHA_WARNINGS})

add_executable(hellha src/main.cpp)
target_link_libraries(hellha PRIVATE hellha_ui)
target_compile_options(hellha PRIVATE ${HELLHA_WARNINGS})

# FTXUI gate: every member builds and runs this, then records OS/compiler in the README.
if(HELLHA_USE_FTXUI)
  add_executable(hellha_poc src/poc/poc_ftxui.cpp)
  target_link_libraries(hellha_poc PRIVATE ftxui::screen ftxui::dom ftxui::component)
endif()

# Runnable reference for screen authors (docs/ui/UI_API_REFERENCE.md).
add_executable(hellha_ui_demo examples/ui_demo.cpp)
target_link_libraries(hellha_ui_demo PRIVATE hellha_ui)
target_compile_options(hellha_ui_demo PRIVATE ${HELLHA_WARNINGS})

# Service-level tests: plain executable, small assert macro, no framework.
# ConsoleToolkit is compiled into the tests directly so its contract is tested in both build configurations.
add_executable(hellha_service_tests
  tests/test_main.cpp
  tests/test_db.cpp
  tests/test_transaction_runner.cpp
  tests/test_user_repository.cpp
  tests/test_navigation.cpp
  tests/test_ui_toolkit.cpp
  tests/test_console_toolkit.cpp
  tests/test_ticket_id.cpp
  tests/test_clock.cpp
  tests/test_contracts.cpp
  tests/test_ticket_policy.cpp
  tests/test_history_repository.cpp
  tests/test_ticket_repository.cpp
  tests/test_ticket_service_create.cpp
  tests/test_ticket_service_assign.cpp
  tests/test_ticket_service_view.cpp
  tests/test_ticket_screens.cpp
  tests/test_assign_screen.cpp
  tests/test_user_screens.cpp
  tests/test_ticket_service_status.cpp
  tests/test_ticket_search.cpp
  src/ui/console/ConsoleToolkit.cpp
  tests/test_auth_service.cpp
  tests/test_user_service.cpp
  tests/test_perf_nfr02.cpp
  tests/test_seed_data.cpp
  tests/test_comment_service.cpp
  tests/test_comment_screen.cpp
  tests/test_history_service.cpp
  tests/test_dashboard.cpp
)
target_include_directories(hellha_service_tests PRIVATE tests src/ui)
target_link_libraries(hellha_service_tests PRIVATE hellha_screens hellha_core hellha_ui_api)
target_compile_options(hellha_service_tests PRIVATE ${HELLHA_WARNINGS})
enable_testing()
add_test(NAME service_tests COMMAND hellha_service_tests)
