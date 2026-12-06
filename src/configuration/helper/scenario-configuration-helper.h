/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * Copyright (C) 2018-2026 The IoD_Sim Authors.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation;
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
#ifndef SCENARIO_CONFIGURATION_HELPER_H
#define SCENARIO_CONFIGURATION_HELPER_H

#include "entity-configuration-helper.h"

#include <ns3/building.h>
#include <ns3/double-vector.h>
#include <ns3/flight-plan.h>
#include <ns3/log.h>
#include <ns3/mac-layer-configuration.h>
#include <ns3/network-layer-configuration.h>
#include <ns3/phy-layer-configuration.h>
#include <ns3/position-allocator.h>
#include <ns3/remote-configuration.h>
#include <ns3/singleton.h>
#include <ns3/waypoint.h>

#include <fstream>
#include <optional>
#include <rapidyyjson/document.h>
#include <sstream>
#include <string>
#include <tuple>

#define CONFIGURATOR ScenarioConfigurationHelper::Get()

namespace ns3
{
/**
 * \brief Configuration Helper for a scenario.
 *
 * This is a Helper to ease the configuration of a typical scenario by reading
 * configuration options via command line or a JSON file.
 * This helper is heavily dependant to Scenario "D" architecture, but it can
 * always be extended to be more general and broad by adding new methods to it.
 */
class ScenarioConfigurationHelper : public Singleton<ScenarioConfigurationHelper>
{
  public:
    ~ScenarioConfigurationHelper();

    /**
     * \brief Bootstrap Singleton with basic data.
     * \param argc The number of command line arguments.
     * \param argv The list of command line arguments.
     */
    void Initialize(int argc, char** argv);

    /**
     * \brief Bootstrap Singleton with basic data.
     *
     * \param argc The number of command line arguments.
     * \param argv The list of command line arguments.
     * \param name The name of the scenario.
     */
    void Initialize(int argc, char** argv, const std::string name);

    /**
     * \return The name of the scenario.
     */
    const std::string GetName();

    /**
     * \return The current date and time as a human-readable string.
     */
    const std::string GetCurrentDateTime() const;

    /**
     * \brief Gets the preconfigured path from the configuration file, then makes a new
     *        folder at <path>/<scenario_name>-<datetime> where to place files
     * \return The full path of the folder where to put result files
     */
    const std::string GetResultsPath();

    /**
     * \brief Check if the user wants to save trace results or not.
     *
     * Enabled by default: it gates the XML report, the NR/LTE statistic traces,
     * the routing table dump and the redirection of NS_LOG to scenario.log, all
     * of which are small and are what a run is normally analysed from.
     * Per-packet captures are *not* covered by this flag, see GetPcapLog().
     */
    const bool GetLogOnFile() const;

    /**
     * \brief Check if the user wants per-packet captures (pcap and the
     *        equivalent ASCII .tr dumps) or not.
     *
     * Disabled by default. These files are orders of magnitude larger than
     * everything else a run produces (several GB on a 50-UE scenario) and
     * writing them dominates the runtime, so they are opt-in and independent
     * from GetLogOnFile().
     */
    const bool GetPcapLog() const;

    /**
     * \return The file path of the logging file.
     */
    const std::string GetLoggingFilePath();

    /**
     * \brief Retrieve Static Configuration Parameters as a key/value pair.
     *
     * \return Static configuration defined in the configuration file.
     */
    const std::vector<std::pair<std::string, Ptr<AttributeValue>>> GetStaticConfig();

    /**
     * \brief Retrieve the list of PHY Layers defined for this simulation.
     *
     * \return The list of PHY Layers to be defined for this simulation.
     */
    const std::vector<Ptr<PhyLayerConfiguration>> GetPhyLayers() const;

    /**
     * \brief Retrieve the list of MAC Layers defined for this simulation.
     *
     * \return The list of MAC Layers to be defined for this simulation.
     */
    const std::vector<Ptr<MacLayerConfiguration>> GetMacLayers() const;

    /**
     * \brief Retrieve the list of Network Layers defined for this simulation.
     *
     * \return The list of Network Layers to be defined for this simulation.
     */
    const std::vector<Ptr<NetworkLayerConfiguration>> GetNetworkLayers() const;

    /**
     * \brief Retrieve the list of generic enetities to be defined for this simulation.
     *
     * \return The list of Entities to be defined for this simulation.
     */
    const std::vector<Ptr<EntityConfiguration>> GetEntitiesConfiguration(
        const std::string& entityKey) const;

    /**
     * \brief Retrieve the list of remotes to be defined for this simulation.
     *
     * \return The list of remotes to be defined for this simulation.
     */
    const std::vector<Ptr<RemoteConfiguration>> GetRemotesConfiguration() const;

