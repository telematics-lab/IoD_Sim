#include "scenario.h"
#include "ns3/command-line.h"
#include <ns3/node-list.h>
#include <ns3/ipv4.h>
#include <ns3/nr-gnb-net-device.h>
#include <ns3/nr-ue-net-device.h>
#include <ns3/nr-ue-rrc.h>


namespace ns3
{

NS_LOG_COMPONENT_DEFINE("Scenario");

namespace {
    static Ptr<OutputStreamWrapper> g_ueRrcEventsStream;

    void OnConnectionEstablished(uint32_t nodeId, uint64_t imsi, uint16_t cellId, uint16_t rnti) {
        if (g_ueRrcEventsStream) {
            *g_ueRrcEventsStream->GetStream() << Simulator::Now().GetSeconds() << "," 
                                              << nodeId << "," << imsi << ",Attach,," 
                                              << cellId << "," << rnti << "\n" << std::flush;
        }
    }

    void OnHandoverStart(uint32_t nodeId, uint64_t imsi, uint16_t sourceCellId, uint16_t rnti, uint16_t targetCellId) {
        if (g_ueRrcEventsStream) {
            *g_ueRrcEventsStream->GetStream() << Simulator::Now().GetSeconds() << "," 
                                              << nodeId << "," << imsi << ",HandoverStart," 
                                              << sourceCellId << "," << targetCellId << "," << rnti << "\n" << std::flush;
        }
    }

