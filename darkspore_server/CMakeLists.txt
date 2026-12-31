cmake_minimum_required(VERSION 3.20.4)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
# set(CMAKE_CXX_FLAGS_DEBUG "-fconcepts")
# set(CMAKE_CXX_FLAGS_MINSIZEREL "-fconcepts")
# set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-fconcepts")
# set(CMAKE_CXX_FLAGS_RELEASE "-fconcepts")

project(recap_server VERSION 0.7.2)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# CPM package manager setup
include(cmake/get_cpm.cmake)

file(GLOB_RECURSE RECAP_HEADERS "${CMAKE_CURRENT_LIST_DIR}/source/*.h")
file(GLOB_RECURSE RECAP_SOURCES "${CMAKE_CURRENT_LIST_DIR}/source/*.cpp")

add_definitions(-D_WIN32_WINNT=0x0601 -D_CRT_SECURE_NO_WARNINGS -DWIN32_LEAN_AND_MEAN -DNOMINMAX)
add_definitions(-DBOOST_NETWORK_ENABLE_HTTPS -DBOOST_ASIO_DISABLE_CONCEPTS)
add_definitions(-DRAPIDJSON_HAS_STDSTRING)
# Vectors start as zero instead of whatever was in memory, which reached the client as positions.
add_definitions(-DGLM_FORCE_CTOR_INIT)
add_definitions(-DSOL_STRINGS_ARE_NUMBERS=1 -DSOL_ALL_SAFETIES_ON=1 -DSOL_SAFE_FUNCTION=1 -DSOL_EXCEPTIONS_SAFE_PROPAGATION=1)

add_executable(recap_server ${RECAP_HEADERS} ${RECAP_SOURCES})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${RECAP_HEADERS} ${RECAP_SOURCES})
target_include_directories(recap_server PRIVATE source)
set_target_properties(recap_server PROPERTIES
    SOVERSION ${PROJECT_VERSION_MAJOR}
    VERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH})