    /**
     * \return The duration of the simulation in seconds.
     */
    const double GetDuration() const;

    /**
     * \return The reporting interval for application statistics in seconds.
     */
    const double GetAppStatisticsReportInterval() const;

    /**
     * \brief Retrieve the area the simulation is about, from the top-level 'origin'.
     *
     * \return The latitude and longitude of the origin, in degrees, and the radius in meters
     *         of the bubble around it outside of which idle gNBs are put to sleep, 0 if that
     *         is disabled. std::nullopt if the scenario has no 'origin'.
     */
    const std::optional<std::tuple<double, double, double>> GetActiveArea() const;

    /**
     * \return The data rate of the Internet backbone, default is "100Gbps".
     */
    const std::string GetInternetBackboneDataRate() const;

    /**
     * \return The delay of the Internet backbone, default is "6560ns".
     */
    const std::string GetInternetBackboneDelay() const;

    /**
     * \return The ipv4 base address of the Internet backbone, default is "200.0.0.0".
     */
    const std::string GetInternetBackboneIpv4Base() const;

    /**
     * \return The ipv4 network mask of the Internet backbone, default is "255.0.0.0".
     */
    const std::string GetInternetBackboneIpv4Mask() const;

    /**
     * \return The number of entities in the given entityKey category.
     */
    std::size_t GetN(const char* entityKey) const;

    /**
     * \return The number of plain nodes to be simulated.
     */
    std::size_t GetNodesN() const;

    // DRONE RELATED CONFIGURATORS

    /**
     * \return the number of drones to be simulated.
     */
    const uint32_t GetDronesN() const;
    /**
     * \return a string identifying the mobility model for the drones.
     */
    const std::string GetDronesMobilityModel() const;
    /**
     * \param n the index of the drone in the list
     * \return a string identifying the mobility model of the n-th drone
     */
    const std::string GetDroneMobilityModel(uint32_t n) const;
    /**
     * \param n the index of the drone in the list
     * \return a ns3::Vector with the coordinates of the position of the n-th drone
     */
    const Vector GetDronePosition(uint32_t n) const;
    /**
     * \brief allocate the position of the drones (if dronesMobilityModel is
     *        set to "ns3::ConstantPositionMobilityModel")
     * \param allocator the allocator to be filled with drones positions.
     */
    void GetDronesPosition(Ptr<ListPositionAllocator> allocator) const;
    /**
     * \param n the index of the drone in the list
     * \return the list of waypoints of drone with index i
     */
    const std::vector<Waypoint> GetDroneWaypoints(uint32_t i) const;
    /**
     * \return the step of the curve to be generated.
     */
    const float GetCurveStep() const;
    /**
     * \param i the drone index number.
     * \return the flight plan of drone with index i
     */
    const FlightPlan GetDroneFlightPlan(uint32_t i) const;
    /**
     * \param i the drone index number.
     * \return the constant acceleration of the drone with index i.
     */
    const double GetDroneAcceleration(uint32_t i) const;
    /**
     * \param i the drone index number.
     * \return the maximum speed of the drone with index i.
     */
    const double GetDroneMaxSpeed(uint32_t i) const;
    /**
     * \param i the drone index number.
     * \return the polynomial speed coeffients.
     */
    const DoubleVector GetDroneSpeedCoefficients(uint32_t i) const;
    /**
     * \param i the drone index number.
     * \return the instant, in seconds, indicating the start of the application.
     */
    const double GetDroneApplicationStartTime(uint32_t i) const;
    /**
     * \param i the drone index number.
     * \return the instant, in seconds, indicating the end of the application.
     */
    const double GetDroneApplicationStopTime(uint32_t i) const;

    // WIFI SPECIFIC CONFIGURATORS

    /**
     * \return the phy mode for WiFi communications.
     */
    const std::string GetPhyMode() const;
    /**
     * \return the phy path loss to use
     */
    const std::string GetPhyPropagationLossModel() const;
    /**
     * \return the phy parameters
     */
    const std::vector<std::pair<std::string, float>>
    GetThreeLogDistancePropagationLossModelAttributes() const;

