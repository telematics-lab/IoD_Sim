find_package(ZLIB REQUIRED)
find_package(LibXml2 REQUIRED)

# For apple users that installs libarchive via homebrew
if(APPLE)
    list(APPEND CMAKE_PREFIX_PATH "/opt/homebrew/opt/libarchive")
endif()

find_package(LibArchive REQUIRED)


include_directories(${LIBXML2_INCLUDE_DIR})
# rapidyyjson provides the RapidJSON 1.1.0 API on top of yyjson. Only its
# headers are used, so the checkout is populated without configuring its CMake
# project: SOURCE_SUBDIR names a directory that holds no CMakeLists.txt, which
# makes FetchContent skip the add_subdirectory() step. Bump GIT_TAG to update
# the library.
#
# Its rapidyyjson::rapidyyjson INTERFACE target is deliberately left out of the
# build: ns-3 recompiles every module as an OBJECT library for the static and
# monolib builds and copies only the directory-level INCLUDE_DIRECTORIES onto
# it, so an include path carried by a target usage requirement never reaches
# that compilation. The include directory is therefore declared here, like
# libxml2's above, and yyjson is linked as a plain library path (see below).
include(FetchContent)
FetchContent_Declare(
  rapidyyjson
  GIT_REPOSITORY https://github.com/domysh/rapidyyjson.git
  GIT_TAG a3c436f726c34319a9a8102e51e1190963c8f551
  SOURCE_SUBDIR headers-only-no-cmake-project
)
FetchContent_MakeAvailable(rapidyyjson)

include_directories(${rapidyyjson_SOURCE_DIR}/include)

