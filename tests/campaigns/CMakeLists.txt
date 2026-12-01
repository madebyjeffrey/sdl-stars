cmake_minimum_required(VERSION 3.23)
project(StarsCampaigns LANGUAGES NONE)

find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter)
enable_testing()
get_filename_component(STARS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

set(STARS_BUILD "" CACHE PATH "Build directory of a campaign-capable SDL checkout")
if(NOT STARS_BUILD)
    message(FATAL_ERROR "Set STARS_BUILD to a campaign-capable SDL build. See tests/campaigns/README.md.")
endif()

if(CMAKE_HOST_WIN32)
    set(exe_suffix ".exe")
endif()
set(STARS_HOST "${STARS_BUILD}/bin/stars-host${exe_suffix}" CACHE FILEPATH "Headless host with native save conversion")
set(STARS_DESKTOP "${STARS_BUILD}/bin/stars-sdl${exe_suffix}" CACHE FILEPATH "SDL client built with its test driver")
set(STARS_BATTLE_LAB "${STARS_BUILD}/bin/stars-battle-lab${exe_suffix}" CACHE FILEPATH "Battle Lab built with its test driver")
set(STARS_TUTORIAL "${STARS_BUILD}/bin/stars-native-tutorial${exe_suffix}" CACHE FILEPATH "Native tutorial test executable")
set(STARS_SAVE_CLI "${STARS_ROOT}/dist/stars-save${exe_suffix}" CACHE FILEPATH "Standalone save comparison CLI")
set(STARS_ENDURANCE_THROUGH "2000" CACHE STRING "Last turn of the long-running endurance worlds")
if(NOT STARS_ENDURANCE_THROUGH MATCHES "^[1-9][0-9]*$" OR STARS_ENDURANCE_THROUGH GREATER 2000)
    message(FATAL_ERROR "STARS_ENDURANCE_THROUGH must be between 1 and 2000.")
endif()

foreach(input STARS_HOST STARS_DESKTOP STARS_BATTLE_LAB STARS_TUTORIAL STARS_SAVE_CLI)
    if(NOT EXISTS "${${input}}")
        message(FATAL_ERROR "${input} points to missing executable '${${input}}'.")
    endif()
endforeach()

foreach(scenario workflow definitions score_victory freight_cycle fleet_gift gate_transit rejects batch conditional_batch report_orders report_exact_load report_percent report_fuel_wait)
    add_test(NAME host_cli_${scenario} COMMAND "${Python3_EXECUTABLE}"
        "${STARS_ROOT}/tests/scaffold/host_workflows.py" "${STARS_HOST}" ${scenario})
    set_tests_properties(host_cli_${scenario} PROPERTIES LABELS "host-workflow" TIMEOUT 90)
endforeach()
set_property(TEST host_cli_workflow host_cli_batch host_cli_conditional_batch
    host_cli_score_victory host_cli_freight_cycle host_cli_fleet_gift host_cli_gate_transit APPEND PROPERTY LABELS player-campaign)
foreach(scenario minefield_campaign colony_landing salvage_recovery orbital_terraform remote_mining)
    add_test(NAME host_cli_${scenario} COMMAND "${Python3_EXECUTABLE}"
        "${STARS_ROOT}/tests/scaffold/${scenario}.py" "${STARS_HOST}")
    set_tests_properties(host_cli_${scenario} PROPERTIES LABELS "host-workflow;player-campaign" TIMEOUT 90)
endforeach()
function(add_turn_campaigns script)
    foreach(scenario IN LISTS ARGN)
        add_test(NAME host_cli_turn_${scenario} COMMAND "${Python3_EXECUTABLE}"
            "${STARS_ROOT}/tests/scaffold/${script}.py" "${STARS_HOST}" ${scenario})
        set_tests_properties(host_cli_turn_${scenario} PROPERTIES LABELS "host-workflow;player-campaign;${script}" TIMEOUT 90)
    endforeach()
endfunction()
add_turn_campaigns(turn_campaigns fuel_policy optimal_pickup cargo_policy freight_relay named_supplier_wait
    orbital_depot wormhole_roundtrip convoy_follow long_convoy_follow pursuit_boundaries removed_mine_waypoint
    fleet_tasks gate_network scanner_theft
    bulk_freight bulk_threshold deep_space_jumpgate engine_hazards fuel_generator)
add_turn_campaigns(turn_industry packet_launch packet_arrival packet_terraform packet_notices fleet_repair
    colony_rebuild passenger_growth recycling ground_assault orbital_bombing crowded_shipyard starbase_refits shipyard_notices
    terraform_queue standing_production research_limit random_events production_queue_boundaries packet_launch_identity
    research_unlock_notices crowded_shipyard_selection routed_construction elimination_score)
add_turn_campaigns(turn_specialist colony_templates mine_schedule mine_notices minefield_corridor_limits mine_detonation gift_capacity
    packet_immunity route_handoff contested_settlement settlement_casualties mystery_trader_offers
    minefield_collision_edges mine_sweep_diplomacy mine_sweep_power_limit packet_impact_edges packet_overcrowded_impact)
add_turn_campaigns(turn_readiness submission_receipts draft_submission foreign_submission elimination_receipt
    eliminated_submission generation_recovery generation_player_limits backup_rotation backup_permissions publication_file_limit)
set_tests_properties(host_cli_turn_backup_permissions host_cli_turn_publication_file_limit PROPERTIES SKIP_RETURN_CODE 77)
# Allow the 700-turn fixture setup and the rollback checks that follow.
set_tests_properties(host_cli_turn_publication_file_limit PROPERTIES TIMEOUT 600)
add_turn_campaigns(waypoint_resolution depleted_fleets colony_equipment miner_rendezvous merge_targets
    gift_recipients orbital_suppliers mined_cargo_balance freight_constraints field_capacity last_field_slot
    retired_supplier tanker_release tanker_shortfall fuel_and_dunnage delayed_salvage trader_recycling
    battle_orders battle_delay_notice mining_fuel dispatch_ledger dispatch_amount scout_recycling
    merge_after_departure dispatch_after_resupply inhabited_mining scrap_capacity landing_capacity
    dispatch_target_boundaries vanished_waypoint_targets optimal_fuel_boundaries replayed_colonist_landings)

foreach(scenario campaign_archive turn_recovery race_versions)
    add_test(NAME ui_harness_${scenario} COMMAND "${Python3_EXECUTABLE}"
        "${STARS_ROOT}/tests/ui/${scenario}.py" "${STARS_DESKTOP}")
    set_tests_properties(ui_harness_${scenario} PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
endforeach()
add_test(NAME desktop_turn_batch COMMAND "${Python3_EXECUTABLE}" "${STARS_ROOT}/tests/scaffold/turn_batch.py"
    "${STARS_HOST}" "${STARS_DESKTOP}")
set_tests_properties(desktop_turn_batch PROPERTIES LABELS "host-workflow;player-campaign" TIMEOUT 120)
foreach(destination fixed moving)
    add_test(NAME ui_harness_waypoint_${destination} COMMAND "${Python3_EXECUTABLE}"
        "${STARS_ROOT}/tests/ui/waypoint_target.py" "${STARS_DESKTOP}" "${STARS_HOST}" ${destination})
    set_tests_properties(ui_harness_waypoint_${destination} PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
endforeach()
foreach(scenario convoy allied_supplies minefield_orders missed_turn battle_plan_orders salvage_pickup)
    add_test(NAME ui_harness_campaign_${scenario} COMMAND "${Python3_EXECUTABLE}"
        "${STARS_ROOT}/tests/ui/${scenario}.py" "${STARS_DESKTOP}" "${STARS_HOST}")
    set_tests_properties(ui_harness_campaign_${scenario} PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
endforeach()
add_test(NAME ui_harness_campaign_battle_plan_keyboard COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/battle_plan_orders.py" "${STARS_DESKTOP}" "${STARS_HOST}" --keyboard)
set_tests_properties(ui_harness_campaign_battle_plan_keyboard PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
add_test(NAME ui_harness_campaign_endurance_player COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/endurance_player.py" "${STARS_DESKTOP}" "${STARS_HOST}")
add_test(NAME ui_harness_exchange COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/exchange.py" "${STARS_DESKTOP}" "${STARS_HOST}")
add_test(NAME ui_harness_exchange_inbox COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/exchange.py" "${STARS_DESKTOP}" "${STARS_HOST}" --read-inbox)
add_test(NAME ui_harness_exchange_second_year COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/exchange.py" "${STARS_DESKTOP}" "${STARS_HOST}" --second-year)
add_test(NAME ui_harness_exchange_auto_host COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/exchange.py" "${STARS_DESKTOP}" "${STARS_HOST}" --auto-host)
add_test(NAME ui_harness_transport_presets COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/exchange.py" "${STARS_DESKTOP}" "${STARS_HOST}" --transport)
add_test(NAME ui_harness_construction COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/exchange.py" "${STARS_DESKTOP}" "${STARS_HOST}" --construction)
add_test(NAME ui_harness_retire_design COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/exchange.py" "${STARS_DESKTOP}" "${STARS_HOST}" --retire-design)
set_tests_properties(ui_harness_retire_design PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
add_test(NAME ui_harness_interrupted_construction COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/exchange.py" "${STARS_DESKTOP}" "${STARS_HOST}" --interrupted)
add_test(NAME ui_harness_routed_construction COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/exchange.py" "${STARS_DESKTOP}" "${STARS_HOST}" --routed)
add_test(NAME ui_harness_route COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/exchange.py" "${STARS_DESKTOP}" "${STARS_HOST}" --route)
add_test(NAME ui_harness_exchange_stale_year COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/exchange.py" "${STARS_DESKTOP}" "${STARS_HOST}" --stale-year)
add_test(NAME ui_harness_orders_export_recovery COMMAND "${Python3_EXECUTABLE}"
    "${STARS_ROOT}/tests/ui/orders_export_recovery.py" "${STARS_DESKTOP}" "${STARS_HOST}")
set_tests_properties(ui_harness_orders_export_recovery PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
set_tests_properties(ui_harness_campaign_endurance_player ui_harness_exchange ui_harness_exchange_auto_host ui_harness_construction ui_harness_interrupted_construction ui_harness_routed_construction ui_harness_transport_presets ui_harness_route ui_harness_exchange_stale_year ui_harness_exchange_second_year ui_harness_exchange_inbox PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 120)
foreach(mode planets fleets contacts battles replay technology scores score_chart colony scanner layout survey reorganize research designer middle_ruler transfer exchange_ships exchange_cargo)
    add_test(NAME ui_harness_campaign_${mode} COMMAND "${Python3_EXECUTABLE}"
        "${STARS_ROOT}/tests/ui/campaign.py" "${STARS_DESKTOP}" "${STARS_HOST}" ${mode})
    set_tests_properties(ui_harness_campaign_${mode} PROPERTIES LABELS "client;ui-harness;player-campaign" TIMEOUT 180)
endforeach()
foreach(scenario library host game multiplayer battlelab battlelab_pairs map_reports save_formats tutorial_assisted race_design custom_race_campaign)
    if(scenario MATCHES "^battlelab")
        set(client "${STARS_BATTLE_LAB}")
    else()
        set(client "${STARS_DESKTOP}")
    endif()
    add_test(NAME ui_harness_${scenario} COMMAND "${Python3_EXECUTABLE}"
        "${STARS_ROOT}/tests/ui/scenarios.py" "${client}" ${scenario})
    set_tests_properties(ui_harness_${scenario} PROPERTIES LABELS "client;ui-harness" TIMEOUT 90)
endforeach()
set_property(TEST ui_harness_game ui_harness_multiplayer ui_harness_map_reports ui_harness_save_formats
    ui_harness_tutorial_assisted ui_harness_custom_race_campaign APPEND PROPERTY LABELS player-campaign)

foreach(test_name IN ITEMS smoke merge-cycle stargate-cycle)
    add_test(NAME native_tutorial_${test_name} COMMAND "${Python3_EXECUTABLE}"
        "${STARS_ROOT}/tests/ui/native_tutorial.py" "${STARS_TUTORIAL}"
        "${CMAKE_CURRENT_BINARY_DIR}/tutorial-${test_name}" "${test_name}")
    set_tests_properties(native_tutorial_${test_name} PROPERTIES LABELS "tutorial" TIMEOUT 1510 RUN_SERIAL TRUE)
    if(NOT test_name STREQUAL "smoke")
        set_property(TEST native_tutorial_${test_name} APPEND PROPERTY LABELS player-campaign)
    endif()
endforeach()

foreach(world IN ITEMS accelerated alliances dense contested frontier league)
    add_test(NAME seeded_world_${world} COMMAND "${Python3_EXECUTABLE}"
        "${STARS_ROOT}/tests/scaffold/turn_workflows.py" "${STARS_HOST}" "${STARS_DESKTOP}"
        "${STARS_SAVE_CLI}" "${world}")
    set_tests_properties(seeded_world_${world} PROPERTIES LABELS "seeded-world" TIMEOUT 900)
endforeach()

# The league runs six paired checkpoints for 16 players, up to turn 200.
set_tests_properties(seeded_world_league PROPERTIES TIMEOUT 1800)

function(add_endurance name)
    add_test(NAME endurance_${name} COMMAND "${Python3_EXECUTABLE}"
        "${STARS_ROOT}/tests/scaffold/endurance.py" "${STARS_HOST}" "${STARS_DESKTOP}"
        "${STARS_SAVE_CLI}" ${ARGN})
    set_tests_properties(endurance_${name} PROPERTIES LABELS "endurance" TIMEOUT 7200 PROCESSORS 2)
endfunction()

foreach(mode IN ITEMS allied competitive stewardship)
    add_endurance("${mode}" --mode "${mode}" --through "${STARS_ENDURANCE_THROUGH}")
endforeach()
set(easy_packets_through 250)
if(STARS_ENDURANCE_THROUGH LESS easy_packets_through)
    set(easy_packets_through "${STARS_ENDURANCE_THROUGH}")
endif()
add_endurance(easy_packets --mode allied --easy-packets --through "${easy_packets_through}")
add_endurance(replay100 --mode replay --replay-from 100 --through 101)
add_endurance(replay169 --mode replay --replay-from 169 --through 170 --replay-runs 8)

get_property(campaign_tests DIRECTORY PROPERTY TESTS)
set_property(TEST ${campaign_tests} APPEND PROPERTY ENVIRONMENT
    "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy;STARS_SDL_RENDERER=software;STARS_FILE_DIALOG_BACKEND=compat")