    void OnHandoverEndOk(uint32_t nodeId, uint64_t imsi, uint16_t cellId, uint16_t rnti) {
        if (g_ueRrcEventsStream) {
            *g_ueRrcEventsStream->GetStream() << Simulator::Now().GetSeconds() << "," 
                                              << nodeId << "," << imsi << ",HandoverEndOk,," 
                                              << cellId << "," << rnti << "\n" << std::flush;
        }
    }
}

Scenario* Scenario::s_instance = nullptr;

Scenario::Scenario(int argc, char** argv)
{
    s_instance = this;

    RngSeedManager::SetRun(1);
    RngSeedManager::SetSeed(33);
    Config::SetDefault("ns3::RandomVariableStream::Stream", IntegerValue(1));
    Config::SetDefault("ns3::ThreeGppChannelModel::UpdatePeriod",
                       TimeValue(MilliSeconds(1))); // update the channel at each iteration
    Config::SetDefault("ns3::ThreeGppChannelConditionModel::UpdatePeriod",
                       TimeValue(MilliSeconds(1))); // do not update the channel condition

    CONFIGURATOR->Initialize(argc, argv);
    m_plainNodes.Create(CONFIGURATOR->GetN("nodes"));
    m_drones.Create(CONFIGURATOR->GetN("drones"));
    m_zsps.Create(CONFIGURATOR->GetN("ZSPs"));
    m_remoteNodes.Create(CONFIGURATOR->GetN("remotes"));
    m_leoSats.Create(CONFIGURATOR->GetN("leo-sats"));
    m_vehicles.Create(CONFIGURATOR->GetN("vehicles"));
    m_backbone.Add(m_remoteNodes);

    // Register created entities in their lists
    for (auto drone = m_drones.Begin(); drone != m_drones.End(); drone++)
    {
        DroneList::Add(*drone);
    }

    for (auto zsp = m_zsps.Begin(); zsp != m_zsps.End(); zsp++)
    {
        ZspList::Add(*zsp);
    }

    for (auto remote = m_remoteNodes.Begin(); remote != m_remoteNodes.End(); remote++)
    {
        RemoteList::Add(*remote);
    }

    for (auto leoSat = m_leoSats.Begin(); leoSat != m_leoSats.End(); leoSat++)
    {
        LeoSatList::Add(*leoSat);
    }

    // Initialize NR device tracking maps
    m_nrGnbDevices.clear();
    m_nrUeDevices.clear();

    ApplyStaticConfig();
    ConfigureWorld();
    ConfigurePhy();
    ConfigureMac();
    ConfigureNetwork();
    ConfigureRegionsOfInterest();
    ConfigureEntities("nodes", m_plainNodes);
    ConfigureEntities("drones", m_drones);
    ConfigureEntities("ZSPs", m_zsps);
    ConfigureEntities("leo-sats", m_leoSats);
    ConfigureEntities("vehicles", m_vehicles);
    ConfigureInternetBackbone();
    ConfigureInternetRemotes();

    // Configure all applications after IP addresses are resolved
    ConfigureAllApplications();

    ConfigureFullMeshX2Links();
    AttachAllNrUesToGnbs();
    InitializeIslDelayMode();
    InitializeGnbDormancy();
    ConfigureScheduling();

    EnablePhyLteTraces();
    EnablePhyNrTraces();

    // Configure application statistics helper
    m_appStatsHelper.SetOutputPath(CONFIGURATOR->GetResultsPath() + "app-statistics.txt");
    m_appStatsHelper.SetReportingInterval(Seconds(CONFIGURATOR->GetAppStatisticsReportInterval()));
    m_appStatsHelper.InstallFlowMonitor(NodeContainer::GetGlobal()); // Install on all nodes

    // Initialize LeoSat trace CSV file
    if (m_leoSats.GetN() > 0)
    {
        std::ostringstream leoSatTraceFilePath;
        leoSatTraceFilePath << CONFIGURATOR->GetResultsPath() << "leo-sat-trace.csv";
        m_leoSatTraceStream = Create<OutputStreamWrapper>(leoSatTraceFilePath.str(), std::ios::out);
        *m_leoSatTraceStream->GetStream()
            << "Time,Node,X,Y,Z,Latitude,Longitude,Altitude" << std::endl;
    }

    // Inizialize Vehicles trace CSV file
    if (m_vehicles.GetN() > 0)
    {
        std::ostringstream vehicleTraceFilePath;
        vehicleTraceFilePath << CONFIGURATOR->GetResultsPath() << "vehicle-trace.csv";
        m_vehicleTraceStream =
            Create<OutputStreamWrapper>(vehicleTraceFilePath.str(), std::ios::out);
        *m_vehicleTraceStream->GetStream()
            << "Time,Node,X,Y,Z,Latitude,Longitude,Altitude,NearestSatId,NearestSatElevationAngle"
            << std::endl;
    }

    InitializeTerrestrialGnbTrace();
    WriteGroundStations();

    // DebugHelper::ProbeNodes();
    ConfigureSimulator();
}

Scenario*
Scenario::GetInstance()
{
    return s_instance;
}

Scenario::~Scenario()
{
}

void
Scenario::operator()()
{
    NS_LOG_FUNCTION_NOARGS();

    static std::vector<Ptr<RadioEnvironmentMapHelper>> lteRemHelpers;
    static std::vector<Ptr<NrRadioEnvironmentMapHelper>> nrRemHelpers;
    static std::vector<Ptr<NrRadioGeoEnvironmentMapHelper>> nrGeoRemHelpers;
    auto radioMaps = CONFIGURATOR->GetRadioMaps();
    struct RadioMapGenConfig
    {
        std::string file;
        std::string type;
        bool is3D;
    };

    struct AggregationTask
    {
        std::vector<std::string> inputFiles;
        std::string outputFile;
        std::string type;
        bool is3D;
    };

    std::vector<std::string> generatedFiles;
    std::vector<RadioMapGenConfig> plotFiles;
    std::vector<AggregationTask> aggregationTasks;

    if (CONFIGURATOR->GetGenerateRadioMaps() && !radioMaps.empty())
    {
        NS_LOG_INFO("Generating Radio Maps...");

        Ptr<Object> lastRemHelper = nullptr;

        size_t mapIdx = 0;
        for (const auto& config : radioMaps)
        {
            if (config.type == "nr")
            {
                NetDeviceContainer txDevs;
                Ptr<NetDevice> rxDev;

                // TX Nodes Selection
                if (!config.txNodes.empty())
                {
                    for (const auto& selection : config.txNodes)
                    {
                        if (selection.key == "ALL_GNB")
                        {
                            for (const auto& [netId, containers] : m_nrGnbDevices)
                            {
                                if (netId != config.phyLayerIndex)
                                {
                                    continue;
                                }
                                for (const auto& container : containers)
                                {
                                    txDevs.Add(container);
                                }
                            }
                        }
                        else if (selection.key == "ALL_UE")
                        {
                            for (const auto& [netId, devices] : m_nrUeDevices)
                            {
                                if (netId != config.phyLayerIndex)
                                {
                                    continue;
                                }
                                for (const auto& dev : devices)
                                {
                                    txDevs.Add(dev);
                                }
                            }
                        }
                        else if (selection.key == "FIRST_GNB")
                        {
                            bool found = false;
                            for (const auto& [netId, containers] : m_nrGnbDevices)
                            {
                                if (netId != config.phyLayerIndex)
                                {
                                    continue;
                                }
                                if (!containers.empty())
                                {
                                    txDevs.Add(containers[0].Get(0));
                                    found = true;
                                    break;
                                }
                            }
                            if (!found)
                            {
                                NS_LOG_WARN("FIRST_GNB selected but no gNBs found.");
                            }
                        }
                        else
                        {
                            if (selection.index < 0)
                            {
                                NS_FATAL_ERROR("Tx Node " << selection.key << " index "
                                                          << selection.index
                                                          << " must be non-negative.");
                            }
                            Ptr<Node> node = GetNodeByKey(selection.key, selection.index);
                            if (node)
                            {
                                if (selection.deviceIndex != -1)
                                {
                                    uint32_t nrDeviceCount = 0;
                                    bool foundDevice = false;
                                    for (uint32_t i = 0; i < node->GetNDevices(); ++i)
                                    {
                                        auto dev = node->GetDevice(i);
                                        if (dev && dev->GetInstanceTypeId().IsChildOf(
                                                       NrNetDevice::GetTypeId()))
                                        {
                                            if (nrDeviceCount == (uint32_t)selection.deviceIndex)
                                            {
                                                txDevs.Add(dev);
                                                foundDevice = true;
                                                break;
                                            }
                                            nrDeviceCount++;
                                        }
                                    }
                                    if (!foundDevice)
                                    {
                                        NS_FATAL_ERROR("Tx Node "
                                                       << selection.key << " index "
                                                       << selection.index << " deviceIndex "
                                                       << selection.deviceIndex
                                                       << " is out of range. Found only "
                                                       << nrDeviceCount << " NR devices.");
                                    }
                                }
                                else
                                {
                                    for (uint32_t i = 0; i < node->GetNDevices(); ++i)
                                    {
                                        auto dev = node->GetDevice(i);
                                        if (dev && dev->GetInstanceTypeId().IsChildOf(
                                                       NrNetDevice::GetTypeId()))
                                        {
                                            txDevs.Add(dev);
                                        }
                                    }
                                }
                            }
                            else
                            {
                                NS_LOG_WARN("Tx Node " << selection.key << " index "
                                                       << selection.index << " not found.");
                            }
                        }
                    }
                }
                else
                {
                    // Default behavior: All gNBs
                    for (const auto& [netId, containers] : m_nrGnbDevices)
                    {
                        if (netId != config.phyLayerIndex)
                        {
                            continue;
                        }
                        for (const auto& container : containers)
                        {
                            txDevs.Add(container);
                        }
                    }
                }

                // RX Node Selection
                // Check if key is set (it's empty by default)
                if (!config.rxNode.key.empty())
                {
                    const auto& selection = config.rxNode;

                    if (selection.key == "FIRST_GNB")
                    {
                        for (const auto& [netId, containers] : m_nrGnbDevices)
                        {
                            if (netId != config.phyLayerIndex)
                            {
                                continue;
                            }
                            if (!containers.empty())
                            {
                                rxDev = containers[0].Get(0);
                                break;
                            }
                        }
                    }
                    else if (selection.key == "FIRST_UE")
                    {
                        for (const auto& [netId, devices] : m_nrUeDevices)
                        {
                            if (netId != config.phyLayerIndex)
                            {
                                continue;
                            }
                            if (!devices.empty())
                            {
                                rxDev = devices.front();
                                break;
                            }
                        }
                    }
                    else
                    {
                        if (selection.index < 0)
                        {
                            NS_FATAL_ERROR("Rx Node " << selection.key << " index "
                                                      << selection.index
                                                      << " must be non-negative.");
                        }
                        Ptr<Node> node = GetNodeByKey(selection.key, selection.index);

                        if (node)
                        {
                            if (selection.deviceIndex != -1)
                            {
                                uint32_t nrDeviceCount = 0;
                                bool foundDevice = false;
                                for (uint32_t i = 0; i < node->GetNDevices(); ++i)
                                {
                                    auto dev = node->GetDevice(i);
                                    if (dev && dev->GetInstanceTypeId().IsChildOf(
                                                   NrNetDevice::GetTypeId()))
                                    {
                                        if (nrDeviceCount == (uint32_t)selection.deviceIndex)
                                        {
                                            rxDev = dev;
                                            foundDevice = true;
                                            break;
                                        }
                                        nrDeviceCount++;
                                    }
                                }
                                if (!foundDevice)
                                {
                                    NS_FATAL_ERROR("Rx Node " << selection.key << " index "
                                                              << selection.index << " deviceIndex "
                                                              << selection.deviceIndex
                                                              << " is out of range. Found only "
                                                              << nrDeviceCount << " NR devices.");
                                }
                            }
                            else
                            {
                                for (uint32_t i = 0; i < node->GetNDevices(); ++i)
                                {
                                    auto dev = node->GetDevice(i);
                                    if (dev && dev->GetInstanceTypeId().IsChildOf(
                                                   NrNetDevice::GetTypeId()))
                                    {
                                        rxDev = dev;
                                        break;
                                    }
                                }
                            }
                        }
                        else
                        {
                            NS_FATAL_ERROR("Rx Node " << selection.key << " index "
                                                      << selection.index << " not found.");
                        }
                    }
                }
                else
                {
                    // Default behavior: First UE -> DL
                    for (const auto& [netId, devices] : m_nrUeDevices)
                    {
                        if (netId != config.phyLayerIndex)
                        {
                            continue;
                        }
                        if (!devices.empty())
                        {
                            rxDev = devices.front();
                            break;
                        }
                    }
                }

                if (!rxDev)
                {
                    NS_FATAL_ERROR("Cannot generate REM: No Rx device found.");
                }
                if (txDevs.GetN() == 0)
                {
                    NS_FATAL_ERROR("Cannot generate REM: No Tx devices found.");
                }

                uint32_t startBwp = 0;
                uint32_t endBwp = 1;

                if (config.bwpId.has_value())
                {
                    startBwp = config.bwpId.value();
                    endBwp = startBwp + 1;
                }
                else
                {
                    // get highest bwpLen from txDevs
                    uint32_t maxBwp = 0;
                    for (uint32_t i = 0; i < txDevs.GetN(); ++i)
                    {
                        auto dev = txDevs.Get(i);
                        if (dev->GetInstanceTypeId() == NrGnbNetDevice::GetTypeId() ||
                            dev->GetInstanceTypeId() == NrUeNetDevice::GetTypeId())
                        {
                            uint32_t len = NrHelper::GetNumberBwp(dev);
                            if (len > maxBwp)
                            {
                                maxBwp = len;
                            }
                        }
                    }
                    if (maxBwp == 0)
                    {
                        maxBwp = 1; // Fallback
                    }
                    endBwp = maxBwp;
                }

                for (uint32_t bwpId = startBwp; bwpId < endBwp; bwpId++)
                {
                    std::stringstream ss;
                    ss << "Phy" << config.phyLayerIndex << "-Bwp" << bwpId << "-" << mapIdx + 1;

                    // Check if rx and tx can communicate with each other on this bwpId
                    uint32_t maxRxBwp = 0;

                    if (auto ueDev = DynamicCast<NrUeNetDevice>(rxDev))
                    {
                        maxRxBwp = NrHelper::GetNumberBwp(ueDev);
                    }
                    else if (auto gnbDev = DynamicCast<NrGnbNetDevice>(rxDev))
                    {
                        maxRxBwp = NrHelper::GetNumberBwp(gnbDev);
                    }

                    if (bwpId >= maxRxBwp)
                    {
                        std::cout << "[RadioMap Setup] Rx device does not have BWP " << bwpId
                                  << std::endl;
                        continue;
                    }

                    NetDeviceContainer currentTxDevices;
                    for (uint32_t i = 0; i < txDevs.GetN(); ++i)
                    {
                        auto dev = txDevs.Get(i);

                        uint32_t maxTxBwp = 0;
                        if (auto ueDev = DynamicCast<NrUeNetDevice>(dev))
                        {
                            maxTxBwp = ueDev->GetCcMapSize();
                        }
                        else if (auto gnbDev = DynamicCast<NrGnbNetDevice>(dev))
                        {
                            maxTxBwp = gnbDev->GetCcMapSize();
                        }
                        if (bwpId < maxTxBwp)
                        {
                            currentTxDevices.Add(dev);
                        }
                    }

                    if (currentTxDevices.GetN() == 0)
                    {
                        std::cout << "[RadioMap Setup] No Tx devices found with BWP " << bwpId
                                  << std::endl;
                        continue;
                    }

                    if (config.coordinatesType == "geocentric")
                    {
                        Ptr<NrRadioGeoEnvironmentMapHelper> remHelper =
                            CreateObject<NrRadioGeoEnvironmentMapHelper>();
                        nrGeoRemHelpers.push_back(remHelper); // Keep alive
                        remHelper->SetSimTag(ss.str());
                        remHelper->SetLogGeocentricRem(config.logGeocentricRem);
                        remHelper->SetAttribute("StopWhenDone", BooleanValue(false));
                        lastRemHelper = remHelper;

                        for (const auto& par : config.parameters)
                        {
                            remHelper->SetAttribute(par.first, StringValue(par.second));
                        }

                        remHelper->CreateRem(currentTxDevices, rxDev, bwpId);
                    }
                    else
                    {
                        Ptr<NrRadioEnvironmentMapHelper> remHelper =
                            CreateObject<NrRadioEnvironmentMapHelper>();
                        nrRemHelpers.push_back(remHelper); // Keep alive
                        remHelper->SetSimTag(ss.str());
                        remHelper->SetAttribute("StopWhenDone", BooleanValue(false));
                        lastRemHelper = remHelper;

                        for (const auto& par : config.parameters)
                        {
                            remHelper->SetAttribute(par.first, StringValue(par.second));
                        }

                        remHelper->CreateRem(currentTxDevices, rxDev, bwpId);
                    }

                    // New helper outputs: nr-rem- + simTag + ".out"
                    std::string filename =
                        CONFIGURATOR->GetResultsPath() + "nr-rem-" + ss.str() + ".out";
                    generatedFiles.push_back(filename);

                    if (!config.aggregateBwps)
                    {
                        plotFiles.push_back({.file = filename, .type = "nr", .is3D = false});
                    }
                } // end loop bwps

                if (config.aggregateBwps)
                {
                    std::stringstream ssAgg;
                    ssAgg << "Phy" << config.phyLayerIndex << "-BwpALL-" << mapIdx + 1;
                    std::string aggFilename =
                        CONFIGURATOR->GetResultsPath() + "nr-rem-" + ssAgg.str() + ".out";

                    AggregationTask task;
                    task.outputFile = aggFilename;
                    task.type = "nr";
                    task.is3D = false;
                    for (uint32_t bwpId = startBwp; bwpId < endBwp; bwpId++)
                    {
                        std::stringstream ssBwp;
                        ssBwp << "Phy" << config.phyLayerIndex << "-Bwp" << bwpId << "-"
                              << mapIdx + 1;
                        task.inputFiles.push_back(CONFIGURATOR->GetResultsPath() + "nr-rem-" +
                                                  ssBwp.str() + ".out");
                    }
                    aggregationTasks.push_back(task);
                    plotFiles.push_back({.file = aggFilename, .type = "nr", .is3D = false});
                }
            }
            else if (config.type == "lte")
            {
                if (config.is3d)
                {
                    static std::vector<Ptr<ThreeDimensionalRemHelper>> lte3dRemHelpers;
                    Ptr<ThreeDimensionalRemHelper> remHelper =
                        CreateObject<ThreeDimensionalRemHelper>();
                    lte3dRemHelpers.push_back(remHelper); // Keep alive
                    remHelper->SetAttribute("StopWhenDone", BooleanValue(false));
                    lastRemHelper = remHelper;

                    for (const auto& par : config.parameters)
                    {
                        remHelper->SetAttribute(par.first, StringValue(par.second));
                    }

                    std::string filename = CONFIGURATOR->GetResultsPath() +
                                           CONFIGURATOR->GetName() + "-lte-3d-rem-" +
                                           std::to_string(mapIdx) + ".txt";
                    remHelper->SetAttribute("OutputFile", StringValue(filename));
                    remHelper->Install();
                    generatedFiles.push_back(filename);
                    plotFiles.push_back({.file = filename, .type = "lte", .is3D = true});
                }
                else
                {
                    Ptr<RadioEnvironmentMapHelper> remHelper =
                        CreateObject<RadioEnvironmentMapHelper>();
                    lteRemHelpers.push_back(remHelper); // Keep alive
                    remHelper->SetAttribute("StopWhenDone", BooleanValue(false));
                    lastRemHelper = remHelper;

                    for (const auto& par : config.parameters)
                    {
                        remHelper->SetAttribute(par.first, StringValue(par.second));
                    }

                    std::string filename = CONFIGURATOR->GetResultsPath() +
                                           CONFIGURATOR->GetName() + "-lte-rem-" +
                                           std::to_string(mapIdx) + ".txt";
                    remHelper->SetAttribute("OutputFile", StringValue(filename));
                    remHelper->Install();
                    generatedFiles.push_back(filename);
                    plotFiles.push_back({.file = filename, .type = "lte", .is3D = false});
                }
            }
            else
            {
                NS_LOG_WARN("Unknown radio map type: " << config.type);
            }
            mapIdx++;
        }

        if (CONFIGURATOR->GetCloseAfterRadioMaps() && lastRemHelper != nullptr)
        {
            lastRemHelper->SetAttribute("StopWhenDone", BooleanValue(true));
        }
    }

    if (CONFIGURATOR->IsDryRun())
    {
        return;
    }

    std::stringstream progressLogFilePath;
    progressLogFilePath << CONFIGURATOR->GetResultsPath() << "progress.log";
    auto progressLogSink =
        Create<OutputStreamWrapper>(progressLogFilePath.str(), std::ios::out);

    ShowProgress progressLog{Seconds(PROGRESS_REFRESH_INTERVAL_SECONDS),
                             (*progressLogSink->GetStream())};
    ShowProgress progressStdout{Seconds(PROGRESS_REFRESH_INTERVAL_SECONDS), std::cout};

    DumpNodeInfo();

    std::stringstream ueRrcEventsPath;
    ueRrcEventsPath << CONFIGURATOR->GetResultsPath() << "ue-rrc-events.csv";
    g_ueRrcEventsStream = Create<OutputStreamWrapper>(ueRrcEventsPath.str(), std::ios::out);
    *g_ueRrcEventsStream->GetStream() << "Time,NodeId,IMSI,Event,SourceCellId,TargetCellId,RNTI\n" << std::flush;

    for (NodeList::Iterator it = NodeList::Begin(); it != NodeList::End(); ++it) {
        Ptr<Node> node = *it;
        for (uint32_t d = 0; d < node->GetNDevices(); ++d) {
            Ptr<NetDevice> dev = node->GetDevice(d);
            if (dev->GetInstanceTypeId().GetName() == "ns3::NrUeNetDevice") {
                Ptr<ns3::NrUeNetDevice> ueDev = DynamicCast<ns3::NrUeNetDevice>(dev);
                if (ueDev && ueDev->GetRrc()) {
                    uint32_t nodeId = node->GetId();
                    ueDev->GetRrc()->TraceConnectWithoutContext("ConnectionEstablished", MakeBoundCallback(&OnConnectionEstablished, nodeId));
                    ueDev->GetRrc()->TraceConnectWithoutContext("HandoverStart", MakeBoundCallback(&OnHandoverStart, nodeId));
                    ueDev->GetRrc()->TraceConnectWithoutContext("HandoverEndOk", MakeBoundCallback(&OnHandoverEndOk, nodeId));
                }
            }
        }
    }

    Simulator::Run();

    // Stop UDP statistics collection
    m_appStatsHelper.Stop();

    if (CONFIGURATOR->GetLogOnFile())
    {
        // Report Module needs the simulator context alive to introspect it
        Report::Get()->Save();
    }
    
    Simulator::Destroy();

    if (CONFIGURATOR->GetGenerateRadioMaps() && !radioMaps.empty())
    {
        // Perform aggregation logic right after Simulator ends
        for (const auto& task : aggregationTasks)
        {
            if (task.inputFiles.empty())
            {
                continue;
            }

            NS_LOG_INFO("Aggregating BWP REM maps to " << task.outputFile);

            std::map<std::tuple<double, double, double>, std::vector<double>> aggregatedData;

            for (const auto& inFileName : task.inputFiles)
            {
                std::ifstream inFile(inFileName);
                if (!inFile.is_open())
                {
                    NS_LOG_WARN("Could not open input file for aggregation: " << inFileName);
                    continue;
                }

                std::string line;
                while (std::getline(inFile, line))
                {
                    if (line.empty())
                        continue;
                    std::stringstream ss(line);
                    double x, y, z;
                    if (!(ss >> x >> y >> z))
                        continue;

                    std::vector<double> vals;
                    std::string strVal;
                    while (ss >> strVal)
                    {
                        try
                        {
                            vals.push_back(std::stod(strVal));
                        }
                        catch (...)
                        {
                            vals.push_back(-1e9); // fallback for unparseable floats
                        }
                    }

                    auto key = std::make_tuple(x, y, z);
                    auto it = aggregatedData.find(key);
                    if (it == aggregatedData.end())
                    {
                        aggregatedData[key] = vals;
                    }
                    else
                    {
                        for (size_t i = 0; i < vals.size() && i < it->second.size(); ++i)
                        {
                            it->second[i] = std::max(it->second[i], vals[i]);
                        }
                    }
                }
            }

            std::ofstream outFile(task.outputFile);
            if (!outFile.is_open())
            {
                NS_LOG_WARN("Could not open output file for aggregation: " << task.outputFile);
                continue;
            }

            for (const auto& kv : aggregatedData)
            {
                outFile << std::get<0>(kv.first) << "\t" << std::get<1>(kv.first) << "\t"
                        << std::get<2>(kv.first);
                for (double val : kv.second)
                {
                    outFile << "\t" << val;
                }
                outFile << "\n";
            }
            outFile.close();
        }

#ifdef ENABLE_CLI_COMMANDS
        for (const auto& plotConf : plotFiles)
        {
            std::string cmd = "python " + CONFIGURATOR->GetResultsPath() +
                              "../../analysis/txt2ply.py " + plotConf.file;

            bool addNrFlag = plotConf.type == "nr";
            if (addNrFlag)
            {
                cmd += " --nrMap";
            }

            int plyRet = system(cmd.c_str());
            if (plyRet != 0)
            {
                NS_FATAL_ERROR("Something went wrong while generating the ply file for "
                               << plotConf.file);
            }

            std::string plotCmd = plotConf.is3D
                                      ? "python " + CONFIGURATOR->GetResultsPath() +
                                            "../../analysis/rem-3d-preview.py " + plotConf.file
                                      : "python " + CONFIGURATOR->GetResultsPath() +
                                            "../../analysis/rem-2d-preview.py " + plotConf.file;
            if (addNrFlag)
            {
                plotCmd += " --nrMap";
            }
            int plotRet = system(plotCmd.c_str());
            if (plotRet != 0)
            {
                NS_FATAL_ERROR("Something went wrong while generating the plot for "
                               << plotConf.file);
            }
        }
#else
        if (!plotFiles.empty())
        {
            NS_LOG_INFO("Skipping GUI preview terminal script execution because ENABLE_CLI_COMMANDS is not defined.");
        }
#endif
    }
}

void
Scenario::ApplyStaticConfig()
{
    NS_LOG_FUNCTION_NOARGS();

    for (auto& param : CONFIGURATOR->GetStaticConfig())
    {
        Config::SetDefault(param.first, *param.second);
    }
}

void
Scenario::ConfigureWorld()
{
    NS_LOG_FUNCTION_NOARGS();

    CONFIGURATOR->GetBuildings(); // buildings created here are automatically added to BuildingsList
}

void
Scenario::ConfigureSimulator()
{
    NS_LOG_FUNCTION_NOARGS();

    if (CONFIGURATOR->GetLogOnFile())
    {
        // Enable Report
        Report::Get()->Initialize(CONFIGURATOR->GetName(),
                                  CONFIGURATOR->GetCurrentDateTime(),
                                  CONFIGURATOR->GetResultsPath());
    }

    // Start application statistics collection
    m_appStatsHelper.Start();

    Simulator::Stop(Seconds(CONFIGURATOR->GetDuration()));
}

std::vector<Ptr<NetDevice>>
Scenario::GetNrGnbDevices(uint32_t netId) const
{
    std::vector<Ptr<NetDevice>> devices;
    if (auto it = m_nrGnbDevices.find(netId); it != m_nrGnbDevices.end())
    {
        for (const auto& container : it->second)
        {
            for (uint32_t i = 0; i < container.GetN(); ++i)
            {
                devices.push_back(container.Get(i));
            }
        }
    }
    return devices;
}

std::optional<Vector>
Scenario::GetGnbBoresight(Ptr<NetDevice> dev) const
{
    if (auto it = m_gnbBoresight.find(dev); it != m_gnbBoresight.end())
    {
        return it->second;
    }
    return std::nullopt;
}

std::optional<uint32_t>
Scenario::GetNetId(Ptr<NetDevice> dev) const
{
    if (!dev)
    {
        return std::nullopt;
    }

    if (auto it = m_netIdCache.find(dev); it != m_netIdCache.end())
    {
        return it->second;
    }

    for (const auto& [netId, containers] : m_nrGnbDevices)
    {
        for (const auto& container : containers)
        {
            for (uint32_t i = 0; i < container.GetN(); ++i)
            {
                if (container.Get(i) == dev)
                {
                    m_netIdCache[dev] = netId;
                    return netId;
                }
            }
        }
    }
    
    for (const auto& [netId, devices] : m_nrUeDevices)
    {
        for (const auto& ueDev : devices)
        {
            if (ueDev == dev)
            {
                m_netIdCache[dev] = netId;
                return netId;
            }
        }
    }

    return std::nullopt;
}

std::string
Scenario::GetEntityKeyIndex(Ptr<const Node> node) const
{
    const std::vector<std::pair<std::string, const NodeContainer*>> entities = {
        {"nodes", &m_plainNodes},
        {"drones", &m_drones},
        {"ZSPs", &m_zsps},
        {"leo-sats", &m_leoSats},
        {"vehicles", &m_vehicles},
        {"internet", &m_remoteNodes},
    };
    for (const auto& [key, container] : entities)
    {
        for (uint32_t i = 0; i < container->GetN(); ++i)
        {
            if (container->Get(i) == node)
            {
                return key + "[" + std::to_string(i) + "]";
            }
        }
    }
    return "epc";
}

void
Scenario::InitializeTerrestrialGnbTrace()
{
    // Every node that hosts an NR gNB and is not a satellite: the terrestrial (or aerial)
    // cells. A node with several gNB devices appears once, with all its cell IDs.
    std::vector<Ptr<Node>> nodes;
    for (const auto& [netId, containers] : m_nrGnbDevices)
    {
        for (const auto& container : containers)
        {
            for (uint32_t i = 0; i < container.GetN(); ++i)
            {
                Ptr<Node> node = container.Get(i)->GetNode();
                bool isSatellite = false;
                for (uint32_t s = 0; s < m_leoSats.GetN() && !isSatellite; ++s)
                {
                    isSatellite = m_leoSats.Get(s) == node;
                }
                if (!isSatellite && std::find(nodes.begin(), nodes.end(), node) == nodes.end())
                {
                    nodes.push_back(node);
                }
            }
        }
    }

    if (nodes.empty())
    {
        return;
    }

    std::ostringstream path;
    path << CONFIGURATOR->GetResultsPath() << "terrestrial-gnb-trace.csv";
    m_terrestrialGnbTraceStream = Create<OutputStreamWrapper>(path.str(), std::ios::out);
    *m_terrestrialGnbTraceStream->GetStream()
        << "Time,Node,KeyIndex,CellIds,X,Y,Z,Latitude,Longitude,Altitude" << std::endl;

    for (const auto& node : nodes)
    {
        auto mobility = node->GetObject<MobilityModel>();
        NS_ABORT_MSG_IF(!mobility,
                        "gNB node " << node->GetId() << " (" << GetEntityKeyIndex(node)
                                    << ") has no mobility model");
        // Static cells never fire CourseChange once the simulation runs, so every cell is
        // logged once at t = 0; moving ones (e.g. drones) are then logged as they move.
        Simulator::ScheduleNow(&Scenario::TerrestrialGnbCourseChange,
                               this,
                               Ptr<const MobilityModel>(mobility));
        mobility->TraceConnectWithoutContext(
            "CourseChange",
            MakeCallback(&Scenario::TerrestrialGnbCourseChange, this));
    }
}

void
Scenario::TerrestrialGnbCourseChange(Ptr<const MobilityModel> model)
{
    if (!m_terrestrialGnbTraceStream)
    {
        return;
    }

    Ptr<const Node> node = model->GetObject<Node>();
    std::string cellIds;
    for (uint32_t d = 0; d < node->GetNDevices(); ++d)
    {
        if (auto gnb = DynamicCast<NrGnbNetDevice>(node->GetDevice(d)))
        {
            cellIds += (cellIds.empty() ? "" : " ") + std::to_string(gnb->GetCellId());
        }
    }

    // Same layout as leo-sat-trace.csv: X, Y, Z are geocentric (ECEF) metres. Cells placed
    // with a planar mobility model have no geographic position, so those columns stay empty
    // and X, Y, Z are the model's own Cartesian coordinates.
    auto& out = *m_terrestrialGnbTraceStream->GetStream();
    out << Simulator::Now().GetSeconds() << "," << node->GetId() << "," << GetEntityKeyIndex(node)
        << "," << cellIds << ",";
    if (auto geo = DynamicCast<const GeocentricMobilityModel>(model))
    {
        auto pos = geo->GetPosition(PositionType::GEOCENTRIC);
        auto lla = geo->GetPosition(PositionType::GEOGRAPHIC);
        out << pos.x << "," << pos.y << "," << pos.z << "," << lla.x << "," << lla.y << "," << lla.z
            << std::endl;
    }
    else
    {
        auto pos = model->GetPosition();
        out << pos.x << "," << pos.y << "," << pos.z << ",,," << std::endl;
    }
}

void
Scenario::WriteGroundStations() const
{
    auto phyLayerConfs = CONFIGURATOR->GetPhyLayers();
    std::ostringstream rows;
    for (size_t netId = 0; netId < phyLayerConfs.size(); ++netId)
    {
        auto nrConf = DynamicCast<NrPhyLayerConfiguration>(phyLayerConfs[netId]);
        // GetIslDelayModeConfig() returns by value: keep the copy alive while reading it.
        const auto idmConfig = nrConf ? nrConf->GetIslDelayModeConfig() : std::nullopt;
        if (!idmConfig)
        {
            continue;
        }

        const auto& groundStations = idmConfig->groundStations;
        for (size_t gs = 0; gs < groundStations.size(); ++gs)
        {
            const auto [lat, lon] = groundStations[gs];
            // The same conversion BuildIslGraph uses to measure the feeder links, so these
            // coordinates are exactly the ones the routing sees.
            Vector pos =
                GeographicPositions::GeographicToCartesianCoordinates(lat,
                                                                      lon,
                                                                      0,
                                                                      GeographicPositions::SPHERE);
            rows << netId << "," << gs << "," << lat << "," << lon << ",0," << pos.x << "," << pos.y
                 << "," << pos.z << "\n";
        }
    }

    if (rows.tellp() == 0)
    {
        return;
    }

    std::ofstream file(CONFIGURATOR->GetResultsPath() + "ground-stations.csv");
    file << "PhyLayer,GroundStation,Latitude,Longitude,Altitude,X,Y,Z\n" << rows.str();
}

void
Scenario::DumpNodeInfo() const
{
    std::ostringstream path;
    path << CONFIGURATOR->GetResultsPath() << "node-roles.csv";
    std::ofstream file(path.str());
    
    if (!file.is_open()) return;

    file << "NodeId,KeyIndex,NetDevicesCount,NetDeviceTypes,IpAddresses,CellIds\n";

    for (NodeList::Iterator it = NodeList::Begin(); it != NodeList::End(); ++it)
    {
        Ptr<Node> node = *it;
        uint32_t id = node->GetId();
        
        std::string keyIndex = "unknown";
        for (uint32_t i = 0; i < m_vehicles.GetN(); ++i) {
            if (m_vehicles.Get(i)->GetId() == id) keyIndex = "vehicles[" + std::to_string(i) + "]";
        }
        for (uint32_t i = 0; i < m_leoSats.GetN(); ++i) {
            if (m_leoSats.Get(i)->GetId() == id) keyIndex = "leo-sats[" + std::to_string(i) + "]";
        }
        for (uint32_t i = 0; i < m_remoteNodes.GetN(); ++i) {
            if (m_remoteNodes.Get(i)->GetId() == id) keyIndex = "internet[" + std::to_string(i) + "]";
        }
        for (uint32_t i = 0; i < m_drones.GetN(); ++i) {
            if (m_drones.Get(i)->GetId() == id) keyIndex = "drones[" + std::to_string(i) + "]";
        }
        for (uint32_t i = 0; i < m_zsps.GetN(); ++i) {
            if (m_zsps.Get(i)->GetId() == id) keyIndex = "ZSPs[" + std::to_string(i) + "]";
        }
        for (uint32_t i = 0; i < m_plainNodes.GetN(); ++i) {
            if (m_plainNodes.Get(i)->GetId() == id) keyIndex = "nodes[" + std::to_string(i) + "]";
        }
        if (keyIndex == "unknown") {
            keyIndex = "epc";
        }

        uint32_t numDevs = node->GetNDevices();
        std::string devTypes = "";
        std::string ipAddrs = "";
        std::string cellIds = "";

        for (uint32_t d = 0; d < numDevs; ++d) {
            Ptr<NetDevice> dev = node->GetDevice(d);
            devTypes += dev->GetInstanceTypeId().GetName() + " ";
            
            if (dev->GetInstanceTypeId().GetName() == "ns3::NrGnbNetDevice") {
                Ptr<ns3::NrGnbNetDevice> gnbDev = DynamicCast<ns3::NrGnbNetDevice>(dev);
                if (gnbDev) {
                    uint16_t cid = gnbDev->GetCellId();
                    cellIds += std::to_string(cid) + " ";
                }
            }
            
            Ptr<Ipv4> ipv4 = node->GetObject<Ipv4>();
            if (ipv4) {
                int32_t ifIndex = ipv4->GetInterfaceForDevice(dev);
                if (ifIndex >= 0) {
                    for (uint32_t a = 0; a < ipv4->GetNAddresses(ifIndex); ++a) {
                        std::ostringstream addrStr;
                        ipv4->GetAddress(ifIndex, a).GetLocal().Print(addrStr);
                        ipAddrs += addrStr.str() + " ";
                    }
                }
            }
        }
        
        file << id << "," << keyIndex << "," << numDevs << "," << devTypes << "," << ipAddrs << "," << cellIds << "\n";
    }
    file.close();
}

} // namespace ns3