    /**
     * \return the number of ZSPs to be simulated.
     */
    const uint32_t GetZspsN() const;
    /**
     * \brief allocate the position of the ZSPs
     * \param allocator the allocator to be filled with ZSPs positions.
     */
    void GetZspsPosition(Ptr<ListPositionAllocator> allocator) const;
    /**
     * \param i the ZSP index number.
     * \return the instant, in seconds, indicating the start of the application.
     */
    const double GetZspApplicationStartTime(uint32_t i) const;
    /**
     * \param i the ZSP index number.
     * \return the instant, in seconds, indicating the end of the application.
     */
    const double GetZspApplicationStopTime(uint32_t i) const;
    /**
     * \return the number of ENBs to be simulated.
     */
    const uint32_t GetEnbsN() const;
    /**
     * \brief allocate the position of the ENBs
     *
     * \param allocator the allocator to be filled with ENBs positions.
     */
    void GetEnbsPosition(Ptr<ListPositionAllocator> allocator) const;
    /**
     * \brief Check if dry run is wanted.
     */
    const bool IsDryRun() const;
    /**
     * \return a structure containing points describing regions of interest
     */
    const std::vector<DoubleVector> GetRegionsOfInterest() const;

    struct SchedulingEventConfig
    {
        double time;
        std::string type;
        std::string action;

        struct Params
        {
            struct Ue
            {
                std::string key;
                uint32_t index;
            } ue;

            struct CellId
            {
                bool isDirectId;
                uint32_t cellId;
                std::string key;
                uint32_t index;
                bool hasDeviceIndex = false;
                uint32_t deviceIndex = 0;
            } cellId;
        } params;
    };

    /**
     * \return a list of scheduling events
     */
    const std::vector<SchedulingEventConfig> GetSchedulingEvents() const;

    struct RadioMapConfig
    {
        std::string type;
        std::string coordinatesType = "cartesian";
        bool is3d = false;
        bool logGeocentricRem = false;
        bool aggregateBwps = false;
        uint32_t phyLayerIndex;
        std::optional<uint32_t> bwpId;
        std::vector<std::pair<std::string, std::string>> parameters;

        struct NodeSelection
        {
            std::string key;
            int index = 0;
            int deviceIndex = -1;
        };

        std::vector<NodeSelection> txNodes;
        NodeSelection rxNode;
    };

    /**
     * \return a list of configurations for the Radio Environment Map generator
     */
    const std::vector<RadioMapConfig> GetRadioMaps() const;

    /**
     * \return true if radio maps generation is enabled
     */
    bool GetGenerateRadioMaps() const;

    /**
     * \return true if simulation should close after radio maps are generated
     */
    bool GetCloseAfterRadioMaps() const;

    /**
     * \return the number of antennas to be simulated.
     */
    const uint32_t GetAntennasN() const;
    /**
     * \brief allocate the position of the antennas
     * \param allocator the allocator to be filled with antennas positions
     */
    void GetAntennasPosition(Ptr<ListPositionAllocator> allocator) const;

    /**
     * \return the number of remote hosts to be simulated.
     */
    const uint32_t GetRemotesN() const;
    /**
     * \param i the remote index number.
     * \return the instant, in seconds, indicating the start of the application.
     */
    const double GetRemoteApplicationStartTime(uint32_t i) const;
    /**
     * \param i the remote index number.
     * \return the instant, in seconds, indicating the end of the application.
     */
    const double GetRemoteApplicationStopTime(uint32_t i) const;

    /**
     * \brief Returns a vector with all the global configuration strings for scenario.
     *        Use with Config::SetDefault(pair.first, pair.second) at the beginning of the
     * script.
     * \return a vector of pairs containing the key and the value extracted from config
     */
    const std::vector<std::pair<std::string, std::string>> GetGlobalSettings() const;
    /**
     * \brief Returns a vector with all the per-object individual settings.
     *        Use with Config::Set(pair.first, pair.second) after creating all the object before
     * simulation start. \return a vector of pairs containing the key and the value extracted
     * from config
     */
    const std::vector<std::pair<std::string, std::string>> GetIndividualSettings() const;

    /**
     * \return a vector of Ptr<Building> created with the attributes in config
     */
    const std::vector<Ptr<Building>> GetBuildings() const;

    /**
     * \param field the name of the field to search into
     * \param index the index of the element to which retrieve the name
     * \return the name associated to the object at the index in the field
     */
    const std::string GetObjectName(const char* field, uint32_t index) const;

    /**
     * \param field the name of the field to search into
     * \param name the name of the element to which retrieve the index
     * \return the index of the object of given name
     */
    const uint32_t GetObjectIndex(const char* field, const std::string& name) const;

    //  NETWORKS SPECIFIC CONFIGURATORS

    /**
     * \param id the index of the drone to query
     * \return a list of the network IDs the drone is connected to
     */
    const std::vector<uint32_t> GetDroneNetworks(uint32_t id) const;

    /**
     * \param name the name of the drone to query
     * \return a list of the network IDs the drone is connected to
     */
    const std::vector<uint32_t> GetDroneNetworks(const std::string& name) const;

