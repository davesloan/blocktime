# BlockTime
# Copyright (C) 2026 Dave Sloan
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.25)

# DLL CRT (/MD) is required: the SDK's static SimConnect.lib is built with /MD (LNK2038 otherwise). D-019.
# SimConnect itself is still linked statically, so no SimConnect.dll ships; the VC++ runtime comes with MSFS.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

project(blocktime VERSION 0.32.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --- SimConnect SDK -----------------------------------------------------------
# Not committed. Defaults to $env:MSFS_SDK\SimConnect SDK, else C:\MSFS SDK\SimConnect SDK.
if(DEFINED ENV{MSFS_SDK})
  file(TO_CMAKE_PATH "$ENV{MSFS_SDK}/SimConnect SDK" _simconnect_default)
else()
  set(_simconnect_default "C:/MSFS SDK/SimConnect SDK")
endif()
set(SIMCONNECT_SDK_DIR "${_simconnect_default}" CACHE PATH "Path to the MSFS 2020 'SimConnect SDK' folder")

if(NOT EXISTS "${SIMCONNECT_SDK_DIR}/include/SimConnect.h")
  message(FATAL_ERROR
    "SimConnect.h not found in '${SIMCONNECT_SDK_DIR}/include'. "
    "Install the MSFS 2020 SDK or pass -DSIMCONNECT_SDK_DIR=<path to 'SimConnect SDK'>.")
endif()

add_library(SimConnect STATIC IMPORTED)
set_target_properties(SimConnect PROPERTIES
  IMPORTED_LOCATION               "${SIMCONNECT_SDK_DIR}/lib/static/SimConnect.lib"
  IMPORTED_LOCATION_DEBUG         "${SIMCONNECT_SDK_DIR}/lib/static/SimConnect_debug.lib"
  IMPORTED_CONFIGURATIONS         "DEBUG;RELEASE"
  MAP_IMPORTED_CONFIG_RELWITHDEBINFO RELEASE
  MAP_IMPORTED_CONFIG_MINSIZEREL     RELEASE
  INTERFACE_INCLUDE_DIRECTORIES   "${SIMCONNECT_SDK_DIR}/include"
  # Taken from the SDK's VS/SimConnectClient-static.props
  INTERFACE_LINK_LIBRARIES        "shlwapi;user32;Ws2_32")

# --- Third-party --------------------------------------------------------------
find_package(nlohmann_json CONFIG REQUIRED)
find_package(unofficial-sqlite3 CONFIG REQUIRED)  # fleet store (D-061)

# --- Shared build settings ----------------------------------------------------
# /external:W0 keeps third-party headers (gtest) from breaking the /W4 no-warnings rule.
add_library(blocktime-options INTERFACE)
target_compile_definitions(blocktime-options INTERFACE
  WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE
  BLOCKTIME_VERSION="${PROJECT_VERSION}")
target_compile_options(blocktime-options INTERFACE /W4 /permissive- /utf-8 /external:W0)

# --- Core: logic with no SimConnect or windows.h, so it can be unit tested (D-041) ---
add_library(blocktime-core STATIC
  src/airline_config.cpp
  src/airline_db.cpp
  src/airline_queries.cpp
  src/airline_session.cpp
  src/airport_import.cpp
  src/app_event_queue.cpp
  src/app_settings.cpp
  src/atc_log.cpp
  src/data_dir.cpp
  src/window_placement.cpp
  src/dates.cpp
  src/local_time.cpp
  src/logbook.cpp
  src/track_bands.cpp
  src/flight_summary.cpp
  src/flight_milestones.cpp
  src/settled_money.cpp
  src/money_reset.cpp
  src/error_log.cpp
  src/event_log.cpp
  src/event_outbox.cpp
  src/event_sink.cpp
  src/flight_session.cpp
  src/block_detector.cpp
  src/catalog.cpp
  src/fleet_rules.cpp
  src/airframe_read.cpp
  src/config_yaml.cpp
  src/csv.cpp
  src/flight_track.cpp
  src/live_flight.cpp
  src/flight_match.cpp
  src/match_reporter.cpp
  src/flight_settlement.cpp
  src/flight_stages.cpp
  src/flight_tracker.cpp
  src/demo_journeys.cpp
  src/geo.cpp
  src/journey_draft.cpp
  src/journey_measure.cpp
  src/journey_page.cpp
  src/journey_rules.cpp
  src/journey_store.cpp
  src/rotation_store.cpp
  src/rotation_config.cpp
  src/rotation_facts.cpp
  src/rotation_dispatch.cpp
  src/rotation_roll.cpp
  src/rotation_timeline.cpp
  src/rotation_engine.cpp
  src/demo_rotation.cpp
  src/rotation_history.cpp
  src/board_estimates.cpp
  src/flight_board.cpp
  src/board_map.cpp
  src/gsx_timeline.cpp
  src/gsx_watcher.cpp
  src/layouts.cpp
  src/leasing.cpp
  src/loads.cpp
  src/flight_draft.cpp
  src/planned_flight.cpp
  src/pricing.cpp
  src/accepted_breakdown.cpp
  src/dispatch_report.cpp
  src/settlement_coordinator.cpp
  src/your_flight_stage.cpp
  src/rates.cpp
  src/runway_match.cpp
  src/route_marks.cpp
  src/autopilot_panel.cpp
  src/parking.cpp
  src/lined_up.cpp
  src/gate_picker.cpp
  src/gate_assigner.cpp
  src/sayintentions.cpp
  src/seatbelt_announcer.cpp
  src/simbrief.cpp
  src/money.cpp
  src/open_flight.cpp
  src/phase_detector.cpp
  src/sqlite_db.cpp
  src/telemetry_filter.cpp
  src/touchdown_capture.cpp
  src/cockpit_monitor.cpp
  src/flight_events.cpp
  src/flight_logs.cpp
  src/telemetry_json.cpp
  src/feed_text.cpp
  src/flight_replay.cpp
  src/route_progress.cpp
  src/header_text.cpp
  src/phase_pill.cpp
  src/status_lines.cpp
  src/cockpit_reading.cpp
  src/inflight_readouts.cpp
  src/lamps.cpp
  src/debrief_measure.cpp
  src/debrief_score.cpp
  src/debrief_store.cpp
  src/debrief_review.cpp
  src/altitude_face.cpp
  src/atc_card.cpp
  src/atc_instructions.cpp
  src/atc_message.cpp
  src/clearance.cpp
  src/departure_conditions.cpp
  src/plan_brief.cpp
  src/taxi_history.cpp
  src/predictions.cpp
  src/load_sheet.cpp
  src/preflight_log.cpp)
target_include_directories(blocktime-core PUBLIC src)
find_package(yaml-cpp CONFIG REQUIRED)
target_link_libraries(blocktime-core PUBLIC blocktime-options nlohmann_json::nlohmann_json unofficial::sqlite3::sqlite3
  yaml-cpp::yaml-cpp)

# --- Sim: the recorder loop and SimConnect, run on its own thread by the app (D-053) ---
add_library(blocktime-sim STATIC
  src/recorder.cpp
  src/sim_connection.cpp
  src/sim_probe.cpp
  src/single_instance.cpp)
target_link_libraries(blocktime-sim PUBLIC blocktime-core SimConnect)

# PMDG's SDK broadcasts (D-159: read on every flight for the debrief; D-116: everything with --probe) need the SDK
# headers that ship with each PMDG aircraft. They aren't committed; point these at the folders holding them (in the
# PMDG package's Documentation\SDK). Without one, that half is a stub and its debrief checks show as not checked.
set(BLOCKTIME_PMDG_NG3_SDK_DIR "" CACHE PATH "Folder holding PMDG_NG3_SDK.h (737)")
set(BLOCKTIME_PMDG_777X_SDK_DIR "" CACHE PATH "Folder holding PMDG_777X_SDK.h (777)")
set(_pmdg_stub OFF)
if(BLOCKTIME_PMDG_NG3_SDK_DIR AND EXISTS "${BLOCKTIME_PMDG_NG3_SDK_DIR}/PMDG_NG3_SDK.h")
  target_sources(blocktime-sim PRIVATE src/pmdg_probe_ng3.cpp)
  set_source_files_properties(src/pmdg_probe_ng3.cpp PROPERTIES INCLUDE_DIRECTORIES "${BLOCKTIME_PMDG_NG3_SDK_DIR}")
else()
  target_compile_definitions(blocktime-sim PRIVATE BLOCKTIME_PMDG_NO_NG3)
  set(_pmdg_stub ON)
endif()
if(BLOCKTIME_PMDG_777X_SDK_DIR AND EXISTS "${BLOCKTIME_PMDG_777X_SDK_DIR}/PMDG_777X_SDK.h")
  target_sources(blocktime-sim PRIVATE src/pmdg_probe_777.cpp)
  set_source_files_properties(src/pmdg_probe_777.cpp PROPERTIES INCLUDE_DIRECTORIES "${BLOCKTIME_PMDG_777X_SDK_DIR}")
else()
  target_compile_definitions(blocktime-sim PRIVATE BLOCKTIME_PMDG_NO_777X)
  set(_pmdg_stub ON)
endif()
if(_pmdg_stub)
  target_sources(blocktime-sim PRIVATE src/pmdg_probe_none.cpp)
endif()

# --- Airport import: a console tool, so its counts show in the terminal (D-094) ---
add_executable(blocktime-import src/import_main.cpp)
target_link_libraries(blocktime-import PRIVATE blocktime-core)

# --- Rotations run forward on a scratch copy of the airline (milestone 21, D-338): a developer check ---
add_executable(blocktime-rotations src/rotations_main.cpp)
target_link_libraries(blocktime-rotations PRIVATE blocktime-core)

# --- Tests --------------------------------------------------------------------
option(BLOCKTIME_BUILD_TESTS "Build the unit tests" ON)
if(BLOCKTIME_BUILD_TESTS)
  enable_testing()
  find_package(GTest CONFIG REQUIRED)
  include(GoogleTest)
  add_executable(blocktime-tests
    tests/airline_config_test.cpp
    tests/airline_db_test.cpp
    tests/accepted_breakdown_test.cpp
    tests/dispatch_report_test.cpp
    tests/your_flight_stage_test.cpp
    tests/airline_session_test.cpp
    tests/airport_import_test.cpp
    tests/app_settings_test.cpp
    tests/block_detector_test.cpp
    tests/catalog_test.cpp
    tests/fleet_rules_test.cpp
    tests/airframe_read_test.cpp
    tests/csv_test.cpp
    tests/data_dir_test.cpp
    tests/dates_test.cpp
    tests/local_time_test.cpp
    tests/track_bands_test.cpp
    tests/flight_summary_test.cpp
    tests/error_log_test.cpp
    tests/event_log_test.cpp
    tests/event_outbox_test.cpp
    tests/flight_track_test.cpp
    tests/live_flight_test.cpp
    tests/event_sink_test.cpp
    tests/flight_session_test.cpp
    tests/flight_match_test.cpp
    tests/flight_settlement_test.cpp
    tests/geo_test.cpp
    tests/journey_draft_test.cpp
    tests/journey_edit_test.cpp
    tests/journey_measure_test.cpp
    tests/journey_page_test.cpp
    tests/no_crash_dialogs.cpp
    tests/journey_rules_test.cpp
    tests/journey_settle_test.cpp
    tests/journey_store_test.cpp
    tests/rotation_store_test.cpp
    tests/rotation_config_test.cpp
    tests/rotation_facts_test.cpp
    tests/rotation_dispatch_test.cpp
    tests/rotation_timeline_test.cpp
    tests/rotation_engine_test.cpp
    tests/ledger_groups_test.cpp
    tests/rotation_history_test.cpp
    tests/board_estimates_test.cpp
    tests/flight_board_test.cpp
    tests/board_map_test.cpp
    tests/leasing_test.cpp
    tests/logbook_test.cpp
    tests/ship_name_test.cpp
    tests/ships_test.cpp
    tests/window_placement_test.cpp
    tests/loads_test.cpp
    tests/pricing_test.cpp
    tests/money_reset_test.cpp
    tests/money_balance_test.cpp
    tests/rates_test.cpp
    tests/simbrief_test.cpp
    tests/atis_test.cpp
    tests/planned_flight_test.cpp
    tests/taxi_history_test.cpp
    tests/predictions_test.cpp
    tests/flight_draft_test.cpp
    tests/money_test.cpp
    tests/open_flight_test.cpp
    tests/pmdg_probe_test.cpp
    tests/phase_detector_test.cpp
    tests/runway_match_test.cpp
    tests/route_marks_test.cpp
    tests/autopilot_panel_test.cpp
    tests/parking_test.cpp
    tests/lined_up_test.cpp
    tests/gate_picker_test.cpp
    tests/gate_assigner_test.cpp
    tests/seatbelt_announcer_test.cpp
    tests/airspeed_display_test.cpp
    tests/touchdown_capture_test.cpp
    tests/flight_tracker_test.cpp
    tests/app_event_queue_test.cpp
    tests/atc_log_test.cpp
    tests/flight_stages_test.cpp
    tests/active_clock_test.cpp
    tests/gsx_watcher_test.cpp
    tests/gsx_timeline_test.cpp
    tests/cockpit_monitor_test.cpp
    tests/flight_events_test.cpp
    tests/flight_logs_test.cpp
    tests/telemetry_json_test.cpp
    tests/feed_text_test.cpp
    tests/flight_replay_test.cpp
    tests/route_progress_test.cpp
    tests/header_text_test.cpp
    tests/phase_pill_test.cpp
    tests/status_lines_test.cpp
    tests/cockpit_reading_test.cpp
    tests/inflight_readouts_test.cpp
    tests/lamps_test.cpp
    tests/debrief_measure_test.cpp
    tests/debrief_score_test.cpp
    tests/debrief_review_test.cpp
    tests/altitude_face_test.cpp
    tests/atc_card_test.cpp
    tests/atc_instructions_test.cpp
    tests/atc_message_test.cpp
    tests/clearance_test.cpp
    tests/departure_conditions_test.cpp
    tests/plan_brief_test.cpp
    tests/preflight_log_test.cpp)
  target_link_libraries(blocktime-tests PRIVATE blocktime-core GTest::gtest_main)
  # Tests read the repo's data and config files (data/aircraft, config/airline.example.yaml).
  target_compile_definitions(blocktime-tests PRIVATE BLOCKTIME_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  gtest_discover_tests(blocktime-tests)
endif()

# --- The app: Qt 6 + QML, one program (D-063) -----------------------------------
# Qt comes from the official Qt installer, not vcpkg. Defaults to $env:BLOCKTIME_QT_DIR, else the 6.12.0 kit.
# This section comes last: qt_standard_project_setup() turns on AUTOMOC for every target defined after it.
if(DEFINED ENV{BLOCKTIME_QT_DIR})
  file(TO_CMAKE_PATH "$ENV{BLOCKTIME_QT_DIR}" _qt_default)
else()
  set(_qt_default "C:/Qt/6.12.0/msvc2022_64")
endif()
set(BLOCKTIME_QT_DIR "${_qt_default}" CACHE PATH "Path to the Qt 6 MSVC 64-bit kit (the folder holding bin/ and lib/)")
list(APPEND CMAKE_PREFIX_PATH "${BLOCKTIME_QT_DIR}")

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 Location Positioning Network)
qt_standard_project_setup(REQUIRES 6.8)

# QML lives in qml/. Each file is aliased to the module root (qrc:/qt/qml/BlockTime/<name>.qml), so the files sit
# next to the module's qmldir and see each other and the Theme singleton without imports.
set(BLOCKTIME_QML_FILES
  qml/Main.qml
  qml/Theme.qml
  qml/Card.qml
  qml/StatTile.qml
  qml/StatusTile.qml
  qml/PrimaryButton.qml
  qml/StatusPill.qml
  qml/FlightPanel.qml
  qml/EventFeed.qml
  qml/Sidebar.qml
  qml/NavButton.qml
  qml/FlightsPage.qml
  qml/FleetPage.qml
  qml/FleetCard.qml
  qml/AddAircraftPage.qml
  qml/AircraftPage.qml
  qml/ScreenshotDrop.qml
  qml/AirplaneGlyph.qml
  qml/HoldBar.qml
  qml/JourneysPage.qml
  qml/JourneyCard.qml
  qml/JourneyLegList.qml
  qml/JourneyLegPanel.qml
  qml/JourneyPage.qml
  qml/LegBar.qml
  qml/LoopMap.qml
  qml/NewJourneyPage.qml
  qml/MoneyPage.qml
  qml/RotationSection.qml
  qml/RouteMap.qml
  qml/TrackDot.qml
  qml/FlightCard.qml
  qml/FlightHeader.qml
  qml/InstrumentPanel.qml
  qml/Readout.qml
  qml/PreFlightPanel.qml
  qml/InFlightPanel.qml
  qml/Lamp.qml
  qml/FlipCard.qml
  qml/SteamGauge.qml
  qml/GaugeScale.qml
  qml/GaugeArc.qml
  qml/GaugeNeedle.qml
  qml/GaugeWindow.qml
  qml/SpeedGauge.qml
  qml/AltitudeGauge.qml
  qml/VsiGauge.qml
  qml/FuelGauge.qml
  qml/SecondaryButton.qml
  qml/TextInputField.qml
  qml/MoneyLines.qml
  qml/CloseFlightDialog.qml
  qml/ConfirmDialog.qml
  qml/DangerButton.qml
  qml/NotRecordingBanner.qml
  qml/FlightSummary.qml
  qml/ReplayWindow.qml
  qml/ReplayBar.qml
  qml/MoneyRing.qml
  qml/FlipBoard.qml
  qml/WorkingCard.qml
  qml/WorkingPanel.qml
  qml/MoneyCard.qml
  qml/SummaryMap.qml
  qml/ScoreCard.qml
  qml/ProgressCard.qml
  qml/DebriefPage.qml
  qml/ReviewCard.qml
  qml/ChecksCard.qml
  qml/RunwayDrawing.qml
  qml/LandingCard.qml
  qml/LoadCard.qml
  qml/PlanCard.qml
  qml/DispatchReport.qml
  qml/DispatchForm.qml
  qml/YourFlightPage.qml
  qml/DispatchReportPopup.qml
  qml/FlightBoardPage.qml
  qml/BoardSection.qml
  qml/BoardRow.qml
  qml/DarkTiles.qml
  qml/FleetMap.qml
  qml/SizeTestPage.qml)
foreach(_qml IN LISTS BLOCKTIME_QML_FILES)
  get_filename_component(_name "${_qml}" NAME)
  set_source_files_properties("${_qml}" PROPERTIES QT_RESOURCE_ALIAS "${_name}")
endforeach()
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
# The logo, for the sidebar: qrc:/qt/qml/BlockTime/blocktime.svg (Qt's svg image plugin is deployed already).
set_source_files_properties(icons/blocktime.svg PROPERTIES QT_RESOURCE_ALIAS blocktime.svg)

qt_add_executable(blocktime-app WIN32 src/app_main.cpp src/blocktime.rc)  # the .rc holds the icon
qt_add_qml_module(blocktime-app
  URI BlockTime
  VERSION 1.0
  QML_FILES ${BLOCKTIME_QML_FILES}
  RESOURCES icons/blocktime.svg
  SOURCES
    src/event_feed_model.h src/event_feed_model.cpp
    src/recorder_bridge.h src/recorder_bridge.cpp
    src/qml_hot_reload.h src/qml_hot_reload.cpp
    src/window_placement_win.h src/window_placement_win.cpp
    src/flight_list_model.h src/flight_list_model.cpp
    src/fleet_model.h src/fleet_model.cpp
    src/add_aircraft_model.h src/add_aircraft_model.cpp
    src/aircraft_model.h src/aircraft_model.cpp
    src/journey_list_model.h src/journey_list_model.cpp
    src/new_journey_model.h src/new_journey_model.cpp
    src/journey_page_model.h src/journey_page_model.cpp
    src/ledger_model.h src/ledger_model.cpp
    src/rotation_worker.h src/rotation_worker.cpp
    src/flight_board_model.h src/flight_board_model.cpp
    src/planner.h
    src/qt_planner.h src/qt_planner.cpp
    src/your_flight_model.h src/your_flight_model.cpp
    src/flight_source.h src/flight_source.cpp
    src/dispatch_model.h src/dispatch_model.cpp
    src/money_lines_qml.h src/money_lines_qml.cpp
    src/money_card_qml.h src/money_card_qml.cpp
    src/dashboard_header.h src/dashboard_header.cpp
    src/preflight_model.h src/preflight_model.cpp
    src/inflight_model.h src/inflight_model.cpp
    src/replay_planned_flight.h src/replay_planned_flight.cpp
    src/replay_session.h src/replay_session.cpp
    src/flight_watcher.h src/flight_watcher.cpp
    src/review_client.h
    src/review_writer.h src/review_writer.cpp
    src/claude_reviewer.h src/claude_reviewer.cpp)
target_link_libraries(blocktime-app PRIVATE blocktime-sim Qt6::Quick Qt6::QuickControls2 Qt6::Location Qt6::Positioning
  Qt6::Network)
set_target_properties(blocktime-app PROPERTIES OUTPUT_NAME BlockTime)  # BlockTime.exe (D-066)
# The C++ that qmlcachegen generates from our QML trips C4702 (unreachable code) inside Qt's qjsengine.h. It's raised
# by the optimizer, so /external:W0 can't hide it. Silence it for those generated files only.
foreach(_qml IN LISTS BLOCKTIME_QML_FILES)
  get_filename_component(_base "${_qml}" NAME_WE)
  set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/.rcc/qmlcache/blocktime-app_qml_${_base}_qml.cpp"
    TARGET_DIRECTORY blocktime-app PROPERTIES COMPILE_OPTIONS "/wd4702")