# iodsim's own public headers include <rapidyyjson/...>, so install them too.
install(DIRECTORY ${rapidyyjson_SOURCE_DIR}/include/rapidyyjson
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
include_directories(${LibArchive_INCLUDE_DIRS})

option(ENABLE_CLI_COMMANDS "Enable execution of CLI commands from the simulation code" ON)

if(ENABLE_CLI_COMMANDS)
    add_compile_definitions(ENABLE_CLI_COMMANDS)
endif()

set(source_files
  application/drone-client-application.cc
  application/drone-communications.cc
  application/drone-server-application.cc
  application/nat-application.cc
  application/random-udp-application.cc
  application/tcp-client-server-application.cc
  application/tcp-echo-server-application.cc
  application/tcp-storage-client-application.cc
  application/tcp-stub-client-application.cc
  application/udp-echo-client-application.cc
  configuration/base/double-vector.cc
  configuration/base/int-vector.cc
  configuration/base/model-configuration-matrix.cc
  configuration/base/model-configuration-vector.cc
  configuration/base/model-configuration.cc
  configuration/base/str-vec.cc
  command-helper/constellation-expander.cc
  command-helper/trace-expander.cc
  command-helper/json-importer.cc
  configuration/helper/drone-energy-model-helper.cc
  configuration/helper/entity-configuration-helper.cc
  configuration/helper/ipv4-simulation-helper.cc
  configuration/helper/lte-phy-simulation-helper.cc
  configuration/helper/nr-phy-simulation-helper.cc
  configuration/helper/lte-setup-helper.cc
  configuration/helper/mac-layer-configuration-helper.cc
  configuration/helper/mobility-factory-helper.cc
  configuration/helper/model-configuration-helper.cc
  configuration/helper/network-layer-configuration-helper.cc
  configuration/helper/null-ntn-demo-mac-layer-simulation-helper.cc
  configuration/helper/phy-layer-configuration-helper.cc
  configuration/helper/remote-configuration-helper.cc
  configuration/helper/scenario-configuration-helper.cc
  configuration/helper/three-gpp-phy-simulation-helper.cc
  configuration/helper/wifi-mac-factory-helper.cc
  configuration/helper/wifi-mac-simulation-helper.cc
  configuration/helper/wifi-phy-factory-helper.cc
  configuration/helper/wifi-phy-simulation-helper.cc
  configuration/entity-configuration.cc
  configuration/ipv4-network-layer-configuration.cc
  configuration/lte-bearer-configuration.cc
  configuration/nr-qos-flow-configuration.cc
  configuration/lte-netdevice-configuration.cc
  configuration/nr-netdevice-configuration.cc
  configuration/lte-phy-layer-configuration.cc
  configuration/nr-phy-layer-configuration.cc
  configuration/none-phy-layer-configuration.cc
  configuration/mac-layer-configuration.cc
  configuration/mobility-model-configuration.cc
  configuration/netdevice-configuration.cc
  configuration/network-layer-configuration.cc
  configuration/null-ntn-demo-mac-layer-configuration.cc
  configuration/phy-layer-configuration.cc
  configuration/remote-configuration.cc
  configuration/three-gpp-phy-layer-configuration.cc
  configuration/wifi-mac-layer-configuration.cc
  configuration/wifi-netdevice-configuration.cc
  configuration/wifi-phy-layer-configuration.cc
  entity/drone-container.cc
  entity/drone-energy-model.cc
  entity/drone-list.cc
  entity/drone.cc
  entity/remote-list.cc
  entity/zsp-list.cc
  entity/leo-sat-list.cc
  helper/app-statistics-helper.cc
  helper/earth-occlusion-spectrum-filter.cc
  helper/nr-same-role-spectrum-filter.cc
  helper/debug-helper.h
  helper/three-dimensional-rem-helper.cc
  helper/nr-radio-geo-environment-map-helper.cc
  helper/nr-sinr-distance-handover-algorithm.cc
  helper/nr-location-handover-algorithm.cc
  irs/patch-configurator/defined-patch-configurator.cc
  irs/patch-configurator/patch-configurator.cc
  irs/serving-configurator/defined-serving-configurator.cc
  irs/serving-configurator/periodic-serving-configurator.cc
  irs/serving-configurator/random-serving-configurator.cc
  irs/serving-configurator/serving-configurator.cc
  irs/irs-assisted-spectrum-channel.cc
  irs/irs-list.cc
  irs/irs-patch.cc
  irs/irs.cc
  mobility/constant-acceleration/constant-acceleration-drone-mobility-model.cc
  mobility/constant-acceleration/constant-acceleration-flight.cc
  mobility/constant-acceleration/constant-acceleration-param.cc
  mobility/parametric-speed/parametric-speed-drone-mobility-model.cc
  mobility/parametric-speed/parametric-speed-flight.cc
  mobility/parametric-speed/parametric-speed-param.cc
  mobility/curve-point.cc
  mobility/curve.cc
  mobility/flight-plan.cc
  mobility/planner.cc
  mobility/proto-point.cc
  peripheral/drone-peripheral-container.cc
  peripheral/drone-peripheral.cc
  peripheral/input-peripheral.cc
  peripheral/storage-peripheral.cc
  report/drone-control-layer.cc
  report/ipv4-layer.cc
  report/lte-ue-phy-layer.cc
  report/protocol-layer.cc
  report/report-container.cc
  report/report-data-stats.cc
  report/report-default-iterator.h
  report/report-drone.cc
  report/report-entity.cc
  report/report-helper.cc
  report/report-location.cc
  report/report-peripheral.cc
  report/report-protocol-stack.cc
  report/report-remote.cc
  report/report-simulation.cc
  report/report-transfer.cc
  report/report-world.cc
  report/report-zsp.cc
  report/report.cc
  report/simulation-duration.cc
  report/transfer-direction.cc
  report/wifi-inspector.cc
  report/wifi-mac-layer.cc
  report/wifi-phy-layer.cc
  world/interest-region-container.cc
  world/interest-region.cc
  mobility/trace-reader.cc
  mobility/trace-based-mobility-model.cc
  scenario-core.cc 
  scenario-phy.cc 
  scenario-mac.cc 
  scenario-network.cc 
  scenario-entities.cc 
  scenario-mobility.cc 
  scenario-link.cc
)

set(header_files
  application/drone-client-application.h
  application/drone-communications.h
  application/drone-server-application.h
  application/nat-application.h
  application/random-udp-application.h
  application/tcp-client-server-application.h
  application/tcp-echo-server-application.h
  application/tcp-storage-client-application.h
  application/tcp-stub-client-application.h
  application/udp-echo-client-application.h
  configuration/base/double-vector.h
  configuration/base/int-vector.h
  configuration/base/model-configuration-matrix.h
  configuration/base/model-configuration-vector.h
  configuration/base/model-configuration.h
  configuration/base/str-vec.h
  command-helper/constellation-expander.h
  command-helper/trace-expander.h
  command-helper/json-importer.h
  configuration/helper/drone-energy-model-helper.h
  configuration/helper/entity-configuration-helper.h
  configuration/helper/ipv4-simulation-helper.h
  configuration/helper/lte-phy-simulation-helper.h
  configuration/helper/nr-phy-simulation-helper.h
  configuration/helper/lte-setup-helper.h
  configuration/helper/mac-layer-configuration-helper.h
  configuration/helper/mobility-factory-helper.h
  configuration/helper/model-configuration-helper.h
  configuration/helper/network-layer-configuration-helper.h
  configuration/helper/null-ntn-demo-mac-layer-simulation-helper.h
  configuration/helper/phy-layer-configuration-helper.h
  configuration/helper/remote-configuration-helper.h
  configuration/helper/scenario-configuration-helper.h
  configuration/helper/three-gpp-phy-simulation-helper.h
  configuration/helper/wifi-mac-factory-helper.h
  configuration/helper/wifi-mac-simulation-helper.h
  configuration/helper/wifi-phy-factory-helper.h
  configuration/helper/wifi-phy-simulation-helper.h
  configuration/entity-configuration.h
  configuration/ipv4-network-layer-configuration.h
  configuration/lte-bearer-configuration.h
  configuration/nr-qos-flow-configuration.h
  configuration/lte-netdevice-configuration.h
  configuration/nr-netdevice-configuration.h
  configuration/lte-phy-layer-configuration.h
  configuration/nr-phy-layer-configuration.h
  configuration/none-phy-layer-configuration.h
  configuration/mac-layer-configuration.h
  configuration/mobility-model-configuration.h
  configuration/netdevice-configuration.h
  configuration/network-layer-configuration.h
  configuration/null-ntn-demo-mac-layer-configuration.h
  configuration/phy-layer-configuration.h
  configuration/remote-configuration.h
  configuration/three-gpp-phy-layer-configuration.h
  configuration/wifi-mac-layer-configuration.h
  configuration/wifi-netdevice-configuration.h
  configuration/wifi-phy-layer-configuration.h
  entity/drone-container.h
  entity/drone-energy-model.h
  entity/drone-list.h
  entity/drone.h
  entity/remote-list.h
  entity/zsp-list.h
  entity/leo-sat-list.h
  helper/app-statistics-helper.h
  helper/earth-occlusion-spectrum-filter.h
  helper/nr-same-role-spectrum-filter.h
  helper/debug-helper.h
  helper/three-dimensional-rem-helper.h
  helper/nr-radio-geo-environment-map-helper.h
  helper/nr-location-handover-algorithm.h
  irs/patch-configurator/defined-patch-configurator.h
  irs/patch-configurator/patch-configurator.h
  irs/serving-configurator/defined-serving-configurator.h
  irs/serving-configurator/periodic-serving-configurator.h
  irs/serving-configurator/random-serving-configurator.h
  irs/serving-configurator/serving-configurator.h
  irs/irs-assisted-spectrum-channel.h
  irs/irs-list.h
  irs/irs-patch.h
  irs/irs.h
  mobility/constant-acceleration/constant-acceleration-drone-mobility-model.h
  mobility/constant-acceleration/constant-acceleration-flight.h
  mobility/constant-acceleration/constant-acceleration-param.h
  mobility/parametric-speed/parametric-speed-drone-mobility-model.h
  mobility/parametric-speed/parametric-speed-flight.h
  mobility/parametric-speed/parametric-speed-param.h
  mobility/curve-point.h
  mobility/curve.h
  mobility/flight-plan.h
  mobility/planner.h
  mobility/proto-point.h
  mobility/trace-reader.h
  mobility/trace-based-mobility-model.h
  peripheral/drone-peripheral-container.h
  peripheral/drone-peripheral.h
  peripheral/input-peripheral.h
  peripheral/storage-peripheral.h
  report/drone-control-layer.h
  report/ipv4-layer.h
  report/lte-ue-phy-layer.h
  report/protocol-layer.h
  report/report-container.h
  report/report-data-stats.h
  report/report-default-iterator.h
  report/report-drone.h
  report/report-entity.h
  report/report-helper.h
  report/report-location.h
  report/report-peripheral.h
  report/report-protocol-stack.h
  report/report-remote.h
  report/report-simulation.h
  report/report-transfer.h
  report/report-world.h
  report/report-zsp.h
  report/report.h
  report/simulation-duration.h
  report/transfer-direction.h
  report/wifi-inspector.h
  report/wifi-mac-layer.h
  report/wifi-phy-layer.h
  world/interest-region-container.h
  world/interest-region.h
  mobility/trace-reader.h
  mobility/trace-based-mobility-model.h
)


set(STATIC_DEPS "")

if(NS3_STATIC)
    set(CMAKE_FIND_LIBRARY_SUFFIXES .a ${CMAKE_FIND_LIBRARY_SUFFIXES})

    # Libarchive static dependencies
    find_package(BZip2 REQUIRED)
    find_package(LibLZMA REQUIRED)
    find_library(NETTLE_LIBRARY NAMES nettle REQUIRED)
    find_library(ZSTD_LIBRARY NAMES zstd REQUIRED)
    find_library(LZ4_LIBRARY NAMES lz4 REQUIRED)
    find_library(ACL_LIBRARY NAMES acl REQUIRED)
    find_library(XXHASH_LIBRARY NAMES xxhash REQUIRED)

    set(STATIC_DEPS
        ${BZIP2_LIBRARIES}
        ${LIBLZMA_LIBRARIES}
        ${NETTLE_LIBRARY}
        ${ZSTD_LIBRARY}
        ${LZ4_LIBRARY}
        ${ACL_LIBRARY}
        ${XXHASH_LIBRARY}
    )
endif()

# yyjson is the library rapidyyjson is built on. It is looked up here, after the
# block above has put .a first in CMAKE_FIND_LIBRARY_SUFFIXES, so that a static
# build links libyyjson.a rather than the shared library. A plain path is also
# what ns-3 expects in this list: when NS3_STATIC is on it rewrites every
# non-ns-3 dependency from its shared to its static flavor, a step that only
# copes with library paths.
find_path(YYJSON_INCLUDE_DIR NAMES yyjson.h REQUIRED)
find_library(YYJSON_LIBRARY NAMES yyjson REQUIRED)
include_directories(${YYJSON_INCLUDE_DIR})


build_lib(
  LIBNAME iodsim
  SOURCE_FILES ${source_files}
  HEADER_FILES ${header_files}
  LIBRARIES_TO_LINK ${libcore}
                    ${libnetwork}
                    ${libapplications}
                    ${liblte}
                    ${libwifi}
                    ${libmobility}
                    ${libnr}
                    ${libleo}
                    ${libenergy}
                    ${LibArchive_LIBRARIES}
                    ${ZLIB_LIBRARIES}
                    ${LIBXML2_LIBRARIES}
                    ${YYJSON_LIBRARY}
                    ${STATIC_DEPS}
)

build_exec(
  EXECNAME scenario
  SOURCE_FILES main.cc 
  LIBRARIES_TO_LINK ${libiodsim}
                    ${libcore}
                    ${libapplications}
                    ${libmobility}
                    ${libnetwork}
                    ${libwifi}
                    ${libinternet}
                    ${libnr}
                    ${libleo}
  EXECUTABLE_DIRECTORY_PATH ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/
  DEFINITIONS ""
)