    /**
     * \param id the index of the antenna to query
     * \return a list of the network IDs the antenna is connected to
     */
    const std::vector<uint32_t> GetAntennaNetworks(uint32_t id) const;

    /**
     * \param name the name of the antenna to query
     * \return a list of the network IDs the antenna is connected to
     */
    const std::vector<uint32_t> GetAntennaNetworks(const std::string& name) const;

    /**
     * \param id the index of the network
     * \return a list of id of all the drones connected to a network
     */
    const std::vector<uint32_t> GetDronesInNetwork(uint32_t id) const;

    /**
     * \param net_name the name of the network
     * \return a list of id of all the drones connected to a network
     */
    const std::vector<uint32_t> GetDronesInNetwork(const std::string& net_name) const;

    /**
     * \param id the index of the network
     * \return a list of id of all the antennas connected to a network
     */
    const std::vector<uint32_t> GetAntennasInNetwork(uint32_t id) const;

    /**
     * \param net_name the name of the network
     * \return a list of id of all the antennas connected to a network
     */
    const std::vector<uint32_t> GetAntennasInNetwork(const std::string& net_name) const;

    /// General purpose value retrieving methods

    /**
     * \param path1 the first part of the path
     * \param path2 the second part of the path
     * \return the concatenation of those 2 paths adding a '/' if necessary
     */
    const std::string MakePath(const std::string& path1, const std::string& path2 = "") const;

    /**
     * \param path the first part of the path
     * \param index the index of the element at the path
     * \return the concatenation of path and index, adding a '/' if necessary
     */
    const std::string MakePath(const std::string& path, uint32_t index) const;

    /**
     * \param path the path to check in form eg "/parent/children/index/key"
     * \return true if the path is valid else false
     */
    bool CheckPath(const std::string& path) const;

    /**
     * \param path the path of the value to retrieve in form eg "/parent/children/index/key"
     * \returns if the path is valid returns a pair <true, int32_t at path, else <false, 0>
     */
    const std::pair<bool, int32_t> GetInt(const std::string& path) const;

    /**
     * \param path the path of the value to retrieve in form eg "/parent/children/index/key"
     * \returns if the path is valid returns a pair <true, uint32_t at path, else <false, 0>
     */
    const std::pair<bool, uint32_t> GetUint(const std::string& path) const;

    /**
     * \param path the path of the value to retrieve in form eg "/parent/children/index/key"
     * \returns if the path is valid returns a pair <true, double at path, else <false, 0.0>
     */
    const std::pair<bool, double> GetDouble(const std::string& path) const;

    /**
     * \param path the path of the value to retrieve in form eg "/parent/children/index/key"
     * \returns if the path is valid returns a pair <true, bool at path>, else <false, false>
     */
    const std::pair<bool, bool> GetBool(const std::string& path) const;

    /**
     * \param path the path of the value to retrieve in form eg "/parent/children/index/key"
     * \returns if the path is valid returns a pair <true, std::string at path>, else <false,
     * "">
     */
    const std::pair<bool, std::string> GetString(const std::string& path) const;

  private:
    /**
     * \brief part of the constructor, it focuses on command line decoding and JSON file
     * parsing.
     * \param argc the command line argument count number.
     * \param argv the list of command line arguments
     */
    void InitializeConfiguration(int argc, char** argv);
    /**
     * \brief part of the destructor, it releases any pointer bound to the command line and JSON
     * files.
     */
    void DisposeConfiguration();

    /**
     * \brief redirect clog to a proper log file or standard out
     * \param onFile whether clog should print on a file or on standard output console.
     */
    void InitializeLogging(const bool& onFile);
    /**
     * \brief recover previous state of clog output buffer and closes any log file opened.
     */
    void DisposeLogging();
    /**
     * \brief Optional array of log components to be enabled for the simulation.
     */
    void EnableLogComponents() const;

    std::FILE* m_configFilePtr;     /// pointer to the JSON file
    rapidyyjson::Document m_config; /// decoded JSON structure
    std::ofstream m_out;            /// output stream for clog
    std::string m_name;             /// name of the simulation
    std::string m_dateTime;         /// cache for the current datetime
    std::vector<std::pair<std::string, Ptr<AttributeValue>>>
        m_staticConfig;               /// cache for ns-3 static config params
    bool m_generateRadioMaps = false; /// toggle for radio map generation
    bool m_closeAfterRadioMaps = false; /// toggle to close simulation after radio map generation
    bool m_realTime = false;          /// toggle for unbuffered file output
    std::string m_currentPath;        /// cache for the current path at initialization
};

} // namespace ns3

#endif /* SCENARIO_CONFIGURATION_HELPER_H */