endforeach()
# Debug builds read QML from the source folder and reload it on save (D-055); release uses the compiled copy only.
target_compile_definitions(blocktime-app PRIVATE
  "$<$<CONFIG:Debug>:BLOCKTIME_QML_SOURCE_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/qml\">")

# Copy the Qt DLLs and QML plugins next to the exe, so it runs from the build folder without Qt on PATH (D-056).
# Position plugins are skipped: the app never reads a position source, and the NMEA one needs Qt SerialPort.
find_program(BLOCKTIME_WINDEPLOYQT windeployqt HINTS "${BLOCKTIME_QT_DIR}/bin" NO_DEFAULT_PATH REQUIRED)
add_custom_command(TARGET blocktime-app POST_BUILD
  COMMAND "${BLOCKTIME_WINDEPLOYQT}" --qmldir "${CMAKE_CURRENT_SOURCE_DIR}/qml" --no-translations
          --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime
          --skip-plugin-types position --verbose 0 "$<TARGET_FILE:blocktime-app>"
  COMMENT "windeployqt blocktime-app"
  VERBATIM)
# The supported aircraft (D-243) ship next to the exe: data\aircraft\*.yaml, refreshed on every build. Its own
# always-run target, not a POST_BUILD step: that runs only when the exe relinks, so a YAML-only change was missed.
# Emptied first, so a file deleted from data/aircraft (the 737-600, D-304) doesn't linger next to the exe.
add_custom_target(blocktime-aircraft-data ALL
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "$<TARGET_FILE_DIR:blocktime-app>/data/aircraft"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/data/aircraft"
          "$<TARGET_FILE_DIR:blocktime-app>/data/aircraft"
  COMMENT "Copy data/aircraft next to blocktime-app"
  VERBATIM)