if(MSVC)
    # /Z7 + /DEBUG give a .pdb for crash stacks without changing the optimised code;
    # /OPT:REF and /OPT:ICF keep the exe as small as a build without symbols.
    target_compile_options(recap_server PRIVATE /bigobj /Z7)
    set_target_properties(recap_server PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE /INCREMENTAL:NO /Brepro /DEBUG /OPT:REF /OPT:ICF")
    target_link_libraries(recap_server PRIVATE dbghelp)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

# Version info
include(cmake/version_info.cmake)
generate_version_header(
    OUTPUT_FILE "${CMAKE_CURRENT_SOURCE_DIR}/source/version.h"
    PREFIX "RECAP"
    MAJOR ${PROJECT_VERSION_MAJOR}
    MINOR ${PROJECT_VERSION_MINOR}
    PATCH ${PROJECT_VERSION_PATCH})
if(WIN32)
    get_target_property(TARGET_BINARY_DIR recap_server BINARY_DIR)
    set(version_output_file "${TARGET_BINARY_DIR}/version.rc")
    generate_version_resource(recap_server
        OUTPUT_FILE "${version_output_file}"
        NAME "Resurrection Capsule Server"
        FILENAME "recap_server.exe"
        MAJOR_VERSION ${PROJECT_VERSION_MAJOR}
        MINOR_VERSION ${PROJECT_VERSION_MINOR}
        PATCH_VERSION ${PROJECT_VERSION_PATCH})
    target_sources(recap_server PRIVATE ${version_output_file})
endif()

# Boost
set(BOOST_INCLUDE_LIBRARIES "asio;bind;regex;beast")
CPMAddPackage(
    NAME Boost
    VERSION 1.84.0
    URL https://github.com/boostorg/boost/releases/download/boost-1.84.0/boost-1.84.0.tar.xz
    URL_HASH SHA256=2e64e5d79a738d0fa6fb546c6e5c2bd28f88d268a2a080546f74e5ff98f29d0e
    OPTIONS "BOOST_ENABLE_CMAKE ON"
            "BOOST_RUNTIME_LINK shared")
target_link_libraries(recap_server PRIVATE boost_regex boost_asio boost_beast boost_bind)

# pugixml
CPMAddPackage("gh:zeux/pugixml@1.15")
target_link_libraries(recap_server PRIVATE pugixml)

# RapidJSON
CPMAddPackage(NAME rapidjson
    GIT_REPOSITORY https://github.com/Tencent/rapidjson.git
    GIT_TAG ebd87cb468fb4cb060b37e579718c4a4125416c1
    OPTIONS "RAPIDJSON_BUILD_EXAMPLES OFF"
            "RAPIDJSON_BUILD_TESTS OFF"
            "RAPIDJSON_BUILD_DOC OFF")
target_include_directories(recap_server PRIVATE "${rapidjson_SOURCE_DIR}/include")

# OpenSSL
if(MSVC)
    # OpenSSL's Configure reads CC. The Ninja generator leaves a forward-slash path there,
    # which cmd treats as a drive change, so nmake "runs" the compiler without compiling anything.
    set(ENV{CC} cl)
endif()
# The game speaks SSLv3 with RC4 and nothing newer. 3.5 is the last with both, and gets fixes until April 2030: 4.0 has no SSLv3 any more.
# The source first, with the checksum that openssl.org has published. openssl-cmake below would take whatever comes, and finds this one by its name.
CPMAddPackage(
    NAME openssl-source
    URL https://github.com/openssl/openssl/releases/download/openssl-3.5.10/openssl-3.5.10.tar.gz
    URL_HASH SHA256=809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03
    DOWNLOAD_ONLY YES)
CPMAddPackage(
    GIT_REPOSITORY https://github.com/jimmy-park/openssl-cmake.git
    GIT_TAG 9f0eb150763420789a38787554a839447ec5f88c
    OPTIONS "OPENSSL_TARGET_VERSION 3.5.10"
            "OPENSSL_ENABLE_PARALLEL OFF"
            "OPENSSL_BUILD_VERBOSE ON"
            "OPENSSL_CONFIGURE_OPTIONS enable-ssl3\\\\;enable-ssl3-method\\\\;enable-weak-ssl-ciphers\\\\;no-module"  # no-module: RC4 is built in, not a file beside the server
            "OPENSSL_CONFIGURE_VERBOSE ON")
target_link_libraries(recap_server PRIVATE OpenSSL::SSL OpenSSL::Crypto OpenSSL::applink)

# Lua
# The game's compiled scripts are Lua 5.1 bytecode, which only standard Lua 5.1 can run.
CPMAddPackage(
    NAME lua
    VERSION 5.1.5
    URL https://www.lua.org/ftp/lua-5.1.5.tar.gz
    URL_HASH SHA256=2640fc56a795f29d28ef15e13c34a47e223960b0240e8cb0a82d9b0738695333
    DOWNLOAD_ONLY YES)
if(lua_ADDED)
    file(GLOB LUA_SOURCES "${lua_SOURCE_DIR}/src/*.c")
    list(REMOVE_ITEM LUA_SOURCES
        "${lua_SOURCE_DIR}/src/lua.c"
        "${lua_SOURCE_DIR}/src/luac.c"
        "${lua_SOURCE_DIR}/src/print.c")
    add_library(lua STATIC ${LUA_SOURCES})
    target_include_directories(lua SYSTEM PUBLIC $<BUILD_INTERFACE:${lua_SOURCE_DIR}/src>)
    target_link_libraries(recap_server PRIVATE lua)
endif()

# Tests
CPMAddPackage(
    NAME doctest
    GITHUB_REPOSITORY doctest/doctest
    VERSION 2.4.11
    DOWNLOAD_ONLY YES)
add_executable(recap_tests
    tests/main.cpp
    tests/qosport_test.cpp
    tests/lastcast_test.cpp
    tests/scriptsource_test.cpp
    tests/scriptgaps_test.cpp
    tests/projectilesweep_test.cpp
    tests/lobarc_test.cpp
    tests/attributestack_test.cpp
    tests/attributelimits_test.cpp
    tests/markercomponents_test.cpp
    tests/modifiermanager_test.cpp
    tests/controlfatigue_test.cpp
    tests/crowd_test.cpp
    tests/combatevent_test.cpp
    tests/damageevents_test.cpp
    tests/actionevents_test.cpp
    tests/difficultytuning_test.cpp
    tests/gamerules_test.cpp
    tests/hordewaves_test.cpp
    tests/directorstate_test.cpp
    tests/objectives_test.cpp
    tests/campaign_test.cpp
    tests/jumpwatch_test.cpp
    tests/cashout_test.cpp
    tests/drops_test.cpp
    tests/hiddenweapons_test.cpp
    tests/abilityitems_test.cpp
    tests/databalance_test.cpp
    tests/playerlevels_test.cpp
    tests/itemstats_test.cpp
    tests/herogear_test.cpp
    tests/inventory_test.cpp
    tests/healing_test.cpp
    tests/heropictures_test.cpp
    tests/herolist_test.cpp
    tests/heronumber_test.cpp
    tests/chatguard_test.cpp
    tests/accountname_test.cpp
    tests/typedname_test.cpp
    tests/room_test.cpp
    tests/contacts_test.cpp
    tests/playerstats_test.cpp
    tests/leaderboard_test.cpp
    tests/profilepage_test.cpp
    tests/abilityscripts_test.cpp
    tests/heronumbers_test.cpp
    tests/itemstattext_test.cpp
    tests/authtoken_test.cpp
    tests/signintickets_test.cpp
    tests/launcherorder_test.cpp
    tests/accountchange_test.cpp
    tests/messagebuffer_test.cpp
    tests/scheduler_test.cpp
    tests/shipupgrades_test.cpp
    tests/shiplessons_test.cpp
    tests/gravityfield_test.cpp
    tests/approachside_test.cpp
    tests/bodysphere_test.cpp
    tests/bossmask_test.cpp
    tests/orbrules_test.cpp
    tests/hitreaction_test.cpp
    tests/hitdescription_test.cpp
    tests/levelevents_test.cpp
    tests/leveltrigger_test.cpp
    tests/teleporterroute_test.cpp
    tests/abilitycost_test.cpp
    tests/hitroll_test.cpp
    tests/squadsharing_test.cpp
    tests/attackerdamage_test.cpp
    tests/victimdamage_test.cpp
    tests/statshares_test.cpp
    tests/cooldowntable_test.cpp
    tests/gambitorder_test.cpp
    tests/magicnumbers_test.cpp
    tests/thinkclock_test.cpp
    tests/triggervolume_test.cpp
    tests/jumparc_test.cpp
    tests/orbit_test.cpp
    tests/recentdamage_test.cpp
    tests/suspicions_test.cpp
    tests/interactionuse_test.cpp
    tests/interactionwalk_test.cpp
    tests/testenemyring_test.cpp
    tests/devcommandline_test.cpp
    tests/castpursuit_test.cpp
    tests/pursuitreminder_test.cpp
    tests/pingqueue_test.cpp
    tests/attributemirror_test.cpp
    tests/facing_test.cpp
    tests/aiproperty_test.cpp
    tests/aitargeting_test.cpp
    tests/runningcasts_test.cpp
    tests/projectilepasslist_test.cpp
    tests/walktimer_test.cpp
    tests/effectlist_test.cpp
    tests/gamefile_test.cpp
    tests/spheresweep_test.cpp
    tests/levelgeometry_test.cpp
    tests/wirequaternion_test.cpp
    tests/projectilemotion_test.cpp
    tests/overdrive_test.cpp
    tests/featurelocks_test.cpp
    tests/simstep_test.cpp
    tests/levellayout_test.cpp
    tests/aiopening_test.cpp
    tests/aiphases_test.cpp
    tests/nearbyspot_test.cpp
    tests/stimuli_test.cpp
    tests/threatlist_test.cpp
    tests/navlayer_test.cpp
    tests/navigation_test.cpp
    tests/enemydirector_test.cpp
    tests/elites_test.cpp
    tests/spawnpoints_test.cpp
    tests/matchroster_test.cpp
    tests/botbrain_test.cpp
    tests/botgear_test.cpp
    tests/botsquad_test.cpp
    tests/arenareward_test.cpp
    tests/arenalimits_test.cpp
    tests/arenamessages_test.cpp
    tests/arenaround_test.cpp
    tests/arenascore_test.cpp
    tests/arenastarts_test.cpp
    tests/arenatally_test.cpp
    tests/arenateams_test.cpp
    tests/countdown_test.cpp
    tests/levelports_test.cpp
    tests/log_test.cpp
    tests/levelpeer_test.cpp
    tests/parties_test.cpp
    tests/tdf_test.cpp
    tests/partysteps_test.cpp
    tests/partystrength_test.cpp
    source/game/matchroster.cpp
    source/raknet/arenamessages.cpp
    source/game/botbrain.cpp
    source/game/botgear.cpp
    source/game/botsquad.cpp
    source/game/arenareward.cpp
    source/game/ownedpart.cpp
    source/game/arenalimits.cpp
    source/game/arenaround.cpp
    source/game/arenascore.cpp
    source/game/arenastarts.cpp
    source/game/arenatally.cpp
    source/game/arenateams.cpp
    source/game/countdown.cpp
    source/game/levelports.cpp
    source/game/partysteps.cpp
    source/game/partystrength.cpp
    source/game/scriptsource.cpp
    source/game/abilityscripts.cpp
    source/game/heronumbers.cpp
    source/game/itemstattext.cpp
    source/game/playerlevels.cpp
    source/game/itemstats.cpp
    source/game/itemvalues.cpp
    source/game/herogear.cpp
    source/game/itempowers.cpp
    source/sporenet/part.cpp
    source/sporenet/vendor.cpp
    source/sporenet/herolook.cpp
    source/sporenet/heropictures.cpp
    source/sporenet/herolist.cpp
    source/blaze/chatguard.cpp
    source/sporenet/accountname.cpp
    source/sporenet/typedname.cpp
    source/sporenet/room.cpp
    source/sporenet/contacts.cpp
    source/sporenet/playerstats.cpp
    source/sporenet/leaderboard.cpp
    source/sporenet/profilepage.cpp
    source/sporenet/authtoken.cpp
    source/sporenet/signintickets.cpp
    source/launcherorder.cpp
    source/sporenet/accountchange.cpp
    source/blaze/messagebuffer.cpp
    source/blaze/functions.cpp
    source/blaze/parties.cpp
    source/blaze/requestfields.cpp
    source/blaze/tdf.cpp
    source/databuffer.cpp
    source/scheduler.cpp
    source/sporenet/shipupgrades.cpp
    source/sporenet/squad.cpp
    source/utils/log.cpp
    source/utils/functions.cpp
    source/utils/json.cpp
    source/game/scriptgaps.cpp
    source/game/projectilesweep.cpp
    source/game/lobarc.cpp
    source/game/attributestack.cpp
    source/game/attributelimits.cpp
    source/game/modifiermanager.cpp
    source/game/controlfatigue.cpp
    source/game/crowd.cpp
    source/game/abilityevent.cpp
    source/game/combatevent.cpp
    source/game/damageevents.cpp
    source/game/actionevents.cpp
    source/game/difficultytuning.cpp
    source/game/abilitycost.cpp
    source/game/healing.cpp
    source/game/hitroll.cpp
    source/game/squadsharing.cpp
    source/game/attackerdamage.cpp
    source/game/victimdamage.cpp
    source/game/magicnumbers.cpp
    source/game/statshares.cpp
    source/game/cooldowntable.cpp
    source/game/thinkclock.cpp
    source/game/triggeroccupancy.cpp
    source/game/bodysphere.cpp
    source/game/bossmask.cpp
    source/game/triggerarea.cpp
    source/game/jumparc.cpp
    source/game/orbit.cpp
    source/game/recentdamage.cpp
    source/game/suspicions.cpp
    source/game/interactionuse.cpp
    source/game/interactionwalk.cpp
    source/game/testenemyring.cpp
    source/game/devcommandline.cpp
    source/game/castpursuit.cpp
    source/raknet/pursuitreminder.cpp
    source/raknet/pingqueue.cpp
    source/raknet/levelpeer.cpp
    source/game/attributemirror.cpp
    source/game/facing.cpp
    source/game/aiproperty.cpp
    source/game/aitargeting.cpp
    source/game/runningcasts.cpp
    source/game/projectilepasslist.cpp
    source/game/walktimer.cpp
    source/game/effectlist.cpp
    source/game/gamefile.cpp
    source/game/boxentry.cpp
    source/game/spheresweep.cpp
    source/game/levelgeometry.cpp
    source/game/projectilemotion.cpp
    source/game/overdrive.cpp
    source/game/featurelocks.cpp
    source/game/levellayout.cpp
    source/game/aiopening.cpp
    source/game/aiphases.cpp
    source/game/nearbyspot.cpp
    source/game/stimuli.cpp
    source/game/threatlist.cpp
    source/game/navlayer.cpp
    source/game/navmesh.cpp
    source/game/navigation.cpp
    source/game/detour.cpp
    source/game/obstacles.cpp
    source/game/enemyroster.cpp
    source/game/enemygroup.cpp
    source/game/enemydirector.cpp
    source/game/elites.cpp
    source/game/spawnpoints.cpp
    source/game/directortuning.cpp
    source/game/hordewaves.cpp
    source/game/directorstate.cpp
    source/game/gamerules.cpp
    source/game/config.cpp
    source/game/objectives.cpp
    source/game/campaign.cpp
    source/game/jumpwatch.cpp
    source/game/cashoutrules.cpp
    source/game/chainrun.cpp
    source/game/gravityfield.cpp
    source/game/hiddenweapons.cpp
    source/game/abilityitems.cpp
    source/game/databalance.cpp
    source/game/itemroller.cpp
    source/game/itemlevel.cpp
    source/game/dropodds.cpp
    source/game/crystaltable.cpp
    source/game/crystalgrid.cpp
    source/game/approachside.cpp
    source/game/hitreaction.cpp
    source/game/orbrules.cpp
    source/game/dropring.cpp
    source/game/hitdescription.cpp
    source/game/levelevents.cpp
    source/game/leveltrigger.cpp
    source/game/teleporterroute.cpp
    source/game/markercomponents.cpp)
target_include_directories(recap_tests PRIVATE source ${doctest_SOURCE_DIR} "${rapidjson_SOURCE_DIR}/include")
target_link_libraries(recap_tests PRIVATE lua pugixml OpenSSL::Crypto)

# Sol
CPMAddPackage("gh:ThePhD/sol2@3.3.1")
target_link_libraries(recap_server PRIVATE sol2)

# GLM
CPMAddPackage(
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 8b94f970d9666f77f4400103e31aaa4a79a7edef)
target_link_libraries(recap_server PRIVATE glm::glm)
target_link_libraries(recap_tests PRIVATE glm::glm)

# cpp-base64
CPMAddPackage(
    NAME cpp_base64
    GIT_REPOSITORY https://github.com/ReneNyffenegger/cpp-base64.git
    GIT_TAG V2.rc.08
    DOWNLOAD_ONLY YES)
if(cpp_base64_ADDED)
    FILE(GLOB cpp_base64_sources ${cpp_base64_SOURCE_DIR}/*.cpp)
    list(REMOVE_ITEM cpp_base64_sources "${cpp_base64_SOURCE_DIR}/test.cpp"
                                        "${cpp_base64_SOURCE_DIR}/test-google.cpp")
    add_library(cpp_base64 STATIC ${cpp_base64_sources})
    target_include_directories(cpp_base64 PUBLIC $<BUILD_INTERFACE:${cpp_base64_SOURCE_DIR}>)
    target_link_libraries(recap_server PRIVATE cpp_base64)
endif()

# lodepng
CPMAddPackage(
    NAME lodepng
    GIT_REPOSITORY https://github.com/lvandeve/lodepng.git
    GIT_TAG 0b1d9ccfc2093e5d6620cd9a11d03ee6ff6705f5
    DOWNLOAD_ONLY YES)
if(lodepng_ADDED)
    FILE(GLOB lodepng_sources ${lodepng_SOURCE_DIR}/*.cpp)
    list(REMOVE_ITEM lodepng_sources "${lodepng_SOURCE_DIR}/lodepng_benchmark.cpp"
                                     "${lodepng_SOURCE_DIR}/lodepng_fuzzer.cpp"
                                     "${lodepng_SOURCE_DIR}/lodepng_unittest.cpp")
    add_library(lodepng STATIC ${lodepng_sources})
    target_include_directories(lodepng PUBLIC $<BUILD_INTERFACE:${lodepng_SOURCE_DIR}>)
    target_link_libraries(recap_server PRIVATE lodepng)
endif()

# RakNet
CPMAddPackage(
    NAME raknet
    VERSION 3.902
    URL https://web.archive.org/web/2020id_/http://www.jenkinssoftware.com/raknet/downloads/RakNet-3.902.zip
    URL_HASH SHA256=8c45d0c25a77ef095e060bcbbc01e198eb98a7a1f713fdf067bfe01a919e4274
    DOWNLOAD_ONLY YES)
if(raknet_ADDED)
    # Apply patches
    set(RAKNET_PATCH "${CMAKE_CURRENT_LIST_DIR}/cmake/patches/RakNet-3.902.patch")
    execute_process(COMMAND git init WORKING_DIRECTORY ${raknet_SOURCE_DIR})
    execute_process(COMMAND git apply --ignore-whitespace --verbose ${RAKNET_PATCH} WORKING_DIRECTORY ${raknet_SOURCE_DIR})
    # Apart from the first, which is refused as a whole where it has been applied already. Without this one the server must not be built.
    set(RAKNET_LIMITS "${CMAKE_CURRENT_LIST_DIR}/cmake/patches/RakNet-3.902-limits.patch")
    execute_process(COMMAND git apply --ignore-whitespace ${RAKNET_LIMITS} WORKING_DIRECTORY ${raknet_SOURCE_DIR} ERROR_QUIET)
    file(STRINGS "${raknet_SOURCE_DIR}/Source/ReliabilityLayer.cpp" RAKNET_HAS_LIMITS REGEX "MOST_SPLIT_PACKETS=")
    if(NOT RAKNET_HAS_LIMITS)
        message(FATAL_ERROR "RakNet-3.902-limits.patch was not applied to ${raknet_SOURCE_DIR}")
    endif()
    # It has room for ten addresses of this computer, and wrote on behind them where there are more, such as with many Docker networks
    execute_process(COMMAND git apply --ignore-whitespace "${CMAKE_CURRENT_LIST_DIR}/cmake/patches/RakNet-3.902-addresses.patch" WORKING_DIRECTORY ${raknet_SOURCE_DIR} ERROR_QUIET)
    file(STRINGS "${raknet_SOURCE_DIR}/Source/SocketLayer.cpp" RAKNET_COUNTS_ADDRESSES REGEX "ifa != NULL && idx < MAXIMUM_NUMBER_OF_INTERNAL_IDS")
    if(NOT RAKNET_COUNTS_ADDRESSES)
        message(FATAL_ERROR "RakNet-3.902-addresses.patch was not applied to ${raknet_SOURCE_DIR}")
    endif()
    set(RAKNET_BUILD_SHARED OFF)
    set(RAKNET_BUILD_STATIC ON)
    add_subdirectory(${raknet_SOURCE_DIR} ${raknet_BINARY_DIR})
    target_link_libraries(recap_server PRIVATE RakNetStatic)
    target_link_libraries(recap_tests PRIVATE RakNetStatic boost_asio)
endif()

include(GNUInstallDirs)
install(TARGETS recap_server
    EXPORT recap-targets
    RUNTIME
        DESTINATION ${CMAKE_INSTALL_BINDIR}
    COMPONENT
        recap_server)

if (UNIX AND NOT APPLE)
    foreach(SIZE 16 32 48 64 128 256)
        install(FILES res/icon/phylum_${SIZE}x${SIZE}.png
            DESTINATION share/icons/hicolor/${SIZE}x${SIZE}/apps
            RENAME com.resurrectioncapsule.server.png
            COMPONENT recap_server)
    endforeach()

    install(FILES res/com.resurrectioncapsule.server.desktop
        DESTINATION share/applications
        COMPONENT recap_server)
elseif(APPLE)
    install(TARGETS recap_server
        BUNDLE DESTINATION "Applications"
        COMPONENT recap_server)
endif()
