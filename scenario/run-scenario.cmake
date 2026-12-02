# Runs one scenario with the IoD_Sim executable. Invoked by CTest as
#   cmake -DBUILD_DIR=<ns3/build> -DCONFIG=<scenario.json> -P run-scenario.cmake
#
# The executable is chosen when the test runs, not when the suite is configured, since the
# suite is configured before ns-3 is built and its name depends on the ns-3 build profile
# (ns3.48-scenario-debug, ns3.48-scenario-default, ns3.48-scenario for release...).
# Set IODSIM_SCENARIO_EXEC in the environment to force one; otherwise the most recently built
# one in BUILD_DIR is used, i.e. the profile ns-3 was last built with.

if(DEFINED ENV{IODSIM_SCENARIO_EXEC})
  set(exec "$ENV{IODSIM_SCENARIO_EXEC}")
else()
  file(GLOB candidates "${BUILD_DIR}/ns3.*-scenario" "${BUILD_DIR}/ns3.*-scenario-*")
  set(exec "")
  foreach(candidate ${candidates})
    if(NOT IS_DIRECTORY "${candidate}"
       AND (exec STREQUAL "" OR "${candidate}" IS_NEWER_THAN "${exec}"))
      set(exec "${candidate}")
    endif()
  endforeach()
endif()

if(exec STREQUAL "" OR NOT EXISTS "${exec}")
  message(FATAL_ERROR "IoD_Sim executable not found in ${BUILD_DIR}: build it with ./ns3 build "
                      "or set IODSIM_SCENARIO_EXEC")
endif()

message(STATUS "Running ${exec} --config=${CONFIG}")
execute_process(COMMAND "${exec}" "--config=${CONFIG}" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "${CONFIG} failed: ${result}")
endif()