add_dependencies(blocktime-aircraft-data blocktime-app)

# The debrief replay tool (docs/debrief.md section 8): the checks, the score and Claude's request for a flight in a
# saved event log, with the app's own code. A console app; it runs with the Qt DLLs windeployqt put next to the app.
qt_add_executable(blocktime-debrief src/debrief_main.cpp src/review_client.h src/claude_reviewer.h
  src/claude_reviewer.cpp)
target_link_libraries(blocktime-debrief PRIVATE blocktime-core Qt6::Core Qt6::Network)
add_dependencies(blocktime-debrief blocktime-app)

# Reads a SimBrief airframe screenshot with Claude, as Add Aircraft does (docs/fleet.md), and prints the values.
qt_add_executable(blocktime-airframe src/airframe_main.cpp src/review_client.h src/claude_reviewer.h
  src/claude_reviewer.cpp)
target_link_libraries(blocktime-airframe PRIVATE blocktime-core Qt6::Core Qt6::Network)
add_dependencies(blocktime-airframe blocktime-app)

# Tests for the Qt side (models and bridge, no QML). They run from the app's folder, so they use the Qt DLLs that
# windeployqt put there: the app is built first.
if(BLOCKTIME_BUILD_TESTS)
  qt_add_executable(blocktime-qt-tests
    tests/journey_page_model_test.cpp
    tests/no_crash_dialogs.cpp
    tests/qt_models_test.cpp
    tests/rotation_worker_test.cpp
    tests/flight_board_model_test.cpp
    src/rotation_worker.h src/rotation_worker.cpp
    src/flight_board_model.h src/flight_board_model.cpp
    src/event_feed_model.h src/event_feed_model.cpp
    src/recorder_bridge.h src/recorder_bridge.cpp
    src/flight_list_model.h src/flight_list_model.cpp
    src/fleet_model.h src/fleet_model.cpp
    src/add_aircraft_model.h src/add_aircraft_model.cpp
    src/aircraft_model.h src/aircraft_model.cpp
    src/journey_list_model.h src/journey_list_model.cpp
    src/new_journey_model.h src/new_journey_model.cpp
    src/journey_page_model.h src/journey_page_model.cpp
    src/ledger_model.h src/ledger_model.cpp
    src/planner.h
    src/your_flight_model.h src/your_flight_model.cpp
    src/flight_source.h src/flight_source.cpp
    src/dispatch_model.h src/dispatch_model.cpp
    src/money_lines_qml.h src/money_lines_qml.cpp
    src/money_card_qml.h src/money_card_qml.cpp
    src/dashboard_header.h src/dashboard_header.cpp
    src/preflight_model.h src/preflight_model.cpp
    src/inflight_model.h src/inflight_model.cpp
    src/replay_planned_flight.h src/replay_planned_flight.cpp
    src/replay_session.h src/replay_session.cpp
    src/flight_watcher.h src/flight_watcher.cpp
    src/review_client.h
    src/review_writer.h src/review_writer.cpp)
  target_link_libraries(blocktime-qt-tests PRIVATE blocktime-sim Qt6::Gui Qt6::Qml Qt6::Positioning Qt6::Network
    GTest::gtest_main)
  target_include_directories(blocktime-qt-tests PRIVATE tests)
  target_compile_definitions(blocktime-qt-tests PRIVATE BLOCKTIME_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  # qt_models_test.cpp is one large file past the default object section limit.
  target_compile_options(blocktime-qt-tests PRIVATE /bigobj)
  add_dependencies(blocktime-qt-tests blocktime-app)
  gtest_discover_tests(blocktime-qt-tests)
endif()
